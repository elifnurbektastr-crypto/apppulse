#pragma once
// -----------------------------------------------------------------------------
// AnalyticsService - modül kayıp raporunu üreten servis
// -----------------------------------------------------------------------------
// 5a ve 5b'deki parçaları sırayla birleştirir:
//
//   1. Modülün TÜM denemelerini depodan al (baseline için geçmişin tamamı).
//   2. Dönemde başlayan denemelerin iş türleri için beklenen süreyi
//      iş türü başına BİR KEZ hesapla (IBaselineCalculator).
//   3. Dönemdeki her deneme için kayıp (calculateAttemptLoss); sonra sorunların tek
//      başına etkisi (estimateIssueEffects, Tampon 13); sonra her deneme için
//      dağıtma (allocateLoss) -> TL (ICostCalculator).
//   4. Sorun bazında ve toplamda topla; karşılaştırmalı kontrol "atama düşük" diyorsa farkı
//      tahmin olarak ekle (Tampon 15, S3); yıllıklandır, en pahalıdan sırala.
//
// Bağımlılıklar ARAYÜZ olarak dışarıdan verilir (Dependency Injection):
//   - ITaskAttemptRepository: veri nereden gelir? (SQLite, test için sahte)
//   - IBaselineCalculator:    beklenen süre nasıl belirlenir?
//   - ICostCalculator:        dakika TL'ye nasıl çevrilir?
// Servis bunların hiçbirinin somut sınıfını bilmez. Testler sahte depo ve
// sabit baseline ile, veritabanı olmadan çalışır.
//
// Hesaplanan değerler SAKLANMAZ (Bölüm 7): Rapor her istendiğinde güncel veri
// ve güncel varsayımlarla yeniden üretilir; varsayım değişince rakamlar tutarlı kalır.

#include "application/IBaselineCalculator.h"
#include "application/AnnualVolume.h"
#include "application/ICostCalculator.h"
#include "application/ModuleLossReport.h"
#include "domain/Assumptions.h"
#include "domain/ITaskAttemptRepository.h"

namespace apppulse::application {

class AnalyticsService {
public:
    // Üç bağımlılığa da sahip değil (referans); onlar servisten uzun yaşamalı.
    AnalyticsService(const domain::ITaskAttemptRepository& attempts,
                     const IBaselineCalculator& baselineCalculator,
                     const ICostCalculator& costCalculator);

    // Dönem: [periodStart, periodEnd) — başlangıç dahil, bitiş hariç.
    // Dönemde BAŞLAYAN denemeler analiz edilir. periodEnd > periodStart olmalı.
    // Yıllık TL = dönem içi ağırlıklı TL × (yıllık beklenen deneme ÷ dönemdeki deneme)
    // (Tampon 14, AnnualVolume.h). Hacim sabitse bu eski "× 365 / gün" ile aynıdır.
    ModuleLossReport analyzeModule(std::int64_t moduleId,
                                   const domain::DateTime& periodStart,
                                   const domain::DateTime& periodEnd,
                                   const domain::Assumptions& assumptions,
                                   const AnnualizationInput& annualization = {}) const;

private:
    const domain::ITaskAttemptRepository& attempts_;
    const IBaselineCalculator& baselineCalculator_;
    const ICostCalculator& costCalculator_;
};

} // namespace apppulse::application
