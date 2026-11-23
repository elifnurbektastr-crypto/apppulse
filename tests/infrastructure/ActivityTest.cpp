// Tampon 18b: Eşleme kuralları ve olay günlüğünün denemelere dönüştürülmesi (veritabanısız).
// Her zaman çizelgesi elle hesaplanmıştır; dakikalar yorumlarda.

#include "infrastructure/ActivityLog.h"
#include "infrastructure/ActivityRules.h"
#include "infrastructure/CsvImporter.h"
#include "infrastructure/DemoScenario.h"
#include "support/TestDatabase.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

const std::string kRules =
    "tur;uygulama;baslik_icerir;modul;is_turu;ad\n"
    "HATA;erp.exe;E-42;;;Barkod okuma hatası\n"   // özel hata önce (ilk uyan kural)
    "HATA;erp.exe;Hata;;;\n"
    "EKRAN;erp.exe;Mal Kabul;Depo;mal_kabul;\n"
    "EKRAN;ERP.EXE;Teklif;Satış;teklif_hazirlama;\n"
    "KACIS;excel.exe;;;;Excel\n";

// Olay günlüğü: başlık + satırlar ("ss:dd[:ss]" saatleri 03.11.2026'ya eklenir).
std::string logOf(const std::vector<std::string>& lines, const std::string& code = "A7K2Q9")
{
    std::string csv = "zaman;kod;olay;modul;is_turu;ad\n";
    for (const std::string& line : lines) {
        const auto sep = line.find(';');
        csv += "03.11.2026 " + line.substr(0, sep) + ";" + code + ";" + line.substr(sep + 1) + "\n";
    }
    return csv;
}

ImportData convert(const std::vector<std::string>& lines)
{
    const ActivityLog log = parseActivityLog(logOf(lines));
    EXPECT_TRUE(log.ok()) << (log.errors.empty() ? "" : log.errors.front().toString());
    return convertActivityLog(log.events);
}

double minutesOf(const ImportedAttempt& a)
{
    return a.startedAt.minutesUntil(*a.endedAt);
}

} // namespace

// --- Eşleme kuralları -----------------------------------------------------------------------

TEST(ActivityRulesTest, TurkishAndCaseInsensitiveMatching)
{
    EXPECT_EQ("mal kabul", foldForMatch("MAL KABUL"));
    EXPECT_EQ(foldForMatch("Mal Kabul"), foldForMatch("MAL KABUL"));
    EXPECT_EQ(foldForMatch("SATIŞ İADE"), foldForMatch("satış iade"));   // İ/I/ı -> i, Ş -> ş
    EXPECT_EQ(foldForMatch("Malı"), foldForMatch("MALI"));
}

TEST(ActivityRulesTest, FirstMatchingRuleWins)
{
    const ActivityRules rules = parseActivityRules(kRules);
    ASSERT_TRUE(rules.ok());
    ASSERT_EQ(5u, rules.rules.size());

    const auto screen = matchWindow(rules, "ERP.exe", "LOGO ERP - MAL KABUL FİŞİ");
    ASSERT_TRUE(screen.has_value());
    EXPECT_EQ(RuleKind::Screen, screen->kind);
    EXPECT_EQ("Depo", screen->module);
    EXPECT_EQ("mal_kabul", screen->taskType);

    const auto specific = matchWindow(rules, "erp.exe", "Hata E-42: barkod okunamadı");
    ASSERT_TRUE(specific.has_value());
    EXPECT_EQ("Barkod okuma hatası", specific->name);   // genel "Hata" kuralından önce

    const auto generic = matchWindow(rules, "erp.exe", "HATA: bağlantı koptu");
    ASSERT_TRUE(generic.has_value());
    EXPECT_EQ(RuleKind::Error, generic->kind);
    EXPECT_TRUE(generic->name.empty());   // sorunu belirsiz

    EXPECT_EQ(RuleKind::Escape, matchWindow(rules, "EXCEL.EXE", "Kitap1.xlsx")->kind);
    EXPECT_FALSE(matchWindow(rules, "chrome.exe", "YouTube").has_value());   // DIGER
    EXPECT_FALSE(matchWindow(rules, "erp.exe", "Ana menü").has_value());     // ERP ama eşlenmemiş ekran
}

