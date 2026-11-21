#pragma once
// -----------------------------------------------------------------------------
// InvestmentLeakage - yatırım sızıntısı (İş birimi 5, Bölüm 7.6)
// -----------------------------------------------------------------------------
// Yöneticinin sorusu: "Yazılıma yaptığımız yatırımın yılda yüzde kaçı boşa gidiyor?"
//
//   sızıntı oranı = yıllık güven ağırlıklı TOPLAM kayıp / yatırım tutarı
//
// Örnek (demo): 273.932 TL / 2.500.000 TL ≈ %11,0 / yıl
//
// Onaylanan kurallar (docs/VARSAYIMLAR.md, Bölüm 10):
//   - Paya sınıflandırılmamış kayıp DAHİLDİR: Sızıntı, sorunu belli olsun olmasın
//     yazılımın kaybettirdiği her şeyi ölçer (önceliklendirmeden farklı).
//   - Yatırım tutarı girilmemişse (ya da 0 ise) oran YOKTUR; uydurulmaz, gösterge gizlenir.
//   - Oran %100'ü geçebilir (yıllık kayıp yatırımdan büyük).
//   - Yorum sınırı: Yatırım TEK SEFERLİK, kayıp YILLIK. Oran amortismanı hesaba katmaz.

#include "domain/IStructureRepository.h"

#include <cstdint>
#include <optional>

namespace apppulse::application {

// Yatırım bilinmiyor ya da 0 ise boş. annualLossTl >= 0 olmalı (değilse DomainError).
std::optional<double> leakageRatio(double annualLossTl, std::optional<double> investmentTl);

// Panelden yatırım tutarını girme/silme (iş işlemi; reclassifyIssue ile aynı gerekçe:
// UI'da olsaydı Qt olmadan test edilemezdi). Boş optional = "bilinmiyor".
// Uygulama bulunamazsa ya da tutar negatifse DomainError.
void updateInvestmentCost(domain::IStructureRepository& structure, std::int64_t applicationId,
                          std::optional<double> investmentTl);

} // namespace apppulse::application
