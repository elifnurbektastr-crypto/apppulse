#include "domain/Assumptions.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

#include <limits>

using namespace apppulse::domain;

namespace {
// NaN: "tanımsız sayı". Sonsuz: 1.0/0.0 gibi. İkisi de reddedilmeli.
const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kInfinity = std::numeric_limits<double>::infinity();
} // namespace

// --- Varsayılanlar ---------------------------------------------------------------

TEST(AssumptionsTest, DefaultsMatchDatabaseSchema)
{
    // Rakamlar data/schema.sql içindeki DEFAULT değerlerinden kopyalandı.
    const Assumptions a(300.0);
    EXPECT_DOUBLE_EQ(300.0, a.hourlyCost());
    EXPECT_DOUBLE_EQ(5.0, a.minutesPerRetry());
    EXPECT_DOUBLE_EQ(1.33, a.slownessThreshold());
    EXPECT_DOUBLE_EQ(0.1, a.confidenceDelta());
    EXPECT_DOUBLE_EQ(480.0, a.outlierMaxMinutes());
}

TEST(AssumptionsTest, DefaultConfidenceWeights)
{
    const Assumptions a(300.0);
    EXPECT_DOUBLE_EQ(0.9, a.confidenceWeight(DataSource::Otomatik));
    EXPECT_DOUBLE_EQ(0.6, a.confidenceWeight(DataSource::CalisanBildirimi));
    EXPECT_DOUBLE_EQ(0.5, a.confidenceWeight(DataSource::YoneticiTahmini));
    EXPECT_DOUBLE_EQ(1.0, a.confidenceWeight(DataSource::Dogrulanmis));
    EXPECT_DOUBLE_EQ(0.3, a.confidenceWeight(DataSource::SupheliKacis));   // Tampon 8 (onaylı)
}

TEST(AssumptionsTest, MeasuredDataIsTrustedMoreThanReportedData)
{
    // Varsayılanların mantığı: ölçüm > çalışan bildirimi > yönetici tahmini.
    // Biri rakamları değiştirirken bu sırayı yanlışlıkla bozarsa test uyarır.
    const Assumptions a(300.0);
    EXPECT_GT(a.confidenceWeight(DataSource::Dogrulanmis), a.confidenceWeight(DataSource::Otomatik));
    EXPECT_GT(a.confidenceWeight(DataSource::Otomatik), a.confidenceWeight(DataSource::CalisanBildirimi));
    EXPECT_GT(a.confidenceWeight(DataSource::CalisanBildirimi), a.confidenceWeight(DataSource::YoneticiTahmini));
    // Teyitsiz şüphe hepsinden az güvenilir: sistem yalnızca işaretten çıkarım yaptı.
    EXPECT_GT(a.confidenceWeight(DataSource::YoneticiTahmini), a.confidenceWeight(DataSource::SupheliKacis));
}

// --- Geçerli değişiklikler -----------------------------------------------------

TEST(AssumptionsTest, SettersStoreValidValues)
{
    Assumptions a(300.0);
    a.setHourlyCost(450.0);
    a.setMinutesPerRetry(3.0);
    a.setSlownessThreshold(1.5);
    a.setConfidenceDelta(0.2);
    a.setOutlierMaxMinutes(240.0);

    EXPECT_DOUBLE_EQ(450.0, a.hourlyCost());
    EXPECT_DOUBLE_EQ(3.0, a.minutesPerRetry());
    EXPECT_DOUBLE_EQ(1.5, a.slownessThreshold());
    EXPECT_DOUBLE_EQ(0.2, a.confidenceDelta());
    EXPECT_DOUBLE_EQ(240.0, a.outlierMaxMinutes());
}

TEST(AssumptionsTest, BoundaryValuesAreAccepted)
{
    // Sınır değerleri: kural ">=" ise sınırın kendisi geçerlidir.
    Assumptions a(0.0);                  // saatlik maliyet >= 0
    EXPECT_NO_THROW(a.setMinutesPerRetry(0.0));
    EXPECT_NO_THROW(a.setSlownessThreshold(1.0));
    EXPECT_NO_THROW(a.setConfidenceDelta(0.0));
    EXPECT_NO_THROW(a.setConfidenceDelta(0.5));
    EXPECT_NO_THROW(a.setConfidenceWeight(DataSource::Otomatik, 0.0));
    EXPECT_NO_THROW(a.setConfidenceWeight(DataSource::Otomatik, 1.0));
}