TEST(ActivityRulesTest, RuleFileErrors)
{
    const ActivityRules rules = parseActivityRules("tur;uygulama;baslik_icerir;modul;is_turu;ad\n"
                                                   "EKRAN;erp.exe;Mal Kabul;;;\n"    // 2: modül yok
                                                   "SAYFA;erp.exe;;;;\n"             // 3: tür
                                                   "KACIS;excel.exe;;;;\n"           // 4: araç adı yok
                                                   "HATA;;Hata;;;\n");               // 5: uygulama yok
    ASSERT_EQ(4u, rules.errors.size());
    EXPECT_EQ("kurallar.csv, satır 2: EKRAN kuralında \"modul\" ve \"is_turu\" dolu olmalı", rules.errors[0].toString());
    EXPECT_EQ(3, rules.errors[1].line);
    EXPECT_EQ(4, rules.errors[2].line);
    EXPECT_EQ(5, rules.errors[3].line);
    EXPECT_FALSE(parseActivityRules("tur;baslik_icerir\n").ok());   // zorunlu sütun eksik
}

// --- Dönüştürme: zaman çizelgeleri --------------------------------------------------------------

TEST(ActivityLogTest, ScreenTimeBecomesAnAttempt)
{
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:12;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    const ImportedAttempt& a = d.attempts[0];
    EXPECT_EQ("Depo", a.module);
    EXPECT_EQ("mal_kabul", a.taskType);
    EXPECT_EQ("A7K2Q9", a.userCode);
    EXPECT_EQ(DateTime(2026, 11, 3, 9, 0, 0), a.startedAt);
    EXPECT_DOUBLE_EQ(12.0, minutesOf(a));
    EXPECT_EQ(TaskOutcome::SistemdeTamamlandi, a.outcome);
    EXPECT_TRUE(a.issues.empty());
    EXPECT_EQ(2, a.line);   // EKRAN olayının satırı
}

TEST(ActivityLogTest, ErrorWindowsAreIssuesAndRepeatsAreCounted)
{
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:03;HATA;;;Barkod okuma hatası",
                                  "09:03:20;EKRAN;Depo;mal_kabul;", "09:05;HATA;;;Barkod okuma hatası",
                                  "09:05:30;EKRAN;Depo;mal_kabul;", "09:20;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());   // hata penceresi ayrı bir iş değil
    EXPECT_EQ(std::vector<std::string>{"Barkod okuma hatası"}, d.attempts[0].issues);
    EXPECT_EQ(2, d.attempts[0].retryCount);
    EXPECT_DOUBLE_EQ(20.0, minutesOf(d.attempts[0]));   // hata penceresinde geçen süre de işin içinde
}

TEST(ActivityLogTest, UnnamedErrorsAreUnclassified)
{
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:03;HATA;;;", "09:10;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    EXPECT_TRUE(d.attempts[0].issues.empty());
    EXPECT_EQ(1, d.attempts[0].retryCount);   // sorunu belirsiz hata -> sınıflandırılmamış
}

TEST(ActivityLogTest, ShortAbsenceIsNotCountedButKeepsTheAttempt)
{
    // 09:00–09:10 ekranda, 3 dk başka yerde, 09:13–09:20 ekranda: 10 + 7 = 17 dk, tek iş.
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:10;DIGER;;;", "09:13;EKRAN;Depo;mal_kabul;",
                                  "09:20;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    EXPECT_DOUBLE_EQ(17.0, minutesOf(d.attempts[0]));
}

