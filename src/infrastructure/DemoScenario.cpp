#include "infrastructure/DemoScenario.h"

#include "domain/Assumptions.h"
#include "domain/Issue.h"
#include "domain/TaskBaseline.h"
#include "infrastructure/DatabaseError.h"
#include "domain/Intervention.h"
#include "infrastructure/SimulatorAdapter.h"
#include "infrastructure/SqliteAssumptionsRepository.h"
#include "infrastructure/SqliteInterventionRepository.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteStatement.h"
#include "infrastructure/SqliteIssueRepository.h"
#include "infrastructure/SqliteStructureRepository.h"
#include "infrastructure/SqliteTaskAttemptRepository.h"
#include "infrastructure/SqliteTaskBaselineRepository.h"

#include <fstream>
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

} // namespace (anonim)

DemoSummary seedDemoScenario(SqliteDatabase& database, unsigned seed)
{
    DemoSummary summary;

    // --- Yapı: kurum -> uygulama -> modüller ------------------------------------
    SqliteStructureRepository structure(database);
    Organization organization(kDemoOrganizationName);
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
        std::ifstream in(schemaPath, std::ios::binary);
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
    const std::int64_t version = [&] {
        SqliteStatement pragma(database, "PRAGMA user_version");
        pragma.step();
        return pragma.getInt64(0);
    }();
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
