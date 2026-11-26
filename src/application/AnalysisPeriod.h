#pragma once
// -----------------------------------------------------------------------------
// AnalysisPeriod - içe aktarılan veri için analiz dönemini seçme (Tampon 17b, karar 4)
// -----------------------------------------------------------------------------
// Kural: Verideki SON TAM TAKVİM AYI. Örn. veri 15 Eylül – 20 Kasım ise dönem Ekim'dir
// (Kasım'ın 20 günü ve Eylül'ün yarısı yıllık hacim için geçmiş sayılır, Tampon 14).
// Veride tam bir ay yoksa verinin tamamı dönem olur ve fullMonth = false (panel uyarır).
//
// Neden bir hoşgörü payı (kMonthEdgeToleranceDays)? İş verisi çoğu zaman hafta içidir:
// Kasım 2026'nın son iş günü 27'si (Cuma), ilk iş günü 2'si (Pazartesi). Ay "veri ayın ilk
// gününde başlayıp son gününde bitmeli" diye tanımlansaydı hafta sonuna denk gelen hiçbir ay
// tam sayılmazdı. Bu yüzden ayın başında ya da sonunda en çok 3 günlük boşluk kabul edilir.
// Alternatif: Dönemi kullanıcıya seçtirmek (onaylı karar: otomatik; dönem başlık şeridinde yazar).

#include "domain/DateTime.h"

#include <vector>

namespace apppulse::application {

inline constexpr int kMonthEdgeToleranceDays = 3;

struct AnalysisPeriod {
    domain::DateTime start = domain::DateTime(2000, 1, 1);   // dahil (gün başı 00:00)
    domain::DateTime end = domain::DateTime(2000, 1, 1);     // hariç (gün başı 00:00)
    bool fullMonth = true;    // false: veride tam ay yok, verinin tamamı kullanıldı
};

// firstStart / lastStart: verideki en erken ve en geç deneme başlangıcı (firstStart <= lastStart).
AnalysisPeriod chooseAnalysisPeriod(const domain::DateTime& firstStart, const domain::DateTime& lastStart);

// Tampon 21c: Panelde dönem seçimi. Verinin değdiği her takvim ayı (eskiden yeniye). fullMonth: ay, kenarlarda
// kMonthEdgeToleranceDays hoşgörüyle verinin içinde mi (değilse panel "kısmi ay" der; seçilebilir).
std::vector<AnalysisPeriod> monthsInData(const domain::DateTime& firstStart, const domain::DateTime& lastStart);

} // namespace apppulse::application