TEST(ActivityLogTest, LongAbsenceEndsTheAttemptWhenTheUserLeft)
{
    // 20 dk uzakta (> 5): ilk iş 09:10'da biter (10 dk); dönüş yeni bir iş (09:30–09:40).
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:10;DIGER;;;", "09:30;EKRAN;Depo;mal_kabul;",
                                  "09:40;DIGER;;;"});
    ASSERT_EQ(2u, d.attempts.size());
    EXPECT_DOUBLE_EQ(10.0, minutesOf(d.attempts[0]));
    EXPECT_EQ(DateTime(2026, 11, 3, 9, 30, 0), d.attempts[1].startedAt);
    EXPECT_DOUBLE_EQ(10.0, minutesOf(d.attempts[1]));
}

TEST(ActivityLogTest, EscapeWithReturnIsWorkaroundTimeInsideTheTask)
{
    // 10 dk ekran + 20 dk Excel + 5 dk ekran = 35 dk; sisteme dönüldü -> sistemde bitti.
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:10;KACIS;;;Excel", "09:30;EKRAN;Depo;mal_kabul;",
                                  "09:35;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    const ImportedAttempt& a = d.attempts[0];
    EXPECT_DOUBLE_EQ(35.0, minutesOf(a));
    EXPECT_EQ(TaskOutcome::SistemdeTamamlandi, a.outcome);
    EXPECT_EQ("Excel", *a.escapeTool);
    EXPECT_DOUBLE_EQ(20.0, *a.escapeMinutes);
}

TEST(ActivityLogTest, EscapeWithoutReturnIsFinishedAnotherWay)
{
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:10;KACIS;;;Excel", "09:30;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    EXPECT_DOUBLE_EQ(30.0, minutesOf(d.attempts[0]));
    EXPECT_EQ(TaskOutcome::BaskaYoldaTamamlandi, d.attempts[0].outcome);
    EXPECT_DOUBLE_EQ(20.0, *d.attempts[0].escapeMinutes);
}

TEST(ActivityLogTest, VeryLongEscapeIsUnrelated)
{
    // Excel'de 80 dk (> 60): bu işin kaçışı sayılmaz; iş 09:10'da, kaçışsız biter.
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:10;KACIS;;;Excel", "10:30;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    EXPECT_DOUBLE_EQ(10.0, minutesOf(d.attempts[0]));
    EXPECT_EQ(TaskOutcome::SistemdeTamamlandi, d.attempts[0].outcome);
    EXPECT_FALSE(d.attempts[0].escapeTool.has_value());
}

TEST(ActivityLogTest, IdleTimeIsSubtracted)
{
    // 09:00–09:10 + 09:40–09:45 = 15 dk (30 dk boşta düşüldü).
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:10;BOSTA;;;", "09:40;AKTIF;;;", "09:45;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    EXPECT_DOUBLE_EQ(15.0, minutesOf(d.attempts[0]));
}

TEST(ActivityLogTest, SwitchingScreensEndsTheTask)
{
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:10;EKRAN;Satış;teklif_hazirlama;",
                                  "09:25;DIGER;;;"});
    ASSERT_EQ(2u, d.attempts.size());
    EXPECT_EQ("mal_kabul", d.attempts[0].taskType);
    EXPECT_DOUBLE_EQ(10.0, minutesOf(d.attempts[0]));
    EXPECT_EQ("teklif_hazirlama", d.attempts[1].taskType);
    EXPECT_DOUBLE_EQ(15.0, minutesOf(d.attempts[1]));
}

TEST(ActivityLogTest, VeryShortVisitsAreNoise)
{
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:00:20;DIGER;;;"});   // 20 sn < 30 sn
    EXPECT_TRUE(d.attempts.empty());
}

