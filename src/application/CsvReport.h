#pragma once
// -----------------------------------------------------------------------------
// CsvReport - öncelik listesinin CSV dışa aktarımı (Tampon 7a)
// -----------------------------------------------------------------------------
// Onaylanan kararlar (docs/VARSAYIMLAR.md, Bölüm 15):
//   1. Dışa aktarılan: öncelik listesi (panelde görünen sütunlar).
//   2. Ekranda ne varsa o: seçili modül filtresi, sıralama, kayıtlı varsayımlar.
//   3. Dosyanın başında bilgi bloğu (simüle veri etiketi, dönem, filtre, varsayımlar),
//      bir boş satır, sonra tablo. Dosya panelden ayrılınca da bağlamı yanında taşısın.
//   4. Türkçe Excel biçimi: ayraç ';', UTF-8 BOM, satır sonu CRLF; sayılar hesaplanabilir
//      ("28106,04": binlik ayraçsız, ondalık virgül, birim sütun başlığında).
//   5. Formül enjeksiyonu koruması: = + - @ (ve sekme / satır başı) ile başlayan METİN
//      hücrelerinin önüne ' eklenir. Sayı hücrelerine dokunulmaz (eksi sayı sayı kalır).
//   6. Qt'siz, saf C++: Tamamı testle doğrulanır; panel yalnızca dosyaya yazar.
//
// Neden kütüphane değil? Kurallar az ve net (RFC 4180 + Excel ayrıntıları); bağımlılık
// eklemek yerine elle yazmak hem öğretici hem test edilebilir.
//
// Sayı biçimi bilgisayarın dil ayarına BAĞLI DEĞİL (std::to_chars): Aynı veri her
// makinede aynı dosyayı üretir.

#include "application/DashboardService.h"
#include "domain/Assumptions.h"
#include "domain/DateTime.h"

#include <string>
#include <string_view>
#include <vector>

namespace apppulse::application {

inline constexpr char kCsvSeparator = ';';
inline constexpr std::string_view kCsvLineEnd = "\r\n";
inline constexpr std::string_view kUtf8Bom = "\xEF\xBB\xBF";

// --- Yapı taşları (ayrı ayrı test edilir) ---

// Metin hücresi: formül koruması + gerekirse tırnak ("a;b" -> "\"a;b\"", iç tırnak ikilenir).
std::string csvText(std::string_view text);

// Sayı hücresi: 28106.04 -> "28106,04", -9771.5 -> "-9771,50". NaN / sonsuz -> boş hücre.
std::string csvNumber(double value, int decimals = 2);

// Hazır hücreleri ayraçla birleştirip satır sonu ekler.
std::string csvRow(const std::vector<std::string>& cells);

// --- Rapor ---

struct CsvReportContext {
    std::string organizationName;
    std::string applicationName;
    std::string sourceName;          // "ERP Simülatörü"
    bool simulated = false;
    domain::DateTime periodStart = domain::DateTime(2000, 1, 1);
    domain::DateTime periodEnd = domain::DateTime(2000, 1, 2);   // HARİÇ (rapor son günü yazar)
    std::string moduleFilter;        // "Tüm modüller" ya da modül adı
    std::string sortOrder;           // "Net fayda (ilk yıl)"
    domain::Assumptions assumptions{300.0};
};

// BOM + bilgi bloğu + boş satır + başlık + her öncelik satırı.
std::string buildPriorityCsv(const DashboardData& data, const CsvReportContext& context);

// "apppulse_oncelik_2026-11-01_2026-11-30.csv" (bitiş hariç olduğu için son gün yazılır).
std::string suggestedCsvFileName(const domain::DateTime& periodStart, const domain::DateTime& periodEnd);

} // namespace apppulse::application
