// Tampon 14a (S4 düzeltmesi): Yıllıklandırmada kullanılan iş hacmi.

#include "application/AnnualVolume.h"
#include "application/AssumptionChanges.h"
#include "application/DashboardService.h"
#include "application/DisplayNames.h"
#include "domain/DomainError.h"
#include "support/FakeRepositories.h"

#include <gtest/gtest.h>

using namespace apppulse::application;
using namespace apppulse::domain;

namespace {

const DateTime kNov = DateTime(2026, 11, 1);
const DateTime kDec = DateTime(2026, 12, 1);   // dönem: Kasım, 30 gün

// [from, to) arasında her gün 'perDay' deneme (09:00'dan itibaren saatte bir).
void addDaily(std::vector<TaskAttempt>& attempts, const DateTime& from, const DateTime& to, int perDay)
{
    for (DateTime day = from; day < to; day = day.plusMinutes(24.0 * 60.0)) {
        for (int i = 0; i < perDay; ++i) {
            const DateTime start = day.plusMinutes(9.0 * 60.0 + i * 60.0);
            attempts.emplace_back(1, "stok_guncelleme", "u", start, start.plusMinutes(10.0),
                                  TaskOutcome::SistemdeTamamlandi);
        }
    }
}

} // namespace

TEST(AnnualVolumeTest, OnlyPeriodDataGivesTheOldFactor)
{
    // Hacim hakkında dönemden başka bilgi yok: × 365 / 30 (eski kural), uyarı yok.
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, kNov, kDec, 2);
    const AnnualVolume volume = estimateAnnualVolume(attempts, kNov, kDec);
    EXPECT_EQ(VolumeSource::PartialHistory, volume.source);
    EXPECT_EQ(60, volume.periodAttempts);
    EXPECT_NEAR(365.0 / 30.0, volume.factor(), 1e-9);
    EXPECT_FALSE(volume.intensityRatio.has_value());
    EXPECT_FALSE(volume.seasonalityWarning);
}

TEST(AnnualVolumeTest, BusyPeriodIsNotTakenAsTheWholeYear)
{
    // S4'ün küçük hâli: Ekim günde 1, Kasım günde 2. Hacim = 91 deneme / 61 gün × 365.
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2026, 10, 1), kNov, 1);
    addDaily(attempts, kNov, kDec, 2);
    const AnnualVolume volume = estimateAnnualVolume(attempts, kNov, kDec);

    EXPECT_EQ(VolumeSource::PartialHistory, volume.source);
    EXPECT_NEAR(61.0, volume.historyDays, 1e-9);
    EXPECT_NEAR(91.0 / 61.0 * 365.0, volume.annualAttempts, 1e-9);
    EXPECT_NEAR(91.0 / 61.0 * 365.0 / 60.0, volume.factor(), 1e-9);   // 9,08 (eski 12,17)
    ASSERT_TRUE(volume.intensityRatio.has_value());
    EXPECT_NEAR(2.0 / 1.0, *volume.intensityRatio, 1e-9);
    EXPECT_TRUE(volume.seasonalityWarning);
}

TEST(AnnualVolumeTest, SmallDifferenceDoesNotWarn)
{
    // Ekim günde 5, Kasım günde 6: oran 1,2 < 1,25 -> uyarı yok.
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2026, 10, 1), kNov, 5);
    addDaily(attempts, kNov, kDec, 6);
    const AnnualVolume volume = estimateAnnualVolume(attempts, kNov, kDec);
    ASSERT_TRUE(volume.intensityRatio.has_value());
    EXPECT_NEAR(1.2, *volume.intensityRatio, 1e-9);
    EXPECT_FALSE(volume.seasonalityWarning);
}

TEST(AnnualVolumeTest, QuietPeriodAlsoWarns)
{
    // Ekim günde 4, Kasım günde 2: oran 0,5 < 0,75 -> uyarı (az yoğun ay da tipik değil).
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2026, 10, 1), kNov, 4);
    addDaily(attempts, kNov, kDec, 2);
    EXPECT_TRUE(estimateAnnualVolume(attempts, kNov, kDec).seasonalityWarning);
}

TEST(AnnualVolumeTest, FullYearOfHistoryCountsTheLastYear)
{
    // 1 Aralık 2025'ten beri: Kasım 2026 günde 2, diğer günler 1. Son 365 gün = 335 + 60 = 395.
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2025, 11, 1), kNov, 1);   // 2025 Kasım'ı 365 günün dışında kalır
    addDaily(attempts, kNov, kDec, 2);
    const AnnualVolume volume = estimateAnnualVolume(attempts, kNov, kDec);

    EXPECT_EQ(VolumeSource::FullYearHistory, volume.source);
    EXPECT_DOUBLE_EQ(395.0, volume.annualAttempts);
    EXPECT_NEAR(395.0 / 60.0, volume.factor(), 1e-9);
    EXPECT_FALSE(volume.seasonalityWarning);   // tam yıl: mevsimler zaten içinde
}

TEST(AnnualVolumeTest, ManualVolumeWinsOverHistory)
{
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2026, 10, 1), kNov, 1);
    addDaily(attempts, kNov, kDec, 2);
    const AnnualVolume volume = estimateAnnualVolume(attempts, kNov, kDec, {4'000.0, std::nullopt});
    EXPECT_EQ(VolumeSource::Manual, volume.source);
    EXPECT_NEAR(4'000.0 / 60.0, volume.factor(), 1e-9);
    EXPECT_FALSE(volume.seasonalityWarning);

    // 0 ya da negatif "girilmemiş" sayılır.
    EXPECT_EQ(VolumeSource::PartialHistory,
              estimateAnnualVolume(attempts, kNov, kDec, {0.0, std::nullopt}).source);
}

TEST(AnnualVolumeTest, DataStartingMidPeriodStillCountsTheWholePeriod)
{
    // Veri 21 Kasım'da başlıyor: Dönemin ilk 20 günü işsiz geçmiş sayılır (13 güne kıyaslanmaz).
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2026, 11, 21), kDec, 3);
    const AnnualVolume volume = estimateAnnualVolume(attempts, kNov, kDec);
    EXPECT_NEAR(30.0, volume.historyDays, 1e-9);
    EXPECT_NEAR(365.0 / 30.0, volume.factor(), 1e-9);
}

