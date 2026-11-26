#pragma once
// -----------------------------------------------------------------------------
// IssueClassification - bir sorunun kök nedenini değiştirme (iş işlemi)
// -----------------------------------------------------------------------------
// Senaryo: "Teknik hata sanılıyordu; inceleme sonucu eğitim eksiği çıktı."
// Yönetici paneldeki kök nedeni değiştirir; önerilen aksiyon ve kök neden
// dağılımı bir sonraki hesapta kendiliğinden güncellenir (rakamlar saklanmaz).
//
// Neden pencerenin (MainWindow) içinde değil? "Sorunu bul -> değiştir -> kaydet"
// bir iş işlemidir; UI'da olsaydı Qt olmadan test edilemezdi. Pencere yalnızca
// bu fonksiyonu çağırır.

#include "domain/Enums.h"
#include "domain/IIssueRepository.h"

#include <cstdint>
#include <optional>
#include <string>

namespace apppulse::application {

// Sorun bulunamazsa DomainError. Kök neden aynıysa da kaydeder (zararsız).
void reclassifyIssue(domain::IIssueRepository& issues, std::int64_t issueId, domain::RootCause newCause);

// Tampon 21a: Çözüm maliyeti ve giderilebilir oran panelden düzeltilebilir (önceden yalnızca sorunlar.csv).
// Rakamı bilen kişi (BT müdürü, yönetici) girer; net fayda, sağlamlık ve bütçe planı bunlara dayanır.
// Oran aralığı CSV içe aktarmadaki kuralla aynı: kötümser/iyimser = beklenen ∓ 0,2 (0–1'e sıkıştırılır).
// Boş bırakılan alan değişmez. Geçersiz değer (eksi maliyet, 0–1 dışı oran) DomainError: hiçbir şey kaydedilmez.
struct EconomicsChange {
    std::string title;
    double oldCost = 0.0;
    double newCost = 0.0;
    double oldRatio = 0.0;
    double newRatio = 0.0;
};
constexpr double kRemediableRatioSpread = 0.2;
EconomicsChange updateIssueEconomics(domain::IIssueRepository& issues, std::int64_t issueId,
                                     std::optional<double> solutionCost, std::optional<double> remediableRatio);

} // namespace apppulse::application