TEST(AssumptionsTest, ChangingOneWeightLeavesOthersUntouched)
{
    Assumptions a(300.0);
    a.setConfidenceWeight(DataSource::CalisanBildirimi, 0.7);

    EXPECT_DOUBLE_EQ(0.7, a.confidenceWeight(DataSource::CalisanBildirimi));
    EXPECT_DOUBLE_EQ(0.9, a.confidenceWeight(DataSource::Otomatik));
    EXPECT_DOUBLE_EQ(0.5, a.confidenceWeight(DataSource::YoneticiTahmini));
}

// --- Geçersiz değerler -----------------------------------------------------------

TEST(AssumptionsTest, RejectsNegativeHourlyCost)
{
    EXPECT_THROW(Assumptions(-1.0), DomainError);
}

TEST(AssumptionsTest, RejectsInvalidValues)
{
    Assumptions a(300.0);
    EXPECT_THROW(a.setMinutesPerRetry(-0.5), DomainError);
    EXPECT_THROW(a.setSlownessThreshold(0.99), DomainError);   // beklenenden hızlı "yavaş" olamaz
    EXPECT_THROW(a.setConfidenceDelta(0.51), DomainError);
    EXPECT_THROW(a.setConfidenceDelta(-0.1), DomainError);
    EXPECT_THROW(a.setOutlierMaxMinutes(0.0), DomainError);    // > 0 kuralı: sıfır da yasak
    EXPECT_THROW(a.setConfidenceWeight(DataSource::Otomatik, 1.01), DomainError);
    EXPECT_THROW(a.setConfidenceWeight(DataSource::Otomatik, -0.01), DomainError);
}

TEST(AssumptionsTest, RejectsNaNAndInfinity)
{
    // NaN ile her karşılaştırma false döndüğü için "value < 0" denetimi tek
    // başına NaN'ı yakalayamazdı. Bu test, ayrıca isfinite denetimini doğrular.
    //
    // DİKKAT: Burada Assumptions(kNaN) değil Assumptions{kNaN} yazıyoruz.
    // Normal parantezle derleyici bu satırı "kNaN adında Assumptions tipinde
    // bir değişken tanımla" diye okur ("most vexing parse" tuzağı).
    // Süslü parantez ise yalnızca nesne oluşturma anlamına gelebilir.
    EXPECT_THROW(Assumptions{kNaN}, DomainError);
    EXPECT_THROW(Assumptions{kInfinity}, DomainError);

    Assumptions a(300.0);
    EXPECT_THROW(a.setSlownessThreshold(kNaN), DomainError);
    EXPECT_THROW(a.setOutlierMaxMinutes(kInfinity), DomainError);
    EXPECT_THROW(a.setConfidenceWeight(DataSource::Dogrulanmis, kNaN), DomainError);
}

TEST(AssumptionsTest, FailedSetterKeepsOldValue)
{
    // "Güçlü istisna garantisi": Hatalı değişiklik nesneyi yarım bırakmaz.
    Assumptions a(300.0);
    a.setSlownessThreshold(1.5);

    EXPECT_THROW(a.setSlownessThreshold(0.5), DomainError);
    EXPECT_DOUBLE_EQ(1.5, a.slownessThreshold());

    EXPECT_THROW(a.setConfidenceWeight(DataSource::Otomatik, 2.0), DomainError);
    EXPECT_DOUBLE_EQ(0.9, a.confidenceWeight(DataSource::Otomatik));
}

TEST(AssumptionsTest, ErrorMessageNamesTheField)
{
    Assumptions a(300.0);
    try {
        a.setConfidenceWeight(DataSource::CalisanBildirimi, 5.0);
        FAIL() << "DomainError bekleniyordu";
    } catch (const DomainError& e) {
        // Mesaj, hangi kaynağın katsayısının hatalı olduğunu söylemeli.
        EXPECT_NE(std::string(e.what()).find("CALISAN_BILDIRIMI"), std::string::npos);
    }
}