TEST(AnnualVolumeTest, HistoryEndCanBeSetFromOutside)
{
    // Önce/sonra: "önce" penceresi (Ekim) geçmişi Aralık'a kadar sayar -> iki pencere aynı hacim.
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2026, 10, 1), kNov, 1);
    addDaily(attempts, kNov, kDec, 2);
    const AnnualVolume october =
        estimateAnnualVolume(attempts, DateTime(2026, 10, 1), kNov, {std::nullopt, kDec});
    const AnnualVolume november = estimateAnnualVolume(attempts, kNov, kDec);
    EXPECT_DOUBLE_EQ(november.annualAttempts, october.annualAttempts);
}

TEST(AnnualVolumeTest, EmptyPeriodFallsBackToDays)
{
    std::vector<TaskAttempt> attempts;
    addDaily(attempts, DateTime(2026, 10, 1), kNov, 1);
    const AnnualVolume volume = estimateAnnualVolume(attempts, kNov, kDec);
    EXPECT_EQ(VolumeSource::PeriodOnly, volume.source);
    EXPECT_NEAR(365.0 / 30.0, volume.factor(), 1e-9);
}

TEST(AnnualVolumeTest, SourceTextTellsWhereTheVolumeCameFrom)
{
    AnnualVolume volume;
    volume.source = VolumeSource::PartialHistory;
    volume.historyDays = 61.0;
    EXPECT_EQ("61 günlük geçmişin ortalaması × 365", volumeSourceText(volume));
    volume.source = VolumeSource::Manual;
    EXPECT_EQ("elle girilen yıllık iş sayısı", volumeSourceText(volume));
}

// --- Tampon 14b: elle girilen yıllık işlem sayısı ------------------------------------------

namespace {

Module stockModule(std::optional<double> volume)
{
    Module module(1, "Stok");
    module.setId(5);
    module.setAnnualAttemptVolume(volume);
    return module;
}

} // namespace

TEST(AnnualVolumeTest, ModuleVolumeCanBeSetAndCleared)
{
    apppulse::testing::FakeStructureRepository structure({stockModule(std::nullopt)});
    updateModuleAnnualVolume(structure, 5, 2'730.0);
    EXPECT_EQ(2'730.0, structure.findModule(5)->annualAttemptVolume());
    updateModuleAnnualVolume(structure, 5, std::nullopt);
    EXPECT_FALSE(structure.findModule(5)->annualAttemptVolume().has_value());
}

TEST(AnnualVolumeTest, InvalidModuleVolumeUpdatesAreRejected)
{
    apppulse::testing::FakeStructureRepository structure({stockModule(100.0)});
    EXPECT_THROW(updateModuleAnnualVolume(structure, 99, 1'000.0), DomainError);   // modül yok
    EXPECT_THROW(updateModuleAnnualVolume(structure, 5, 0.0), DomainError);        // domain kuralı
    EXPECT_EQ(100.0, structure.findModule(5)->annualAttemptVolume());             // eski değer korunur
}

TEST(AnnualVolumeTest, VolumeChangeIsDescribed)
{
    EXPECT_EQ("yıllık işlem sayısı (Stok) bilinmiyor → 2.730",
              describeAnnualVolumeChange("Stok", std::nullopt, 2'730.0));
    EXPECT_EQ("yıllık işlem sayısı (Stok) 2.730 → bilinmiyor",
              describeAnnualVolumeChange("Stok", 2'730.0, std::nullopt));
    EXPECT_FALSE(describeAnnualVolumeChange("Stok", 2'730.0, 2'730.0).has_value());
    EXPECT_FALSE(describeAnnualVolumeChange("Stok", std::nullopt, std::nullopt).has_value());
}

TEST(AnnualVolumeTest, CardNoteForOneModuleShowsSourceAndWarning)
{
    ModuleVolume stock{5, "Stok", {}};
    stock.volume.source = VolumeSource::PartialHistory;
    stock.volume.annualAttempts = 3'830.0;
    stock.volume.historyDays = 61.0;
    EXPECT_EQ("Yıllık hacim: 3.830 iş (61 günlük geçmişin ortalaması × 365)", annualVolumeNote({stock}));

    stock.volume.intensityRatio = 1.97;
    stock.volume.seasonalityWarning = true;
    EXPECT_EQ("⚠ Dönem tipik olmayabilir: günlük iş hacmi geçmişin 1,97 katı. "
              "Yıllık hacim: 3.830 iş (61 günlük geçmişin ortalaması × 365)",
              annualVolumeNote({stock}));
}

TEST(AnnualVolumeTest, CardNoteForManyModulesCountsWarningsAndManualEntries)
{
    ModuleVolume a{1, "Stok", {}};
    ModuleVolume b{2, "Fatura", {}};
    ModuleVolume c{3, "Sevkiyat", {}};
    a.volume.seasonalityWarning = true;
    b.volume.source = VolumeSource::Manual;
    EXPECT_EQ("⚠ 1 modülde dönem tipik olmayabilir. Yıllık hacim modül başına (1 modülde elle girilen)",
              annualVolumeNote({a, b, c}));
    EXPECT_EQ("", annualVolumeNote({}));
}
