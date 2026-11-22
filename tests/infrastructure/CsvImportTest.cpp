// Tampon 17a: CSV içe aktarma okuyucusu ve denetleyicisi (veritabanısız).

#include "infrastructure/CsvImport.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

using namespace apppulse::domain;
using namespace apppulse::infrastructure;

namespace {

// Plandaki örnek (docs/ICE_AKTARMA.md).
const std::string kAttempts =
    "modul;is_turu;kullanici_kodu;baslangic;bitis;sonuc;is_buyuklugu;sorunlar;hata_tekrari;kacis_araci;kacis_dk\n"
    "Stok;stok_guncelleme;K017;03.11.2026 09:15;03.11.2026 09:41;SISTEMDE;7;Kayıt zaman aşımı;3;;\n"
    "Stok;stok_guncelleme;K004;03.11.2026 10:02;03.11.2026 10:14;SISTEMDE;;;;;\n"
    "Fatura;fatura_kesme;K011;03.11.2026 11:20;03.11.2026 11:58;BASKA_YOLDA;;Fatura ekranı karmaşık;1;Excel;20\n";

const std::string kIssues =
    "modul;sorun;kok_neden;cozum_maliyeti;giderilebilir_oran\n"
    "Stok;Kayıt zaman aşımı;TEKNIK_HATA;40.000;0,6\n";

// Yalnızca başlık + verilen satırlar (hata testleri için).
std::string attemptsWith(const std::string& rows)
{
    return "modul;is_turu;kullanici_kodu;baslangic;bitis;sonuc;sorunlar;kacis_araci;kacis_dk\n" + rows;
}

} // namespace

// --- splitCsv -----------------------------------------------------------------------------

TEST(CsvImportTest, SplitHandlesBomCrlfQuotesAndBlankLines)
{
    const std::string text = "\xEF\xBB\xBF" "a;b\r\n"
                             "\r\n"
                             "\"x;y\";\"say \"\"merhaba\"\"\"\r\n"
                             "\"iki\nsatır\";son";   // son satırda satır sonu yok
    const auto rows = splitCsv(text);
    ASSERT_EQ(3u, rows.size());
    EXPECT_EQ((std::vector<std::string>{"a", "b"}), rows[0].cells);
    EXPECT_EQ(1, rows[0].line);
    EXPECT_EQ((std::vector<std::string>{"x;y", "say \"merhaba\""}), rows[1].cells);
    EXPECT_EQ(3, rows[1].line);   // boş 2. satır atlandı ama numara korundu
    EXPECT_EQ((std::vector<std::string>{"iki\nsatır", "son"}), rows[2].cells);
    EXPECT_EQ(4, rows[2].line);
}

// --- sayı ve tarih -----------------------------------------------------------------------------

TEST(CsvImportTest, TurkishNumbers)
{
    EXPECT_DOUBLE_EQ(0.6, *parseTurkishNumber("0,6"));
    EXPECT_DOUBLE_EQ(40000.0, *parseTurkishNumber("40.000"));
    EXPECT_DOUBLE_EQ(2500000.0, *parseTurkishNumber("2.500.000"));
    EXPECT_DOUBLE_EQ(1250.5, *parseTurkishNumber("1.250,5"));
    EXPECT_DOUBLE_EQ(2.5, *parseTurkishNumber("2.5"));
    EXPECT_DOUBLE_EQ(20.0, *parseTurkishNumber(" 20 "));
    EXPECT_FALSE(parseTurkishNumber("").has_value());
    EXPECT_FALSE(parseTurkishNumber("yirmi").has_value());
    EXPECT_FALSE(parseTurkishNumber("12 dk").has_value());
}

TEST(CsvImportTest, DatesInBothFormats)
{
    const DateTime expected(2026, 11, 3, 9, 15, 0);
    EXPECT_EQ(expected, *parseImportDate("03.11.2026 09:15"));
    EXPECT_EQ(expected, *parseImportDate("2026-11-03T09:15"));
    EXPECT_EQ(expected, *parseImportDate("2026-11-03 09:15:00"));
    EXPECT_EQ(DateTime(2026, 11, 3, 9, 15, 30), *parseImportDate("3.11.2026 9:15:30"));
    EXPECT_FALSE(parseImportDate("31.02.2026 09:15").has_value());   // geçersiz gün
    EXPECT_FALSE(parseImportDate("03.11.2026").has_value());         // saat zorunlu
    EXPECT_FALSE(parseImportDate("11/03/2026 09:15").has_value());   // desteklenmeyen biçim
}

