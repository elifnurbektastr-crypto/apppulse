// Tampon 18c: Ajanın kayıt çekirdeği (Windows'suz): örnekler -> olay günlüğü satırları.

#include "infrastructure/ActivityRecorder.h"

#include <gtest/gtest.h>

#include <set>
#include <string>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

const std::string kRules = "tur;uygulama;baslik_icerir;modul;is_turu;ad\n"
                           "HATA;erp.exe;Hata;;;Barkod okuma hatası\n"
                           "EKRAN;erp.exe;Mal Kabul;Depo;mal_kabul;\n"
                           "KACIS;excel.exe;;;;Excel\n";

WindowSample at(int hour, int minute, int second, const std::string& app, const std::string& title,
                double idleSeconds = 0.0)
{
    return {DateTime(2026, 11, 3, hour, minute, second), app, title, idleSeconds};
}

// Bir oturumu kaydeder; günlük dosyasının metnini döndürür (ajanın yazacağı gibi).
std::string record(ActivityRecorder& recorder, const std::vector<WindowSample>& samples, const DateTime& stopAt)
{
    std::string text = activityLogHeader();
    for (const WindowSample& s : samples) {
        for (const ActivityEvent& e : recorder.observe(s)) {
            text += formatActivityEvent(e);
        }
    }
    for (const ActivityEvent& e : recorder.stop(stopAt)) {
        text += formatActivityEvent(e);
    }
    return text;
}

} // namespace

TEST(ActivityRecorderTest, OnlyChangesAreWrittenAndNoRawTitleOrForeignAppLeaks)
{
    ActivityRecorder recorder(parseActivityRules(kRules), "A7K2Q9");
    const std::string log = record(recorder,
        {at(9, 0, 0, "chrome.exe", "Gelen kutusu - ayse.yilmaz@firma.com"),   // DIGER: yazılmaz (iş yok)
         at(9, 0, 5, "erp.exe", "LOGO - Mal Kabul Fişi No 4711 - Tedarikçi: Yılmaz Ltd."),
         at(9, 0, 6, "erp.exe", "LOGO - Mal Kabul Fişi No 4711 - Tedarikçi: Yılmaz Ltd."),   // aynı: satır yok
         at(9, 3, 0, "erp.exe", "Hata: barkod okunamadı"),
         at(9, 3, 20, "erp.exe", "LOGO - Mal Kabul Fişi No 4711 - Tedarikçi: Yılmaz Ltd."),
         at(9, 5, 0, "excel.exe", "fiyatlar_ayse.xlsx"),
         at(9, 15, 0, "erp.exe", "LOGO - Mal Kabul Fişi No 4711 - Tedarikçi: Yılmaz Ltd."),
         at(9, 20, 0, "chrome.exe", "Gelen kutusu - ayse.yilmaz@firma.com")},
        DateTime(2026, 11, 3, 9, 30, 0));

    EXPECT_EQ("zaman;kod;olay;modul;is_turu;ad\r\n"
              "03.11.2026 09:00:05;A7K2Q9;EKRAN;Depo;mal_kabul;\r\n"
              "03.11.2026 09:03:00;A7K2Q9;HATA;;;Barkod okuma hatası\r\n"
              "03.11.2026 09:03:20;A7K2Q9;EKRAN;Depo;mal_kabul;\r\n"
              "03.11.2026 09:05:00;A7K2Q9;KACIS;;;Excel\r\n"
              "03.11.2026 09:15:00;A7K2Q9;EKRAN;Depo;mal_kabul;\r\n"
              "03.11.2026 09:20:00;A7K2Q9;DIGER;;;\r\n",
              log);
    // KVKK: Başlıktaki belge no, firma adı, kişi adı, e-posta ve başka uygulamalar yazılmaz.
    for (const char* secret : {"4711", "Yılmaz", "ayse", "chrome", "xlsx", "LOGO", "erp.exe"}) {
        EXPECT_EQ(std::string::npos, log.find(secret)) << secret;
    }
}

