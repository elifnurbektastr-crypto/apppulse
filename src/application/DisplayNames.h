#pragma once
// -----------------------------------------------------------------------------
// DisplayNames - enum'ların kullanıcıya gösterilen Türkçe adları (UTF-8)
// -----------------------------------------------------------------------------
// Veritabanı kodu (TEKNIK_HATA) ile kullanıcıya gösterilen metin (Teknik hata)
// farklı şeylerdir. Bu adlar önceden yalnızca panelde (ui/UiText, Qt) vardı; CSV
// raporu (Tampon 7a) da aynı adlara ihtiyaç duyunca buraya, Qt'siz katmana taşındı.
// Panel artık bunları sarmalar: Aynı metin İKİ yerde yazılmaz, ekranla dosya tutarlı kalır.

#include "application/AnnualVolume.h"
#include "application/ComparativeCheck.h"
#include "application/Payback.h"
#include "domain/Enums.h"

#include <string>

namespace apppulse::application {

std::string rootCauseName(domain::RootCause cause);      // "Teknik hata"
std::string dataSourceName(domain::DataSource source);   // "Çalışan bildirimi"
std::string paybackKindName(PaybackKind kind);           // "ay", "hemen", "10 yıldan uzun", "geri ödenmez"
std::string consistencyName(Consistency consistency);    // "Tutarlı", "Atama yüksek olabilir", ...
// Tampon 14: "elle girilen yıllık iş sayısı", "son 365 gün", "61 günlük geçmişin ortalaması", ...
std::string volumeSourceText(const AnnualVolume& volume);

} // namespace apppulse::application
