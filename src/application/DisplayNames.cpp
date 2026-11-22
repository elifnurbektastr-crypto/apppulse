#include "application/DisplayNames.h"

#include <cmath>

namespace apppulse::application {

using namespace apppulse::domain;

std::string rootCauseName(RootCause cause)
{
    switch (cause) {
    case RootCause::TeknikHata:       return "Teknik hata";
    case RootCause::KullanimZorlugu:  return "Kullanım zorluğu";
    case RootCause::EgitimEksigi:     return "Eğitim eksiği";
    case RootCause::SurecUyumsuzlugu: return "Süreç uyumsuzluğu";
    }
    return "?";
}

std::string dataSourceName(DataSource source)
{
    switch (source) {
    case DataSource::Otomatik:         return "Otomatik ölçüm";
    case DataSource::CalisanBildirimi: return "Çalışan bildirimi";
    case DataSource::YoneticiTahmini:  return "Yönetici tahmini";
    case DataSource::Dogrulanmis:      return "Doğrulanmış";
    case DataSource::SupheliKacis:     return "Şüpheli kaçış (teyitsiz)";
    }
    return "?";
}

std::string paybackKindName(PaybackKind kind)
{
    switch (kind) {
    case PaybackKind::Immediate:          return "hemen";
    case PaybackKind::Months:             return "ay";
    case PaybackKind::LongerThanTenYears: return "10 yıldan uzun";
    case PaybackKind::Never:              return "geri ödenmez";
    }
    return "?";
}

std::string consistencyName(Consistency consistency)
{
    switch (consistency) {
    case Consistency::Consistent:       return "Tutarlı";
    case Consistency::AssignmentHigh:   return "Atama yüksek olabilir";
    case Consistency::AssignmentLow:    return "Atama düşük olabilir";
    case Consistency::InsufficientData: return "Yetersiz veri";
    case Consistency::Inseparable:      return "Belirsiz (birlikte görülüyor)";
    }
    return "?";
}

std::string volumeSourceText(const AnnualVolume& volume)
{
    switch (volume.source) {
    case VolumeSource::Manual:          return "elle girilen yıllık iş sayısı";
    case VolumeSource::FullYearHistory: return "son 365 günün iş sayısı";
    case VolumeSource::PartialHistory:
        return std::to_string(static_cast<long long>(std::lround(volume.historyDays)))
             + " günlük geçmişin ortalaması × 365";
    case VolumeSource::PeriodOnly:      return "dönem (× 365 / gün)";
    }
    return "?";
}

} // namespace apppulse::application