TEST(ActivityRecorderTest, RecordedLogConvertsToTheExpectedTask)
{
    // Uçtan uca (Windows'suz): kayıt -> günlük metni -> okuma -> dönüştürme.
    ActivityRecorder recorder(parseActivityRules(kRules), "A7K2Q9");
    const std::string log = record(recorder,
        {at(9, 0, 0, "erp.exe", "Mal Kabul"), at(9, 3, 0, "erp.exe", "Hata"), at(9, 3, 20, "erp.exe", "Mal Kabul"),
         at(9, 5, 0, "excel.exe", "x"), at(9, 15, 0, "erp.exe", "Mal Kabul"), at(9, 20, 0, "notepad.exe", "y")},
        DateTime(2026, 11, 3, 9, 30, 0));
    const ActivityLog parsed = parseActivityLog(log);
    ASSERT_TRUE(parsed.ok()) << parsed.errors.front().toString();
    const ImportData data = convertActivityLog(parsed.events);
    ASSERT_EQ(1u, data.attempts.size());
    const ImportedAttempt& a = data.attempts[0];
    EXPECT_DOUBLE_EQ(20.0, a.startedAt.minutesUntil(*a.endedAt));   // 10 dk ekran + 10 dk Excel
    EXPECT_EQ(std::vector<std::string>{"Barkod okuma hatası"}, a.issues);
    EXPECT_DOUBLE_EQ(10.0, *a.escapeMinutes);
    EXPECT_EQ(TaskOutcome::SistemdeTamamlandi, a.outcome);
}

TEST(ActivityRecorderTest, IdleIsStampedAtTheLastTouch)
{
    ActivityRecorder recorder(parseActivityRules(kRules), "A7K2Q9");
    std::vector<ActivityEvent> events;
    for (const WindowSample& s : {at(9, 0, 0, "erp.exe", "Mal Kabul"),
                                  at(9, 11, 59, "erp.exe", "Mal Kabul", 119.0),   // 2 dk'ya 1 sn var
                                  at(9, 12, 0, "erp.exe", "Mal Kabul", 120.0),    // eşik: BOSTA 09:10
                                  at(9, 30, 0, "erp.exe", "Mal Kabul", 1200.0),   // hâlâ boşta: satır yok
                                  at(9, 31, 0, "erp.exe", "Mal Kabul", 0.0)}) {   // döndü: AKTIF
        for (ActivityEvent& e : recorder.observe(s)) {
            events.push_back(std::move(e));
        }
    }
    ASSERT_EQ(3u, events.size());
    EXPECT_EQ(ActivityKind::Screen, events[0].kind);
    EXPECT_EQ(ActivityKind::Idle, events[1].kind);
    EXPECT_EQ(DateTime(2026, 11, 3, 9, 10, 0), events[1].at);
    EXPECT_EQ(ActivityKind::Active, events[2].kind);
    EXPECT_EQ(DateTime(2026, 11, 3, 9, 31, 0), events[2].at);
}

TEST(ActivityRecorderTest, StopClosesAnOpenScreenOnlyOnce)
{
    ActivityRecorder recorder(parseActivityRules(kRules), "A7K2Q9");
    recorder.observe(at(9, 0, 0, "erp.exe", "Mal Kabul"));
    EXPECT_EQ(1u, recorder.stop(DateTime(2026, 11, 3, 9, 10, 0)).size());   // DIGER
    EXPECT_TRUE(recorder.stop(DateTime(2026, 11, 3, 9, 11, 0)).empty());   // zaten kapalı
    // Duraklatmadan dönünce aynı ekran yeniden yazılır (yeni iş).
    EXPECT_EQ(1u, recorder.observe(at(9, 20, 0, "erp.exe", "Mal Kabul")).size());
}

TEST(ActivityRecorderTest, CellsWithSeparatorsAreQuoted)
{
    ActivityEvent e;
    e.at = DateTime(2026, 11, 3, 9, 0, 0);
    e.userCode = "A7K2Q9";
    e.kind = ActivityKind::Error;
    e.name = "Hata; \"kritik\"";
    const std::string line = formatActivityEvent(e);
    EXPECT_EQ("03.11.2026 09:00:00;A7K2Q9;HATA;;;\"Hata; \"\"kritik\"\"\"\r\n", line);
    const ActivityLog back = parseActivityLog(activityLogHeader() + line);
    ASSERT_TRUE(back.ok());
    EXPECT_EQ("Hata; \"kritik\"", back.events[0].name);   // geri okununca aynı
}

TEST(ActivityRecorderTest, AnonymousCodesAreRandomAndUnambiguous)
{
    std::mt19937 random(2026);
    std::set<std::string> codes;
    for (int i = 0; i < 200; ++i) {
        const std::string code = generateAnonymousCode(random);
        ASSERT_EQ(6u, code.size());
        EXPECT_EQ(std::string::npos, code.find_first_of("IO01")) << code;   // karışan harfler yok
        codes.insert(code);
    }
    EXPECT_EQ(200u, codes.size());   // tekrar yok (32^6 ≈ 1 milyar olasılık)
}
