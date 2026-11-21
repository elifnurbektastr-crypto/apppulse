#include "domain/Assumptions.h"

#include "domain/DomainError.h"

#include <cmath>
#include <string>

namespace apppulse::domain {

namespace {

// Neden ayrıca "sonlu sayı mı" denetimi?
//   double'ın özel değerleri var: NaN (tanımsız, örn. 0.0/0.0) ve sonsuz.
//   NaN ile yapılan HER karşılaştırma false döner; yani "if (value < 0) hata"
//   denetimi NaN'ı yakalayamaz ve NaN sessizce içeri girer. Sonra her TL
//   hesabı NaN çıkar. Bu yüzden önce std::isfinite ile eleriz.
void requireFinite(double value, const char* name)
{
    if (!std::isfinite(value)) {
        throw DomainError(std::string(name) + " geçerli bir sayı olmalı");
    }
}

void requireAtLeast(double value, double min, const char* name)
{
    requireFinite(value, name);
    if (value < min) {
        throw DomainError(std::string(name) + " en az " + std::to_string(min)
                          + " olmalı, verilen: " + std::to_string(value));
    }
}

void requireBetween(double value, double min, double max, const char* name)
{
    requireFinite(value, name);
    if (value < min || value > max) {
        throw DomainError(std::string(name) + " " + std::to_string(min) + " ile "
                          + std::to_string(max) + " arasında olmalı, verilen: "
                          + std::to_string(value));
    }
}

} // namespace (anonim)

Assumptions::Assumptions(double hourlyCost)
    // Başlatma listesi (": hourlyCost_(...)"): Alanı oluşturulurken doğrudan
    // değerle başlatır. Gövdede atama yapmaktan daha doğru bir C++ alışkanlığı.
    // Ama burada önce doğrulamamız gerekiyor; bu yüzden setter'ı çağırıyoruz.
    : hourlyCost_(0.0)
    , confidenceWeights_{
          {DataSource::Otomatik,         kDefaultWeightOtomatik},
          {DataSource::CalisanBildirimi, kDefaultWeightCalisanBildirimi},
          {DataSource::YoneticiTahmini,  kDefaultWeightYoneticiTahmini},
          {DataSource::Dogrulanmis,      kDefaultWeightDogrulanmis},
      }
{
    setHourlyCost(hourlyCost);   // Kural tek yerde: setter. Kurucu da ondan geçer.
}

double Assumptions::confidenceWeight(DataSource source) const
{
    // .at(): Anahtar yoksa istisna fırlatır. [] operatörü ise const nesnede
    // kullanılamaz (eksik anahtarı ekleyerek haritayı değiştirirdi).
    // Kurucu dört kaynağın hepsini doldurduğu için normalde hep bulunur.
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
    requireFinite(value, "Aykırı değer sınırı");
    if (value <= 0.0) {   // "> 0" kuralı: sıfır da geçersiz (her deneme aykırı olurdu)
        throw DomainError("Aykırı değer sınırı sıfırdan büyük olmalı, verilen: "
                          + std::to_string(value));
    }
    outlierMaxMinutes_ = value;
}

void Assumptions::setConfidenceWeight(DataSource source, double weight)
{
    requireBetween(weight, 0.0, 1.0,
                   ("Güven katsayısı (" + std::string(toString(source)) + ")").c_str());
    confidenceWeights_[source] = weight;
}

} // namespace apppulse::domain