TEST(ActivityLogTest, EventsOutsideATaskAreIgnored)
{
    const ImportData d = convert({"08:50;KACIS;;;Excel", "08:55;HATA;;;Barkod okuma hatası", "08:58;DIGER;;;",
                                  "09:00;EKRAN;Depo;mal_kabul;", "09:10;DIGER;;;"});
    ASSERT_EQ(1u, d.attempts.size());
    EXPECT_TRUE(d.attempts[0].issues.empty());
    EXPECT_FALSE(d.attempts[0].escapeTool.has_value());
    EXPECT_DOUBLE_EQ(10.0, minutesOf(d.attempts[0]));
}

TEST(ActivityLogTest, PeopleHaveSeparateTimelines)
{
    // İki kişinin olayları iç içe yazılmış: her biri kendi zaman çizelgesinde.
    const std::string csv = "zaman;kod;olay;modul;is_turu;ad\n"
                            "03.11.2026 09:00;AAA111;EKRAN;Depo;mal_kabul;\n"
                            "03.11.2026 09:02;BBB222;EKRAN;Depo;mal_kabul;\n"
                            "03.11.2026 09:05;AAA111;DIGER;;;\n"
                            "03.11.2026 09:20;BBB222;DIGER;;;\n";
    const ActivityLog log = parseActivityLog(csv);
    ASSERT_TRUE(log.ok());
    const ImportData d = convertActivityLog(log.events);
    ASSERT_EQ(2u, d.attempts.size());
    EXPECT_EQ("AAA111", d.attempts[0].userCode);
    EXPECT_DOUBLE_EQ(5.0, minutesOf(d.attempts[0]));
    EXPECT_EQ("BBB222", d.attempts[1].userCode);
    EXPECT_DOUBLE_EQ(18.0, minutesOf(d.attempts[1]));
}

TEST(ActivityLogTest, LogFileErrorsCarryLineNumbers)
{
    const ActivityLog log = parseActivityLog("zaman;kod;olay;modul;is_turu;ad\n"
                                             "03.11.2026 09:00;A1;EKRAN;Depo;;\n"     // 2: iş türü yok
                                             "03.11.2026 09:01;;DIGER;;;\n"           // 3: kod yok
                                             "dün;A1;DIGER;;;\n"                      // 4: zaman
                                             "03.11.2026 09:02;A1;KAPANDI;;;\n");     // 5: olay
    ASSERT_EQ(4u, log.errors.size());
    EXPECT_EQ("olaylar.csv, satır 2: EKRAN olayında \"modul\" ve \"is_turu\" dolu olmalı", log.errors[0].toString());
    EXPECT_EQ(3, log.errors[1].line);
    EXPECT_EQ(4, log.errors[2].line);
    EXPECT_EQ(5, log.errors[3].line);
}

TEST(ActivityLogTest, ConvertedLogImportsLikeACsv)
{
    // Uçtan uca: dönüştürülen denemeler, CSV içe aktarmayla AYNI yoldan veritabanına yazılır.
    const ImportData d = convert({"09:00;EKRAN;Depo;mal_kabul;", "09:03;HATA;;;Barkod okuma hatası",
                                  "09:04;EKRAN;Depo;mal_kabul;", "09:20;DIGER;;;"});
    ASSERT_TRUE(d.ok());
    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    const ImportSummary s = importIntoDatabase(db, d, "ajan_testi", demo.organizationId);
    EXPECT_EQ("CSV: ajan_testi", s.organizationName);
    EXPECT_EQ(1u, s.attemptCount);
    EXPECT_EQ(1u, s.defaultedIssueCount);   // sorun bilgisi isteğe bağlı sorunlar.csv'den gelir
}

// --- Tampon 18d: ortak klasör (her kişinin <kod>.csv'si + isteğe bağlı sorunlar.csv) ------------

namespace {

void writeFile(const std::filesystem::path& path, const std::string& text)
{
    std::ofstream(path, std::ios::binary) << text;
}

} // namespace

