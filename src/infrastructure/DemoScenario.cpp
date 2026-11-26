#include "infrastructure/DemoScenario.h"

#include "infrastructure/SqliteTransaction.h"

#include "application/EscapeCheckService.h"
#include "application/FallbackBaselineCalculator.h"
#include "application/ManualBaselineCalculator.h"
#include "application/MedianBaselineCalculator.h"
#include "domain/Assumptions.h"
#include "domain/FrictionEvent.h"
#include "domain/Issue.h"
#include "domain/TaskBaseline.h"
#include "infrastructure/DatabaseError.h"
#include "domain/Intervention.h"
#include "infrastructure/SimulatorAdapter.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteInterventionRepository.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteEscapeCheckRepository.h"
#include "infrastructure/SqliteStatement.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

// Sorunu oluşturup kaydeder; id'sini döndürür.
std::int64_t saveIssue(SqliteIssueRepository& repository, std::int64_t moduleId, const std::string& title,
                       const std::string& category, RootCause rootCause, double solutionCost,
                       double ratioLow, double ratio, double ratioHigh)
{
    Issue issue(moduleId, title, category, rootCause);
    issue.setSolutionCost(solutionCost);
    issue.setRemediableRatios(ratioLow, ratio, ratioHigh);
    repository.save(issue);
    return *issue.id();
}

// --- Tampon 8: şüpheli kaçış teyidi (onaylanan demo ayrıntısı) ------------------
//
// 1) Ana modüller: Tespit, simülatörün terk edilmiş / çok uzun süren hatalı denemelerini
//    işaretler. Simülatöre göre bunlar GERÇEKTE kaçış değil (kaçışlar zaten "başka yolda
//    tamamlandı" + çalışan bildirimi olarak üretiliyor). Bu yüzden "çalışan ertesi gün
//    Hayır dedi" olarak cevaplanırlar: Geçmişte verilmiş simüle cevaplar. Sonuç: dört
//    hikâye sorununun rakamları DEĞİŞMEZ (şüpheli olaylar silinir).
// 2) Sevkiyat, "teslimat_kaydi": Teyit akışını göstermek için elle yazılmış, SABİT bir
//    liste (rastgele değil). Hataları hiçbir soruna bağlı değil: Kayıp yalnızca
//    "sınıflandırılmamış"a gider; barkod önce/sonra rakamları da değişmez.
//    Eski şüpheler cevaplanmış (Evet: Excel / kâğıt form; Hayır), son günlerdekiler bekliyor.
//    İki aşamada eklenir: Bekleyenler tespit edildiğinde önceki "evet"ler bilindiği için
//    varsayılan süreleri teyitli kaçışların medyanıdır (25 dk), sabit 15 dk değil.
//
// Katman notu: Demo kurulumu tespit kuralını (application/EscapeCheckService) yeniden
// yazmak yerine onu kullanır. Bu, altyapının application'a bağlandığı TEK yerdir ve
// bilinçlidir: DemoScenario bir "kompozisyon yardımcısı"dır (main.cpp ile aynı rol);
// kural iki yerde yazılsaydı zamanla birbirinden ayrılırdı.

struct HandmadeEscape {
    DateTime start;
    double minutes;                     // sistemde geçen süre (terk etmeden önce)
    const char* user;
    std::optional<double> truthEscape;  // gerçekte dışarıda geçen süre; boş = kaçış değil
    const char* tool;
    bool answered;                      // çalışan cevapladı mı (son günlerdekiler bekliyor)
};

