#pragma once
// -----------------------------------------------------------------------------
// CsvImporter - okunan CSV verisini veritabanına yeni bir kurum olarak yazma (Tampon 17b)
// -----------------------------------------------------------------------------
// Onaylı kararlar:
//   - Veri AYNI veritabanına YENİ bir kurum olarak eklenir; demo verisine dokunulmaz (karar 3).
//     Kurum adı "CSV: <klasör>" (ad kullanılıyorsa "(2)", "(3)" eklenir), uygulama
//     "İçe aktarılan uygulama". Varsayımlar verilen kurumdan KOPYALANIR; yatırım tutarı boş.
//   - sorunlar.csv'de olmayan ama denemelerde geçen sorunlar varsayılanlarla oluşturulur
//     (kök neden Teknik hata, maliyet 0, oran 0,5; karar 2).
//   - Ya hepsi ya hiçbiri (karar 5): Tek bir dış transaction. Herhangi bir kayıt başarısız
//     olursa hiçbir şey kalmaz (depoların kendi işlemleri SAVEPOINT olur, SqliteTransaction).
//   - Analiz dönemi: verideki son tam takvim ayı (application/AnalysisPeriod, karar 4).
//
// Olaylar (denemedeki 'sorunlar' sütunu):
//   - Her sorun için bir HATA sürtünme olayı (OTOMATIK, şiddet 2), sorununa bağlı.
//     hata_tekrari İLK soruna yazılır; diğerlerinde tekrar sayısı "bilinmiyor".
//   - Sorun yok ama hata_tekrari dolu: sorunu belirsiz bir hata (sınıflandırılmamış).
//   - Kaçış (kacis_araci + kacis_dk): CALISAN_BILDIRIMI kaynaklı kaçış, ilk soruna bağlı
//     (sorun yoksa sınıflandırılmamış).
//   - Olay zamanı = denemenin başlangıcı (CSV'de olay saati yok).

#include "application/AnalysisPeriod.h"
#include "infrastructure/CsvImport.h"
#include "infrastructure/SqliteDatabase.h"

#include <cstdint>
#include <string>

namespace apppulse::infrastructure {

struct ImportSummary {
    std::int64_t organizationId = 0;
    std::int64_t applicationId = 0;
    std::string organizationName;
    std::string applicationName;
    std::size_t moduleCount = 0;
    std::size_t issueCount = 0;           // oluşturulan sorunlar (varsayılanlılar dahil)
    std::size_t defaultedIssueCount = 0;  // sorunlar.csv'de olmadığı için varsayılanla oluşturulanlar
    std::size_t attemptCount = 0;
    application::AnalysisPeriod period;
};

inline constexpr const char* kImportedApplicationName = "İçe aktarılan uygulama";

// data.ok() olmalı (denetimden geçmiş veri); değilse DomainError, hiçbir şey yazılmaz.
// sourceName: klasör adı (kurum adında ve panelde "Kaynak" olarak). assumptionsFrom: varsayımları
// kopyalanacak kurum (panelde o an gösterilen); o kurumun varsayımı yoksa DomainError.
// sourceKind (Tampon 18d): kurum adının öneki: "CSV" (elle hazırlanmış dosyalar) ya da "Ajan" (ölçüm
// ajanının günlükleri). Kurum adı "<sourceKind>: <sourceName>".
ImportSummary importIntoDatabase(SqliteDatabase& database, const ImportData& data, const std::string& sourceName,
                                 std::int64_t assumptionsFrom, const std::string& sourceKind = "CSV",
                                 bool simulated = false);   // Tampon 21c: SIMULE_VERI.txt

} // namespace apppulse::infrastructure
