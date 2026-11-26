#pragma once
// -----------------------------------------------------------------------------
// DemoScenario - sunum için demo veritabanını kurar (onaylanan senaryo)
// -----------------------------------------------------------------------------
// Kurum "Demo Lojistik A.Ş. (simüle veri)", ERP (yatırım 2.500.000 TL),
// dört modül, beş sorun (dört kök nedenin her biri + önce/sonra demosu için çözülmüş
// bir barkod hatası ve iyileştirme kaydı), varsayımlar (300 TL/saat),
// fatura_kesme için bir MANUEL beklenen süre ve 1 Ekim - 30 Kasım arası
// simüle denemeler. Ekim, medyan için geçmiş; analiz dönemi Kasım.
//
// Tasarlanan hikâye (senaryonun amacı):
//   - En pahalı sorun (stok kaydında zaman aşımı) en öncelikli DEĞİL.
//   - Ucuz çözümlü sorunlar (eğitim, ekran) üstte.
//   - Satın alma süreç uyumsuzluğu: net fayda negatif -> "önerilmez".
//   - (Tampon) Sevkiyat: 9 Kasım'da düzeltilmiş barkod hatası; gerçekleşen tasarruf
//     tahminin altında kalır ("tahmini tasarruf ≠ gerçekleşen tasarruf").
//
// Her şey repository'ler üzerinden kaydedilir (ham SQL yok); yani demo kurulumu
// aynı zamanda tüm kayıt katmanının uçtan uca bir kullanımıdır.

#include "domain/DateTime.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace apppulse::infrastructure {

class SqliteDatabase;

struct DemoModule {
    std::int64_t id = 0;
    std::string name;
};

struct DemoSummary {
    std::int64_t organizationId = 0;
    std::int64_t applicationId = 0;
    std::string organizationName;
    std::string applicationName;
    std::vector<DemoModule> modules;
    std::size_t attemptCount = 0;
    std::string sourceName;   // "ERP Simülatörü"
};

// Demo veri sabitleri (panel ve demo programı da kullanır).
inline const std::string kDemoOrganizationName = "Demo Lojistik A.Ş. (simüle veri)";
inline const domain::DateTime kDemoHistoryStart = domain::DateTime(2026, 10, 1);
inline const domain::DateTime kDemoAnalysisStart = domain::DateTime(2026, 11, 1);
inline const domain::DateTime kDemoAnalysisEnd = domain::DateTime(2026, 12, 1);   // hariç
// Önce/sonra demosu: Sevkiyat modülündeki barkod hatası bu tarihte düzeltildi (Pazartesi).
inline const domain::DateTime kDemoInterventionDate = domain::DateTime(2026, 11, 9);

// data/schema.sql sonundaki "PRAGMA user_version" ile aynı olmalı (DemoScenarioTest denetler).
// 5: Tampon 21c, organization.simulated (sürüm 4 dosyalar yerinde yükseltilir, veri kaybolmaz).
inline constexpr std::int64_t kSchemaVersion = 5;

// BOŞ bir veritabanına (şema yüklenmiş) demo verisini yazar.
// Aynı veritabanına ikinci kez çağrılırsa kurum adı benzersiz olduğu için DatabaseError.
DemoSummary seedDemoScenario(SqliteDatabase& database, unsigned seed = 42);

// Panel açılışı için: Veritabanı boşsa şemayı (schemaPath) yükler ve demo verisini
// kurar; demo verisi zaten varsa onu bulup özetini döndürür (tekrar kurmaz).
DemoSummary openOrCreateDemo(SqliteDatabase& database, const std::string& schemaPath, unsigned seed = 42);

// "Demo verisini yeniden oluştur": Tüm tablolardaki satırları siler (şema kalır)
// ve demo verisini baştan kurar. Tek transaction değildir; yarıda kalırsa tekrar çağrılabilir.
// Tampon 21c: Bir kurumu (içe aktarılmış veri kaynağını) bütün verisiyle siler: denemeler, olaylar, sorunlar,
// iyileştirmeler, varsayımlar. Tek işlemde (ya hepsi ya hiçbiri). Demo kurumu silinemez (DatabaseError).
void deleteOrganization(SqliteDatabase& database, std::int64_t organizationId);

DemoSummary recreateDemo(SqliteDatabase& database, unsigned seed = 42);

} // namespace apppulse::infrastructure
