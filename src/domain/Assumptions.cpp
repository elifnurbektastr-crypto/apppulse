#include "domain/Assumptions.h"

#include "domain/Validation.h"

#include <string>

namespace apppulse::domain {

// Doğrulama fonksiyonları (requireAtLeast vb.) domain/Validation.h içinde.
// Neden NaN/sonsuz ayrıca denetleniyor? Açıklaması orada: NaN ile her
// karşılaştırma false döner, "value < 0" kontrolü onu tek başına yakalayamaz.
using namespace validation;

Assumptions::Assumptions(double hourlyCost)
    // Başlatma listesi (": hourlyCost_(...)"): Alanları oluşturulurken başlatır.
    // hourlyCost_ önce 0 ile başlatılır, sonra gövdede doğrulayan setter ile
    // gerçek değer atanır; kural böylece tek yerde (setter'da) kalır.
    : hourlyCost_(0.0)
    , confidenceWeights_{
          {DataSource::Otomatik,         kDefaultWeightOtomatik},
          {DataSource::CalisanBildirimi, kDefaultWeightCalisanBildirimi},
          {DataSource::YoneticiTahmini,  kDefaultWeightYoneticiTahmini},
          {DataSource::Dogrulanmis,      kDefaultWeightDogrulanmis},
          {DataSource::SupheliKacis,     kDefaultWeightSupheliKacis},
      }
{
    setHourlyCost(hourlyCost);   // Kural tek yerde: setter. Kurucu da ondan geçer.
}

double Assumptions::confidenceWeight(DataSource source) const
{
    // .at(): Anahtar yoksa istisna fırlatır. [] operatörü ise const nesnede
    // kullanılamaz (eksik anahtarı ekleyerek haritayı değiştirirdi).
    // Kurucu beş kaynağın hepsini doldurduğu için normalde hep bulunur.
    return confidenceWeights_.at(source);
}

// Her setter aynı kalıbı izler: önce doğrula (hata varsa fırlat), sonra ata.
// Sıra önemli: Atamadan önce fırlattığımız için hata durumunda eski değer korunur.
// (C++'ta buna "güçlü istisna garantisi" denir: işlem ya tam olur ya hiç olmaz.)

void Assumptions::setHourlyCost(double value)
{
    requireAtLeast(value, 0.0, "Saatlik maliyet");
    hourlyCost_ = value;
}

void Assumptions::setMinutesPerRetry(double value)
{
    requireAtLeast(value, 0.0, "Tekrar başına dakika");
    minutesPerRetry_ = value;
}

void Assumptions::setSlownessThreshold(double value)
{
    requireAtLeast(value, 1.0, "Yavaşlık eşiği");
    slownessThreshold_ = value;
}

void Assumptions::setConfidenceDelta(double value)
{
    requireBetween(value, 0.0, 0.5, "Güven payı (delta)");
    confidenceDelta_ = value;
}

void Assumptions::setOutlierMaxMinutes(double value)
{
    // "> 0" kuralı: sıfır da geçersiz (her deneme aykırı sayılırdı).
    requireGreaterThan(value, 0.0, "Aykırı değer sınırı");
    outlierMaxMinutes_ = value;
}

void Assumptions::setConfidenceWeight(DataSource source, double weight)
{
    requireBetween(weight, 0.0, 1.0,
                   "Güven katsayısı (" + std::string(toString(source)) + ")");
    confidenceWeights_[source] = weight;
}

} // namespace apppulse::domain
