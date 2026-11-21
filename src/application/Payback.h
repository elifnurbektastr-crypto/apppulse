#pragma once
// -----------------------------------------------------------------------------
// Payback - geri ödeme süresi (İş birimi 4, Bölüm 7.5)
// -----------------------------------------------------------------------------
//   aylık tasarruf  = yıllık ağırlıklı kayıp × giderilebilir oran / 12
//   geri ödeme (ay) = çözüm maliyeti / aylık tasarruf
//
// Örnek: maliyet 40.000 TL, yıllık tasarruf 52.666 TL
//   aylık 4.388,9 TL -> 40.000 / 4.388,9 = 9,1 ay
//
// Onaylanan kurallar (docs/VARSAYIMLAR.md, Bölüm 9):
//   - "Fayda ≤ 0 ise geri ödenmez": fayda = aylık TASARRUF (net fayda değil).
//     İlk yıl net faydası negatif bir sorun "geri ödenmez" değil, 12 aydan uzun
//     sürede geri öder (örn. 34 ay). İkisi tutarlıdır.
//   - Tasarruf ≤ 0         -> Never        ("geri ödenmez"; maliyet 0 olsa bile: fayda yok)
//   - Maliyet 0, tasarruf>0 -> Immediate    ("hemen")
//   - 120 aydan uzun       -> LongerThanTenYears ("10 yıldan uzun"; ay değeri yine saklanır)
//
// YAKLAŞIK bir değerdir: Paranın zaman değeri (iskonto, NBD) hesaba katılmaz;
// tasarrufun çözüm anında başladığı ve her ay sabit olduğu varsayılır.
//
// Neden sadece double değil de küçük bir yapı? "Geri ödenmez" ile "0 ay" ve
// "çok uzun" farklı anlamlar; tek bir sayı (örn. sonsuz, -1) bu farkı gizlerdi.
// Metne çevirme UI/konsolun işi (sayı biçimi orada).

namespace apppulse::application {

constexpr double kLongPaybackMonths = 120.0;   // 10 yıl

enum class PaybackKind {
    Immediate,            // maliyet 0, tasarruf var
    Months,               // normal: 'months' kadar
    LongerThanTenYears,   // > 120 ay
    Never                 // tasarruf yok
};

struct Payback {
    PaybackKind kind = PaybackKind::Never;
    double months = 0.0;   // Never için anlamsız (0)

    // Sıralama anahtarı: kısa önce; hiç geri ödenmeyen en sonda.
    double sortKey() const;
};

// solutionCostTl >= 0 olmalı (değilse DomainError).
Payback calculatePayback(double solutionCostTl, double annualSavingsTl);

} // namespace apppulse::application
