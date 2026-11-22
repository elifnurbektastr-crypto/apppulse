#pragma once
// -----------------------------------------------------------------------------
// ValidationScenarios - yöntemin doğrulama deneyi (Tampon 11, docs/DOGRULAMA.md)
// -----------------------------------------------------------------------------
// Sorun (değerlendirmedeki 1. eleştiri): Demo simülatörü, atama kuralının varsaydığı
// mekanizmayla veri üretiyor; bu yüzden sistem hep "doğru" çıkıyor (kendini doğrulama).
//
// Deney: GERÇEK kaybı bilinen veri setleri üretilir. Üretici her denemenin hangi sorundan
// gerçekte kaç dakika kaybettiğini kaydeder ("gerçek kayıp"). AppPulse bunu bilmeden kendi
// yöntemiyle hesaplar; sonuçlar karşılaştırılır. Senaryolar kuralın varsayımlarını BİLEREK
// bozar:
//   S0 Temel           - mevcut mekanizma (kod doğru mu?)
//   S1 Zor iş yanlılığı - gizli zorluk hem hatayı hem süreyi artırır
//   S2 Aynı işte iki sorun - B sorunu yalnızca A ile birlikte görülür, yavaşlatmaz
//   S3 Hafif yavaşlatma - hata işi %20 uzatır (yavaşlık eşiği 1,33'ün altında)
//   S4 Mevsimsellik    - Kasım hacmi yılın geri kalanının iki katı
//
// Karşılaştırma AĞIRLIKSIZ dakika/TL ile yapılır: Gerçek kaybın "güveni" yoktur; güven
// katsayıları kıyası bozardı. Her senaryo bellekteki ayrı bir SQLite veritabanında, gerçek
// depolar ve gerçek hesap servisleriyle çalışır (demo verisine ve panele dokunmaz).
// Sabit tohum: Her çalıştırmada aynı sonuç.
//
// Neden ayrı bir hedef (apppulse_validation_lib)? Ürün kodu değil, deney kodu; ama hem
// konsol programı hem testler aynı senaryoları kullanmalı (bulgular testlerle sabitlenir).

#include "application/AnnualVolume.h"
#include "application/ComparativeCheck.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::validation {

// Bir sorun için gerçek ↔ AppPulse karşılaştırması (analiz dönemi: Kasım).
struct IssueComparison {
    std::string issueTitle;
    double trueMinutes = 0.0;            // üreticinin kaydettiği gerçek kayıp (dönem)
    double measuredMinutes = 0.0;        // AppPulse: ölçülen + tahmini (ağırlıksız, dönem)
    double trueAnnualTl = 0.0;           // gerçek yıllık TL (S4'te gerçek yıl hacmiyle)
    double appAnnualTl = 0.0;            // AppPulse yıllık TL (ağırlıksız, × 365 / gün)
    double relativeError = 0.0;          // (AppPulse − gerçek) / gerçek; gerçek 0 ise AppPulse dk
    application::Consistency consistency = application::Consistency::InsufficientData;
    std::optional<double> comparativeRatio;
    double comparativeMinutes = 0.0;
};

struct ScenarioResult {
    std::string code;          // "S0"
    std::string name;
    std::string question;      // neyi sınar
    std::vector<IssueComparison> issues;
    bool rankingPreserved = true;   // AppPulse'un kayıp sırası gerçek sırayla aynı mı
    application::AnnualVolume volume;   // Tampon 14: yıllıklandırmada kullanılan hacim
};

// Tüm senaryoları sırayla çalıştırır. schemaPath: data/schema.sql. seed: üretici tohumu.
std::vector<ScenarioResult> runValidation(const std::string& schemaPath, unsigned seed = 2026);

} // namespace apppulse::validation