// --- geçerli dosyalar ---------------------------------------------------------------------------

TEST(CsvImportTest, ParsesThePlanExample)
{
    const ImportData data = parseImport(kAttempts, std::string_view(kIssues));
    ASSERT_TRUE(data.ok()) << data.errors.front().toString();
    ASSERT_EQ(3u, data.attempts.size());

    const ImportedAttempt& first = data.attempts[0];
    EXPECT_EQ(2, first.line);
    EXPECT_EQ("Stok", first.module);
    EXPECT_EQ("stok_guncelleme", first.taskType);
    EXPECT_EQ("K017", first.userCode);
    EXPECT_EQ(DateTime(2026, 11, 3, 9, 15, 0), first.startedAt);
    EXPECT_EQ(DateTime(2026, 11, 3, 9, 41, 0), *first.endedAt);
    EXPECT_EQ(TaskOutcome::SistemdeTamamlandi, first.outcome);
    EXPECT_EQ(7, first.workUnits);
    EXPECT_EQ(std::vector<std::string>{"Kayıt zaman aşımı"}, first.issues);
    EXPECT_EQ(3, first.retryCount);
    EXPECT_FALSE(first.escapeTool.has_value());

    const ImportedAttempt& clean = data.attempts[1];
    EXPECT_TRUE(clean.issues.empty());
    EXPECT_FALSE(clean.workUnits.has_value());
    EXPECT_FALSE(clean.retryCount.has_value());

    const ImportedAttempt& escape = data.attempts[2];
    EXPECT_EQ(TaskOutcome::BaskaYoldaTamamlandi, escape.outcome);
    EXPECT_EQ("Excel", *escape.escapeTool);
    EXPECT_DOUBLE_EQ(20.0, *escape.escapeMinutes);

    ASSERT_EQ(1u, data.issues.size());
    EXPECT_EQ(RootCause::TeknikHata, data.issues[0].rootCause);
    EXPECT_DOUBLE_EQ(40000.0, data.issues[0].solutionCost);
    EXPECT_DOUBLE_EQ(0.6, data.issues[0].remediableRatio);
}

TEST(CsvImportTest, ColumnOrderIsFreeAndHeaderCaseIgnored)
{
    const ImportData data = parseImport("SONUC;Modul;baslangic;bitis;kullanici_kodu;is_turu\n"
                                        "terk;Stok;03.11.2026 09:15;;K1;sayim\n",
                                        std::nullopt);
    ASSERT_TRUE(data.ok()) << data.errors.front().toString();
    EXPECT_EQ(TaskOutcome::Terk, data.attempts[0].outcome);   // küçük harf de kabul
    EXPECT_FALSE(data.attempts[0].endedAt.has_value());       // terk: bitiş boş olabilir
}

TEST(CsvImportTest, SeveralIssuesPerAttemptAreSplitByBar)
{
    // S2: Bir denemede birden çok sorun olabilir; tekrar eden ad bir kez alınır.
    const ImportData data = parseImport(
        attemptsWith("Stok;t;K1;03.11.2026 09:15;03.11.2026 09:30;SISTEMDE; A | B |A;;\n"), std::nullopt);
    ASSERT_TRUE(data.ok());
    EXPECT_EQ((std::vector<std::string>{"A", "B"}), data.attempts[0].issues);
}

TEST(CsvImportTest, IssueDefaultsWhenColumnsAreEmpty)
{
    const ImportData data = parseImport(kAttempts, std::string_view("modul;sorun\nStok;Yeni sorun\n"));
    ASSERT_TRUE(data.ok());
    EXPECT_EQ(RootCause::TeknikHata, data.issues[0].rootCause);   // karar 2: varsayılanlar
    EXPECT_DOUBLE_EQ(0.0, data.issues[0].solutionCost);
    EXPECT_DOUBLE_EQ(0.5, data.issues[0].remediableRatio);
}

// --- hatalar (karar 5: satır numarasıyla) ------------------------------------------------------

TEST(CsvImportTest, HeaderProblemsStopTheFile)
{
    const ImportData data =
        parseImport("modul;is_turu;kullanici_kodu;baslangic;sonuc;baslngic_saati\nStok;t;K1;x;y;z\n", std::nullopt);
    ASSERT_EQ(1u, data.errors.size());   // satırlar denetlenmez (anlamsız hata yığını olmasın)
    EXPECT_EQ("denemeler.csv, satır 1: bilinmeyen sütun \"baslngic_saati\" (yazım yanlışı olabilir)",
              data.errors[0].toString());

    const ImportData missing = parseImport("modul;is_turu;baslangic;sonuc\n", std::nullopt);
    ASSERT_EQ(1u, missing.errors.size());
    EXPECT_EQ("denemeler.csv, satır 1: zorunlu sütun eksik: \"kullanici_kodu\"", missing.errors[0].toString());
}