TEST(ActivityFolderTest, ReadsEveryLogSkipsRulesAndMergesIssues)
{
    const std::filesystem::path folder = std::filesystem::current_path() / "ajan_klasor_test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    writeFile(folder / "AAA111.csv", logOf({"09:00;EKRAN;Depo;mal_kabul;", "09:10;DIGER;;;"}, "AAA111"));
    writeFile(folder / "BBB222.csv", logOf({"09:00;EKRAN;Depo;mal_kabul;", "09:02;HATA;;;Barkod okuma hatası",
                                            "09:03;EKRAN;Depo;mal_kabul;", "09:20;DIGER;;;"}, "BBB222"));
    writeFile(folder / "kurallar.csv", kRules);   // ajanın kuralı: günlük değil, atlanmalı
    writeFile(folder / "sorunlar.csv", "modul;sorun;kok_neden;cozum_maliyeti;giderilebilir_oran\n"
                                       "Depo;Barkod okuma hatası;TEKNIK_HATA;25.000;0,6\n");

    const ImportData data = readActivityFolder(folder);
    ASSERT_TRUE(data.ok()) << data.errors.front().toString();
    EXPECT_EQ(2u, data.attempts.size());
    ASSERT_EQ(1u, data.issues.size());
    EXPECT_DOUBLE_EQ(25000.0, data.issues[0].solutionCost);

    // Hatalı bir günlük: mesajda GERÇEK dosya adı ve satır.
    writeFile(folder / "CCC333.csv", "zaman;kod;olay;modul;is_turu;ad\n03.11.2026 09:00;CCC333;UYKU;;;\n");
    const ImportData broken = readActivityFolder(folder);
    ASSERT_EQ(1u, broken.errors.size());
    EXPECT_EQ("CCC333.csv, satır 2: olay tanınmadı: \"UYKU\" (EKRAN, HATA, KACIS, BOSTA, AKTIF ya da DIGER)",
              broken.errors[0].toString());
    EXPECT_TRUE(broken.attempts.empty());   // ya hepsi ya hiçbiri
    std::filesystem::remove_all(folder);
}

TEST(ActivityFolderTest, EmptyOrMissingFolderIsAnError)
{
    EXPECT_FALSE(readActivityFolder(std::filesystem::current_path() / "olmayan_klasor_xyz").ok());
    const std::filesystem::path folder = std::filesystem::current_path() / "ajan_bos_test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    EXPECT_FALSE(readActivityFolder(folder).ok());
    std::filesystem::remove_all(folder);
}

TEST(ActivityFolderTest, CommittedAgentExampleImports)
{
    // data/import/ajan_ornek: 3 anonim çalışan, 1 Ekim – 27 Kasım 2026 iş günleri, 1.437 iş.
    // Dönem Kasım (27'si Cuma: ay sonundaki hafta sonu hoşgörü içinde). Kurum adı "Ajan: ...".
    const std::filesystem::path folder =
        std::filesystem::path(APPPULSE_SCHEMA_PATH).parent_path() / "import" / "ajan_ornek";
    const ImportData data = readActivityFolder(folder);
    ASSERT_TRUE(data.ok()) << data.errors.front().toString();
    EXPECT_EQ(1437u, data.attempts.size());
    EXPECT_EQ(2u, data.issues.size());

    SqliteDatabase db = apppulse::testing::createSchemaDatabase();
    const DemoSummary demo = seedDemoScenario(db);
    const ImportSummary s = importIntoDatabase(db, data, "ajan_ornek", demo.organizationId, "Ajan");
    EXPECT_EQ("Ajan: ajan_ornek", s.organizationName);
    EXPECT_EQ(2u, s.moduleCount);
    EXPECT_EQ(0u, s.defaultedIssueCount);
    EXPECT_EQ(DateTime(2026, 11, 1), s.period.start);
    EXPECT_EQ(DateTime(2026, 12, 1), s.period.end);
    EXPECT_TRUE(s.period.fullMonth);
}