// Eklediği deneme sayısını summary.attemptCount'a ekler.
void seedEscapeChecks(SqliteDatabase& database, std::int64_t shippingModuleId, DemoSummary& summary)
{
    SqliteTaskAttemptRepository attempts(database);
    SqliteEscapeCheckRepository checks(database);
    SqliteTaskBaselineRepository baselines(database);
    const application::ManualBaselineCalculator manual(baselines);
    const application::MedianBaselineCalculator median;
    const application::FallbackBaselineCalculator baseline(manual, median);
    application::EscapeCheckService service(attempts, baseline, checks);
    const Assumptions assumptions = *SqliteAssumptionsRepository(database).findByOrganization(summary.organizationId);

    // 1) Ana modüller (ve barkod iş türü): tespit + "ertesi gün hayır".
    for (const DemoModule& module : summary.modules) {
        service.detect(module.id, assumptions);
        for (const application::SuspectedEscape& suspicion : service.pending(module.id, assumptions)) {
            service.deny(suspicion.attemptId, suspicion.suspectedEventId, suspicion.startedAt.plusMinutes(24 * 60));
        }
    }

    // 2) Sevkiyat / teslimat_kaydi: önce 10 temiz deneme (2-13 Kasım iş günleri, 10'ar dk):
    //    medyan beklenen süre 10 dk olur; terk edilen kısa denemeler "yavaş değil" sayılır.
    constexpr const char* kTaskType = "teslimat_kaydi";
    for (int day = 2; day <= 13; ++day) {
        if (DateTime(2026, 11, day).isoWeekday() >= 6) {
            continue;   // hafta sonu yok
        }
        TaskAttempt clean(shippingModuleId, kTaskType, "sim-u05", DateTime(2026, 11, day, 11, 0, 0),
                          DateTime(2026, 11, day, 11, 10, 0), TaskOutcome::SistemdeTamamlandi);
        attempts.save(clean);
        ++summary.attemptCount;
    }

    const std::vector<HandmadeEscape> list = {
        {DateTime(2026, 11, 3, 10, 0, 0), 4.0, "sim-u03", 25.0, "Excel", true},
        {DateTime(2026, 11, 6, 14, 0, 0), 3.0, "sim-u07", std::nullopt, "", true},
        {DateTime(2026, 11, 10, 11, 0, 0), 5.0, "sim-u03", 30.0, "Excel", true},
        {DateTime(2026, 11, 13, 9, 30, 0), 4.0, "sim-u11", 20.0, "Kâğıt form", true},
        {DateTime(2026, 11, 17, 15, 0, 0), 6.0, "sim-u07", std::nullopt, "", true},
        {DateTime(2026, 11, 25, 10, 0, 0), 4.0, "sim-u03", std::nullopt, "", false},
        {DateTime(2026, 11, 26, 13, 0, 0), 5.0, "sim-u11", std::nullopt, "", false},
        {DateTime(2026, 11, 27, 16, 0, 0), 3.0, "sim-u07", std::nullopt, "", false},
    };
    auto saveAbandoned = [&](const HandmadeEscape& item) {
        // Sistemin gördüğü: hata, sonra iş sistemde bitirilmeden bırakıldı. Kaçış BİLİNMİYOR.
        TaskAttempt attempt(shippingModuleId, kTaskType, item.user, item.start, item.start.plusMinutes(item.minutes),
                            TaskOutcome::Terk);
        attempt.addEvent(std::make_unique<FrictionEvent>(item.start.plusMinutes(item.minutes * 0.5),
                                                         DataSource::Otomatik, FrictionKind::Hata, 2, 2));
        attempts.save(attempt);
        ++summary.attemptCount;
    };

    // Aşama 1: cevaplanmış olanlar -> tespit -> geçmiş cevaplar (ertesi gün).
    for (const HandmadeEscape& item : list) {
        if (item.answered) {
            saveAbandoned(item);
        }
    }
    service.detect(shippingModuleId, assumptions);
    for (const application::SuspectedEscape& suspicion : service.pending(shippingModuleId, assumptions)) {
        const auto truth = std::find_if(list.begin(), list.end(), [&](const HandmadeEscape& item) {
            return item.answered && item.start == suspicion.startedAt && suspicion.taskType == kTaskType;
        });
        const DateTime nextDay = suspicion.startedAt.plusMinutes(24 * 60);
        if (truth != list.end() && truth->truthEscape.has_value()) {
            service.confirm(suspicion.attemptId, suspicion.suspectedEventId, truth->tool, *truth->truthEscape, nextDay);
        } else {
            service.deny(suspicion.attemptId, suspicion.suspectedEventId, nextDay);
        }
    }

    // Aşama 2: son günlerdekiler -> tespit; cevap bekler (panelde "Şüpheli kaçışlar").
    for (const HandmadeEscape& item : list) {
        if (!item.answered) {
            saveAbandoned(item);
        }
    }
    service.detect(shippingModuleId, assumptions);
}

} // namespace (anonim)