TEST(CsvImportTest, RowErrorsCarryLineNumbersAndRowsAreNotKept)
{
    const ImportData data = parseImport(attemptsWith(
        "Stok;t;K1;03.11.2026 09:15;03.11.2026 09:00;SISTEMDE;;;\n"     // 2: bitiş önce
        "Stok;t;K1;03.11.2026 09:15;03.11.2026 09:30;BITTI;;;\n"        // 3: sonuç
        "Stok;t;;03.11.2026 09:15;03.11.2026 09:30;SISTEMDE;;Excel;\n"  // 4: kod boş + kaçış eksik
        "Stok;t;K1;03.11.2026 09:15;;SISTEMDE;;;\n"                    // 5: bitiş boş ama terk değil
        "Stok;t;K1;03.11.2026 09:15;03.11.2026 09:30;SISTEMDE;;;\n"),   // 6: geçerli
        std::nullopt);
    EXPECT_FALSE(data.ok());
    ASSERT_EQ(5u, data.errors.size());
    EXPECT_EQ("denemeler.csv, satır 2: bitiş başlangıçtan önce", data.errors[0].toString());
    EXPECT_EQ(3, data.errors[1].line);
    EXPECT_EQ(4, data.errors[2].line);
    EXPECT_EQ(4, data.errors[3].line);
    EXPECT_EQ("denemeler.csv, satır 5: bitiş boş: yalnızca terk edilen (TERK) işlerde bitiş boş olabilir",
              data.errors[4].toString());
    ASSERT_EQ(1u, data.attempts.size());   // hatalı satırlar listeye girmez
    EXPECT_EQ(6, data.attempts[0].line);
}

TEST(CsvImportTest, IssueFileErrors)
{
    const ImportData data = parseImport(kAttempts, std::string_view("modul;sorun;kok_neden;giderilebilir_oran\n"
                                                                     "Stok;A;YAZILIM;0,5\n"     // 2: kök neden
                                                                     "Stok;B;TEKNIK_HATA;1,4\n" // 3: oran
                                                                     "Stok;C;;\n"
                                                                     "Stok;C;;\n"));            // 5: tekrar
    ASSERT_EQ(3u, data.errors.size());
    EXPECT_EQ("sorunlar.csv", data.errors[0].file);
    EXPECT_EQ(2, data.errors[0].line);
    EXPECT_EQ(3, data.errors[1].line);
    EXPECT_EQ("sorunlar.csv, satır 5: aynı sorun iki kez var: Stok / C", data.errors[2].toString());
}

TEST(CsvImportTest, EmptyAttemptsFileIsAnError)
{
    EXPECT_FALSE(parseImport("", std::nullopt).ok());
    const ImportData headerOnly = parseImport(attemptsWith(""), std::nullopt);
    ASSERT_EQ(1u, headerOnly.errors.size());
    EXPECT_EQ("denemeler.csv: hiç deneme satırı yok", headerOnly.errors[0].toString());
}

// --- klasörden okuma -----------------------------------------------------------------------------

TEST(CsvImportTest, ReadsFolderAndReportsMissingFile)
{
    // Derleme klasöründe (Türkçe karakterli kullanıcı yoluna değil) geçici bir klasör.
    const std::filesystem::path folder = std::filesystem::current_path() / "csv_import_test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);

    const ImportData missing = readImportFolder(folder);
    ASSERT_EQ(1u, missing.errors.size());
    EXPECT_EQ("denemeler.csv", missing.errors[0].file);

    std::ofstream(folder / "denemeler.csv", std::ios::binary) << kAttempts;
    const ImportData withoutIssues = readImportFolder(folder);   // sorunlar.csv isteğe bağlı
    ASSERT_TRUE(withoutIssues.ok());
    EXPECT_EQ(3u, withoutIssues.attempts.size());
    EXPECT_TRUE(withoutIssues.issues.empty());

    std::ofstream(folder / "sorunlar.csv", std::ios::binary) << kIssues;
    EXPECT_EQ(1u, readImportFolder(folder).issues.size());
    std::filesystem::remove_all(folder);
}
