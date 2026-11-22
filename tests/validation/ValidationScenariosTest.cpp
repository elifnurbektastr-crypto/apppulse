// Tampon 11b: Doğrulama deneyinin BULGULARINI sabitler (docs/DOGRULAMA.md).
// Test grubu "MethodValidationTest": domain'deki girdi doğrulama testleri ("ValidationTest")
// ile karışmasın; bu testler YÖNTEMİN doğruluğunu sınar.
//
// Bu testler sistemin hem güçlü hem ZAYIF yanlarını belgeler. Örneğin S1 testi "kontrol
// yanlılığı yakalayamıyor" der: Bu bir hata değil, bilinen bir sınırdır. Bir gün yöntem
// iyileşip sınır kalkarsa ilgili test kırılır ve belgenin güncellenmesi gerektiğini söyler.
// Sınırlar tam rakama değil bulgunun özüne (yön ve büyüklük) göre konmuştur.

#include "validation/ValidationScenarios.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace apppulse::application;
using namespace apppulse::validation;

namespace {

// Deney bir kez çalıştırılır (beş senaryo, birkaç bin deneme); tüm testler aynı sonucu kullanır.
const std::vector<ScenarioResult>& results()
{
    static const std::vector<ScenarioResult> cached = runValidation(APPPULSE_SCHEMA_PATH);
    return cached;
}

const ScenarioResult& scenario(const std::string& code)
{
    const auto& all = results();
    const auto found = std::find_if(all.begin(), all.end(), [&](const ScenarioResult& s) { return s.code == code; });
    if (found == all.end()) {
        throw std::runtime_error("senaryo yok: " + code);
    }
    return *found;
}

} // namespace

TEST(MethodValidationTest, S0BaselineMechanismIsRecoveredWithinFivePercent)
{
    // Kod doğru mu? Veri kuralın varsaydığı mekanizmayla üretilince gerçek bulunmalı.
    const ScenarioResult& s = scenario("S0");
    ASSERT_EQ(2u, s.issues.size());
    for (const IssueComparison& c : s.issues) {
        EXPECT_LT(std::abs(c.relativeError), 0.05) << c.issueTitle;
        EXPECT_EQ(Consistency::Consistent, c.consistency) << c.issueTitle;
    }
    EXPECT_TRUE(s.rankingPreserved);
}

TEST(MethodValidationTest, S1HardTaskBiasInflatesLossAndTheCheckDoesNotNotice)
{
    // BİLİNEN SINIR: Gizli zorluk hatayla birlikte görülünce kayıp neredeyse 2 kat çıkar.
    // Karşılaştırmalı kontrol aynı "hatalı ↔ hatasız" mantığına dayandığı için "tutarlı" der.
    const IssueComparison& c = scenario("S1").issues.at(0);
    EXPECT_GT(c.relativeError, 0.5);
    EXPECT_EQ(Consistency::Consistent, c.consistency);
}

TEST(MethodValidationTest, S1bCollectingWorkUnitsShrinksTheBiasButDoesNotRemoveIt)
{
    // Tampon 12 (S1 düzeltmesi): İş büyüklüğü toplanınca beklenen süre büyüklüğe göre
    // gruplanır; şişme +%98'den yaklaşık +%35'e iner. Sıfırlanmaz: Büyüklük zorluğun yalnızca
    // kusurlu bir göstergesi (kolay 1–6, zor 5–12 kalem; örtüşme var).
    const IssueComparison& before = scenario("S1").issues.at(0);
    const IssueComparison& after = scenario("S1b").issues.at(0);
    EXPECT_LT(after.relativeError, before.relativeError / 2.0);   // en az yarıya iner
    EXPECT_GT(after.relativeError, 0.1);                          // ama kalır (dürüst sınır)
    EXPECT_LT(after.relativeError, 0.5);
}

TEST(MethodValidationTest, S2SoloEffectsSeparateCoOccurringIssues)
{
    // DÜZELTİLDİ (Tampon 13): Eskiden kayıp olaylara eşit bölünüyordu; etkisiz B yılda ~20.500 TL
    // alıyor, A %39 eksik kalıyordu. Artık kayıp sorunların TEK BAŞINA etkisine göre
    // paylaştırılır: B tek başına görüldüğü denemelerde yavaşlatmadığı için pay almaz.
    // Bu, S2 verisinde A ve B'nin bazen AYRI görülmesi sayesinde mümkün; hep birlikte
    // görülselerdi ayrılamazlardı (bkz. ElleTestDataTest, B bölümü).
    const ScenarioResult& s = scenario("S2");
    ASSERT_EQ(2u, s.issues.size());
    const IssueComparison& a = s.issues[0];
    const IssueComparison& b = s.issues[1];
    EXPECT_LT(std::abs(a.relativeError), 0.05);
    EXPECT_DOUBLE_EQ(0.0, b.trueMinutes);
    EXPECT_LT(b.measuredMinutes, 1.0);
    EXPECT_EQ(Consistency::Consistent, a.consistency);
    EXPECT_TRUE(s.rankingPreserved);
}

