#include "application/RootCauseAdvisor.h"

#include "domain/DomainError.h"

#include <algorithm>
#include <array>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

struct AdviceEntry {
    RootCause cause;
    ActionType type;
    const char* title;
    const char* owner;
    const char* description;
};

// Onaylanan öneri tablosu (İş birimi 2 planı).
constexpr std::array<AdviceEntry, 4> kAdvice{{
    {RootCause::TeknikHata, ActionType::FixDefect, "Hatayı düzelt", "Yazılım / BT ekibi",
     "Hatanın teknik nedenini bulup düzeltin; düzeltmeden sonra aynı iş türünün süresini izleyin."},
    {RootCause::KullanimZorlugu, ActionType::ImproveInterface, "Arayüzü iyileştir", "Ürün / UX ekibi",
     "Ekranı ve iş akışını sadeleştirin; kullanıcıların takıldığı adımları gözlemleyin."},
    {RootCause::EgitimEksigi, ActionType::ProvideTraining, "Eğitim ver",
     "İK / eğitim birimi ve ekip yöneticisi",
     "Hedefli kısa bir eğitim ve yardım dokümanı hazırlayın; kodu değiştirmek gerekmeyebilir."},
    {RootCause::SurecUyumsuzlugu, ActionType::ReviewProcess, "Süreci gözden geçir",
     "Süreç sahibi (iş birimi)",
     "Yazılımın varsaydığı akış ile gerçek süreç uyuşmuyor. Önce süreci netleştirin, sonra "
     "yazılımın mı yoksa sürecin mi değişeceğine karar verin."},
}};

} // namespace (anonim)

RecommendedAction recommendActionFor(RootCause cause)
{
    const auto it = std::find_if(kAdvice.begin(), kAdvice.end(),
                                 [cause](const AdviceEntry& entry) { return entry.cause == cause; });
    if (it == kAdvice.end()) {
        throw DomainError("Bu kök neden için öneri tanımlı değil: "
                          + std::to_string(static_cast<int>(cause)));
    }
    return {it->type, it->title, it->owner, it->description};
}

bool isTechnical(RootCause cause)
{
    return cause == RootCause::TeknikHata;
}

} // namespace apppulse::application