DemoSummary seedDemoScenario(SqliteDatabase& database, unsigned seed)
{
    DemoSummary summary;

    // --- Yapı: kurum -> uygulama -> modüller ------------------------------------
    SqliteStructureRepository structure(database);
    Organization organization(kDemoOrganizationName);
    organization.setSimulated(true);   // Tampon 21c
    structure.save(organization);
    summary.organizationId = *organization.id();
    summary.organizationName = organization.name();

    Application erp(summary.organizationId, "ERP", 2'500'000.0);
    structure.save(erp);
    summary.applicationId = *erp.id();
    summary.applicationName = erp.name();

    Module stock(summary.applicationId, "Stok");
    Module invoice(summary.applicationId, "Fatura");
    Module purchase(summary.applicationId, "Satın Alma");
    Module shipping(summary.applicationId, "Sevkiyat");   // Tampon: önce/sonra demosu
    structure.save(stock);
    structure.save(invoice);
    structure.save(purchase);
    structure.save(shipping);
    summary.modules = {{*stock.id(), stock.name()},
                       {*invoice.id(), invoice.name()},
                       {*purchase.id(), purchase.name()},
                       {*shipping.id(), shipping.name()}};

    // --- Sorunlar (onaylanan senaryo tablosu) -----------------------------------
    SqliteIssueRepository issues(database);
    const std::int64_t timeoutIssue = saveIssue(issues, *stock.id(), "Stok kaydında zaman aşımı",
        "performans", RootCause::TeknikHata, 40'000.0, 0.4, 0.6, 0.8);
    const std::int64_t trainingIssue = saveIssue(issues, *stock.id(), "Sayım ekranı bilinmiyor",
        "eğitim", RootCause::EgitimEksigi, 3'000.0, 0.5, 0.7, 0.9);
    const std::int64_t screenIssue = saveIssue(issues, *invoice.id(), "Fatura ekranı karmaşık",
        "arayüz", RootCause::KullanimZorlugu, 5'000.0, 0.3, 0.5, 0.7);
    const std::int64_t processIssue = saveIssue(issues, *purchase.id(), "Onay akışı süreçle uyumsuz",
        "süreç", RootCause::SurecUyumsuzlugu, 15'000.0, 0.3, 0.5, 0.7);

    // Tampon (önce/sonra): 9 Kasım'da düzeltilmiş bir sorun. Tahmini giderilebilir oran
    // 0,7; simülasyonda ise hata sıklığı 0,30 -> 0,15 düşüyor (kabaca yarısı), yani
    // gerçekleşen tasarruf tahminin altında kalacak: "tahmin ≠ gerçekleşen".
    const std::int64_t barcodeIssue = saveIssue(issues, *shipping.id(), "Barkod okuyucu hatası",
        "donanım", RootCause::TeknikHata, 8'000.0, 0.5, 0.7, 0.85);
    {
        Issue solved = *issues.findById(barcodeIssue);
        solved.setStatus(IssueStatus::Cozuldu);   // çözüldü: öncelik listesine girmez
        issues.save(solved);
    }
    SqliteInterventionRepository interventions(database);
    Intervention fix(barcodeIssue, kDemoInterventionDate, std::string("Barkod okuyucu sürücüsü güncellendi"));
    interventions.save(fix);

    // --- Varsayımlar ve manuel beklenen süre ----------------------------------
    SqliteAssumptionsRepository assumptions(database);
    assumptions.save(summary.organizationId, Assumptions(300.0));

    // fatura_kesme için yönetici 8 dk girmiş (manuel); diğerleri medyanla hesaplanır.
    SqliteTaskBaselineRepository baselines(database);
    baselines.save(TaskBaseline(*invoice.id(), "fatura_kesme", 8.0, BaselineMethod::Manuel));

    // --- Simüle denemeler -------------------------------------------------------
    // Parametreler, tasarlanan hikâyeyi üretecek şekilde seçildi (yukarıdaki not).
    const std::vector<SimulatedTaskProfile> profiles = {
        {*stock.id(), "stok_guncelleme", 12.0, 30,
         {{timeoutIssue, FrictionKind::Hata, 0.25, 0.40, 0.20}}},
        {*stock.id(), "sayim_girisi", 20.0, 12,
         {{trainingIssue, FrictionKind::Tekrar, 0.30, 0.10, 0.10}}},
        {*invoice.id(), "fatura_kesme", 8.0, 25,
         {{screenIssue, FrictionKind::Hata, 0.20, 0.30, 0.10}}},
        {*purchase.id(), "siparis_olusturma", 15.0, 8,
         {{processIssue, FrictionKind::Tekrar, 0.15, 0.20, 0.30}}},
    };
    SimulationSettings settings;
    settings.seed = seed;
    const SimulatorAdapter simulator(profiles, settings);
    summary.sourceName = simulator.sourceName();

    std::vector<TaskAttempt> attempts = simulator.fetchAttempts(kDemoHistoryStart, kDemoAnalysisEnd);

    // Sevkiyat modülü AYRI bir simülatörden ve AYRI bir tohumla üretilir. Neden?
    // Tüm profiller tek bir rastgele sayı akışını paylaşıyor; listeye yeni profil
    // eklemek, diğer modüllerin rastgele sayılarını da kaydırırdı ve mevcut üç
    // modülün bütün rakamları (ve onları sabitleyen testler) değişirdi.
    SimulationSettings shippingSettings;
    shippingSettings.seed = seed + 1;
    const SimulatorAdapter shippingSimulator(
        {{*shipping.id(), "irsaliye_kesme", 10.0, 20,
          {{barcodeIssue, FrictionKind::Hata, 0.30, 0.30, 0.10, kDemoInterventionDate, 0.15}}}},
        shippingSettings);
    std::vector<TaskAttempt> shippingAttempts = shippingSimulator.fetchAttempts(kDemoHistoryStart, kDemoAnalysisEnd);
    for (TaskAttempt& attempt : shippingAttempts) {
        attempts.push_back(std::move(attempt));   // taşı: TaskAttempt kopyalanamaz
    }
    summary.attemptCount = attempts.size();

    // Hız: Her save kendi transaction'ı; dosya veritabanında her COMMIT diske
    // yazılmayı (fsync) bekler ve binlerce kayıtta dakikalar sürebilir. Demo
    // verisi istenince yeniden üretilebildiği için yükleme sırasında bu
    // beklemeyi kapatıp sonra varsayılana (FULL) döndürüyoruz.
    database.execute("PRAGMA synchronous = OFF;");
    SqliteTaskAttemptRepository attemptRepository(database);
    for (TaskAttempt& attempt : attempts) {
        attemptRepository.save(attempt);
    }
    // Tampon 8: tespit ve geçmiş cevaplar da yüzlerce küçük kayıt yapar; aynı hız ayarı altında.
    seedEscapeChecks(database, *shipping.id(), summary);
    database.execute("PRAGMA synchronous = FULL;");

    return summary;
}

DemoSummary openOrCreateDemo(SqliteDatabase& database, const std::string& schemaPath, unsigned seed)
{
    // Şema var mı? (Yeni oluşturulmuş dosyada hiç tablo yoktur.)
    const bool hasSchema = [&] {
        SqliteStatement check(database,
            "SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name = 'organization'");
        check.step();
        return check.getInt64(0) > 0;
    }();   // anında çağrılan lambda: başlatması birkaç adım süren bir const değişken için

    if (!hasSchema) {
        // Tampon 18a: schemaPath UTF-8. Windows'ta std::string yol yerel kod sayfasıyla okunur;
        // Türkçe karakterli klasörde (ör. kullanıcı klasörü "ÖĞRENCİ…") dosya açılamazdı. u8path yolu
        // UTF-8 olarak yorumlar; böylece paket kullanıcının istediği klasöre açılabilir.
        std::ifstream in(std::filesystem::u8path(schemaPath), std::ios::binary);
        if (!in) {
            throw DatabaseError("Şema dosyası okunamadı: " + schemaPath, -1);
        }
        std::ostringstream sql;
        sql << in.rdbuf();
        database.execute(sql.str());
    }

    // Şema sürümü: Eski bir dosya (ör. Tampon 8 öncesi, escape_check tablosu yok) sessizce
    // yanlış çalışmasın. Neden kendiliğinden güncellemiyoruz? Demo verisi için gereksiz
    // karmaşıklık (migration); dosyayı silip yeniden oluşturmak her zaman güvenli.
    std::int64_t version = [&] {
        SqliteStatement pragma(database, "PRAGMA user_version");
        pragma.step();
        return pragma.getInt64(0);
    }();
    // Tampon 21c: 4 -> 5 yerinde yükseltme. Neden burada istisna değil? Sürüm 4'te kullanıcının içe
    // aktardığı veri vardır; "dosyayı silin" demek onu kaybettirirdi. Değişiklik tek bir sütun: güvenli.
    // Var olan içe aktarmaların simülasyon olup olmadığı bilinmez -> 0 (gerçek); demo -> 1.
    if (version == 4) {
        database.execute("BEGIN;"
                         "ALTER TABLE organization ADD COLUMN simulated INTEGER NOT NULL DEFAULT 0 "
                         "CHECK (simulated IN (0, 1));"
                         "UPDATE organization SET simulated = 1 WHERE name = '" + std::string(kDemoOrganizationName) + "';"
                         "PRAGMA user_version = 5;"
                         "COMMIT;");
        version = 5;
    }
    if (version != kSchemaVersion) {
        throw DatabaseError("Veritabanı şeması eski (sürüm " + std::to_string(version) + ", beklenen "
                                + std::to_string(kSchemaVersion)
                                + "). Demo veritabanı dosyasını silip programı yeniden açın.",
                            -1);
    }

    // Demo kurumu zaten var mı? Varsa yeniden kurmadan özetini çıkar.
    SqliteStructureRepository structure(database);
    for (const Organization& organization : structure.findAllOrganizations()) {
        if (organization.name() != kDemoOrganizationName) {
            continue;
        }
        const auto applications = structure.findApplicationsByOrganization(*organization.id());
        if (applications.empty()) {
            break;   // yarım kalmış kurulum: aşağıda yeniden kurulur
        }
        DemoSummary summary;
        summary.organizationId = *organization.id();
        summary.organizationName = organization.name();
        summary.applicationId = *applications.front().id();
        summary.applicationName = applications.front().name();
        for (const Module& module : structure.findModulesByApplication(summary.applicationId)) {
            summary.modules.push_back({*module.id(), module.name()});
        }
        SqliteStatement count(database, "SELECT COUNT(*) FROM task_attempt");
        count.step();
        summary.attemptCount = static_cast<std::size_t>(count.getInt64(0));
        summary.sourceName = "ERP Simülatörü";
        return summary;
    }
    return recreateDemo(database, seed);
}

void deleteOrganization(SqliteDatabase& database, std::int64_t organizationId)
{
    SqliteStructureRepository structure(database);
    const std::optional<Organization> organization = structure.findOrganization(organizationId);
    if (!organization.has_value()) {
        throw DatabaseError("Kurum bulunamadı (id: " + std::to_string(organizationId) + ")", -1);
    }
    if (organization->name() == kDemoOrganizationName) {
        throw DatabaseError("Demo verisi silinemez (\"Demo verisini yeniden oluştur\" kullanılabilir)", -1);
    }
    // Sıra yabancı anahtarlara göre: önce çocuklar. Alt sorgular kurumun modüllerini bulur.
    const std::string id = std::to_string(organizationId);
    const std::string modules = "(SELECT m.id FROM module m JOIN application a ON a.id = m.application_id "
                                "WHERE a.organization_id = " + id + ")";
    const std::string attempts = "(SELECT id FROM task_attempt WHERE module_id IN " + modules + ")";
    const std::string issues = "(SELECT id FROM issue WHERE module_id IN " + modules + ")";
    SqliteTransaction transaction(database);
    database.execute("DELETE FROM escape_check WHERE task_attempt_id IN " + attempts + ";"
                     "DELETE FROM usage_event WHERE task_attempt_id IN " + attempts + ";"
                     "DELETE FROM intervention WHERE issue_id IN " + issues + ";"
                     "DELETE FROM task_attempt WHERE module_id IN " + modules + ";"
                     "DELETE FROM task_baseline WHERE module_id IN " + modules + ";"
                     "DELETE FROM issue WHERE module_id IN " + modules + ";"
                     "DELETE FROM module WHERE id IN " + modules + ";"
                     "DELETE FROM application WHERE organization_id = " + id + ";"
                     "DELETE FROM confidence_weight WHERE organization_id = " + id + ";"
                     "DELETE FROM assumption WHERE organization_id = " + id + ";"
                     "DELETE FROM organization WHERE id = " + id + ";");
    transaction.commit();
}

DemoSummary recreateDemo(SqliteDatabase& database, unsigned seed)
{
    // Yabancı anahtarlar yüzünden sıra önemli: önce "çocuk" tablolar, sonra "ebeveynler".
    // (intervention, issue'dan önce silinmeli: yabancı anahtar. escape_check de task_attempt'ten önce.)
    database.execute(
        "DELETE FROM escape_check;"
        "DELETE FROM usage_event;"
        "DELETE FROM intervention;"
        "DELETE FROM task_attempt;"
        "DELETE FROM task_baseline;"
        "DELETE FROM issue;"
        "DELETE FROM confidence_weight;"
        "DELETE FROM assumption;"
        "DELETE FROM module;"
        "DELETE FROM application;"
        "DELETE FROM organization;");
    return seedDemoScenario(database, seed);
}

} // namespace apppulse::infrastructure
