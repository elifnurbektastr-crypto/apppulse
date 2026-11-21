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

namespace apppulse::application {

// Sorun bulunamazsa DomainError. Kök neden aynıysa da kaydeder (zararsız).
void reclassifyIssue(domain::IIssueRepository& issues, std::int64_t issueId, domain::RootCause newCause);

} // namespace apppulse::application
