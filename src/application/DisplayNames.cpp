#include "application/DisplayNames.h"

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

} // namespace apppulse::application