TEST(MethodValidationTest, S3MildSlowdownIsRecoveredFromTheComparativeCheck)
{
    // DÜZELTİLDİ (Tampon 15): Hata işi yalnızca %20 uzatır; çoğu hatalı deneme yavaşlık eşiğinin
    // altında kalır, ölçülen kayıp gerçeğin ~%20'si. Kontrol bunu yakalar ("atama düşük", oran
    // ~0,21) ve fark (karşılaştırmalı − atanan) TAHMİN olarak eklenir: −%80 → ~−%4.
    // Kontrolün etiketi ve oranı düzeltme ÖNCESİ hâliyle kalır (neden düzeltildiği görünsün).
    const IssueComparison& c = scenario("S3").issues.at(0);
    EXPECT_LT(std::abs(c.relativeError), 0.1);
    EXPECT_EQ(Consistency::AssignmentLow, c.consistency);
    ASSERT_TRUE(c.comparativeRatio.has_value());
    EXPECT_LT(*c.comparativeRatio, 0.5);
}

TEST(MethodValidationTest, S4ShortHistoryHalvesTheInflationAndWarns)
{
    // Tampon 14: Yıllıklandırma artık iş hacmine göre. Yalnızca iki aylık veri (Ekim + yoğun
    // Kasım) varken hacim iki ayın ortalamasından tahmin edilir: şişme %87'den ~%40'a iner ama
    // kalkmaz (veri hangi ayın tipik olduğunu söyleyemez). Bunun yerine uyarı verilir.
    const ScenarioResult& s = scenario("S4");
    const IssueComparison& c = s.issues.at(0);
    EXPECT_GT(c.relativeError, 0.2);
    EXPECT_LT(c.relativeError, 0.6);
    EXPECT_EQ(Consistency::Consistent, c.consistency);   // atama hatası değil
    EXPECT_EQ(VolumeSource::PartialHistory, s.volume.source);
    EXPECT_TRUE(s.volume.seasonalityWarning);
    ASSERT_TRUE(s.volume.intensityRatio.has_value());
    EXPECT_NEAR(2.0, *s.volume.intensityRatio, 0.15);     // Kasım, Ekim'in 2 katı
}

TEST(MethodValidationTest, S4bFullYearOfHistoryFindsTheTruth)
{
    // Bir yıllık geçmiş: son 365 günün iş sayısı mevsimleri kendiliğinden içerir. Kalan küçük
    // fark senaryonun "gerçek" çarpanının (6,5) yaklaşık olmasından (aylar farklı iş günü sayısında).
    const ScenarioResult& s = scenario("S4b");
    EXPECT_LT(std::abs(s.issues.at(0).relativeError), 0.06);
    EXPECT_EQ(VolumeSource::FullYearHistory, s.volume.source);
    EXPECT_FALSE(s.volume.seasonalityWarning);
}

TEST(MethodValidationTest, S4cManualAnnualVolumeFindsTheTruth)
{
    // İki aylık veri ama şirket yıllık iş sayısını biliyor: gerçek bulunur.
    const ScenarioResult& s = scenario("S4c");
    EXPECT_LT(std::abs(s.issues.at(0).relativeError), 0.02);
    EXPECT_EQ(VolumeSource::Manual, s.volume.source);
}

TEST(MethodValidationTest, ExperimentIsReproducible)
{
    // Sabit tohum: Aynı tohumla ikinci çalıştırma birebir aynı sonucu verir.
    const std::vector<ScenarioResult> again = runValidation(APPPULSE_SCHEMA_PATH);
    ASSERT_EQ(results().size(), again.size());
    for (std::size_t i = 0; i < again.size(); ++i) {
        ASSERT_EQ(results()[i].issues.size(), again[i].issues.size());
        for (std::size_t j = 0; j < again[i].issues.size(); ++j) {
            EXPECT_DOUBLE_EQ(results()[i].issues[j].trueMinutes, again[i].issues[j].trueMinutes);
            EXPECT_DOUBLE_EQ(results()[i].issues[j].measuredMinutes, again[i].issues[j].measuredMinutes);
        }
    }
}
