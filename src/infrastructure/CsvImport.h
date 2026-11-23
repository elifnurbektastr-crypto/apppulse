#pragma once
// -----------------------------------------------------------------------------
// CsvImport - kullanıcının kendi verisini CSV'den okuma ve denetleme (Tampon 17a)
// -----------------------------------------------------------------------------
// İki dosya (onaylı 5 karar, docs/ICE_AKTARMA.md):
//   denemeler.csv (zorunlu) - her satır bir iş denemesi:
//     modul;is_turu;kullanici_kodu;baslangic;bitis;sonuc;is_buyuklugu;sorunlar;hata_tekrari;kacis_araci;kacis_dk
//   sorunlar.csv (isteğe bağlı) - her satır bir sorun:
//     modul;sorun;kok_neden;cozum_maliyeti;giderilebilir_oran
//
// Biçim: ';' ayraç (Türkçe Excel varsayılanı), UTF-8 (BOM olabilir), ondalık virgül
// ("0,6"; "40.000" binlik). Tarih "03.11.2026 09:15" ya da "2026-11-03T09:15[:00]".
// Sütun sırası serbest (başlık satırına göre eşlenir); bilinmeyen sütun HATA sayılır
// (yazım yanlışı sessizce yok sayılmasın).
//
// Bu dosya yalnızca OKUR ve DENETLER: Veritabanına yazmaz (17b). Hata varsa satır numarasıyla
// listeler; çağıran, tek hata bile varsa hiçbir şey eklememeli (karar 5: ya hepsi ya hiçbiri).
//
// Neden infrastructure? Dosya biçimi (CSV, ayraç, tarih yazımı) bir dış dünya ayrıntısıdır;
// domain ve application bunu bilmez. Qt kullanılmaz: Okuyucu Qt olmadan test edilir.

#include "domain/DateTime.h"
#include "domain/Enums.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace apppulse::infrastructure {

struct ImportedAttempt {
    int line = 0;                       // dosyadaki satır numarası (başlık = 1)
    std::string module;
    std::string taskType;
    std::string userCode;               // KVKK: kişi adı değil, anonim kod olmalı
    domain::DateTime startedAt = domain::DateTime(2000, 1, 1);
    std::optional<domain::DateTime> endedAt;
    domain::TaskOutcome outcome = domain::TaskOutcome::SistemdeTamamlandi;
    std::optional<int> workUnits;
    std::vector<std::string> issues;    // '|' ile ayrılmış sorun adları (birden çok olabilir)
    std::optional<int> retryCount;      // ilk soruna bağlı hatanın tekrar sayısı
    std::optional<std::string> escapeTool;   // ilk soruna bağlı kaçış: araç ...
    std::optional<double> escapeMinutes;     // ... ve dakika (ikisi birlikte)
};

struct ImportedIssue {
    int line = 0;
    std::string module;
    std::string title;
    domain::RootCause rootCause = domain::RootCause::TeknikHata;
    double solutionCost = 0.0;
    double remediableRatio = 0.5;
};

struct ImportError {
    std::string file;      // "denemeler.csv" / "sorunlar.csv"
    int line = 0;          // 0 = dosyanın tamamı (ör. başlık eksik)
    std::string message;   // Türkçe, kullanıcıya gösterilecek

    std::string toString() const;   // "denemeler.csv, satır 14: bitiş başlangıçtan önce"
};

struct ImportData {
    std::vector<ImportedAttempt> attempts;
    std::vector<ImportedIssue> issues;
    std::vector<ImportError> errors;

    bool ok() const { return errors.empty(); }
};

inline constexpr std::string_view kAttemptsFileName = "denemeler.csv";
inline constexpr std::string_view kIssuesFileName = "sorunlar.csv";

// Dosya içeriklerinden okur (testler bunu kullanır). issuesCsv boşsa sorun listesi yok.
ImportData parseImport(std::string_view attemptsCsv, std::optional<std::string_view> issuesCsv);

// Tampon 18d: Yalnızca sorun listesini (sorunlar.csv) okur; sonuçlar data.issues / data.errors'a eklenir.
// Ajan günlükleri gibi denemeleri başka kaynaktan gelen içe aktarmalar için.
void parseIssueList(std::string_view issuesCsv, ImportData& data);

// Klasördeki denemeler.csv (zorunlu) ve sorunlar.csv (varsa) dosyalarını okur.
ImportData readImportFolder(const std::filesystem::path& folder);

// --- Yardımcılar (ayrı test edilir) ---------------------------------------------------------

// CSV metnini satırlara ve hücrelere böler: ';' ayraç, "..." tırnaklı hücre ("" = tırnak),
// tırnak içinde satır sonu olabilir. BOM ve CRLF temizlenir. Boş satırlar atlanır; her satırın
// dosyadaki satır numarası korunur.
struct CsvRow {
    int line = 0;
    std::vector<std::string> cells;
};
std::vector<CsvRow> splitCsv(std::string_view text);

// Tampon 18b: Diğer CSV okuyucuları (olay günlüğü, eşleme kuralları) için ortak yardımcılar.
std::string trimCell(std::string_view text);   // baştaki/sondaki boşluk ve sekme
// Başlık satırındaki sütun adları (küçük harf, kırpılmış) -> sütun sırası. Boş adlar atlanır.
std::map<std::string, std::size_t> columnIndex(const CsvRow& header);
// Satırın verilen sütunu (kırpılmış); sütun yoksa ya da satır kısaysa boş.
std::string cellAt(const CsvRow& row, const std::map<std::string, std::size_t>& index, const std::string& name);

// "0,6" / "40.000" / "1.250,5" / "2.5" -> sayı; sayı değilse boş.
std::optional<double> parseTurkishNumber(std::string_view text);

// "03.11.2026 09:15[:30]" ya da "2026-11-03T09:15[:30]" (T yerine boşluk da olur) -> tarih.
std::optional<domain::DateTime> parseImportDate(std::string_view text);

} // namespace apppulse::infrastructure
