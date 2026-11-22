#include "domain/Enums.h"

#include "domain/DomainError.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

// Uygulama fikri: Her enum için tek bir "eşleme tablosu" (enum değeri <-> metin)
// tutarız; iki yönlü çeviri de aynı tablodan yapılır.
//
// Neden switch yerine tablo?
//   switch ile her enum için iki ayrı fonksiyon (toString + parse) yazmamız
//   gerekirdi ve yeni bir değer eklendiğinde birini güncellemeyi unutabilirdik.
//   Tabloda değer bir kez yazılır, iki yön de otomatik doğru olur.

namespace apppulse::domain {

// Anonim namespace: İçindeki her şey yalnızca bu .cpp dosyasında görünür.
// Yardımcı fonksiyonlar dışarıya sızmaz (başka dosyadaki aynı isimle çakışmaz).
namespace {

// Tablodaki bir satır: (enum değeri, veritabanı metni)
template <typename E>
using NameEntry = std::pair<E, std::string_view>;

// Enum -> metin. STL algoritması std::find_if ile tabloda arar.
// Neden şablon (template)? Aynı arama mantığı altı farklı enum tipi için geçerli;
// kodu bir kez yazıp derleyicinin her tip için kopyasını üretmesini sağlarız.
template <typename E, std::size_t N>
std::string_view nameOf(const std::array<NameEntry<E>, N>& table, E value,
                        std::string_view typeName)
{
    const auto it = std::find_if(table.begin(), table.end(),
        [value](const NameEntry<E>& entry) { return entry.first == value; });

    // Normal kullanımda buraya düşülmez; ancak biri geçersiz bir sayıyı enum'a
    // zorla dönüştürürse (static_cast<TaskOutcome>(99)) sessiz kalmayalım.
    if (it == table.end()) {
        throw DomainError("Bilinmeyen " + std::string(typeName) + " değeri: "
                          + std::to_string(static_cast<int>(value)));
    }
    return it->second;
}

// Metin -> enum.
template <typename E, std::size_t N>
E valueOf(const std::array<NameEntry<E>, N>& table, std::string_view text,
          std::string_view typeName)
{
    const auto it = std::find_if(table.begin(), table.end(),
        [text](const NameEntry<E>& entry) { return entry.second == text; });

    if (it == table.end()) {
        throw DomainError("Geçersiz " + std::string(typeName) + " metni: '"
                          + std::string(text) + "'");
    }
    return it->first;
}

// --- Eşleme tabloları (metinler data/schema.sql ile birebir aynı olmalı) ------
// constexpr: Tablo derleme zamanında oluşturulur; çalışma zamanında maliyeti yok.

constexpr std::array<NameEntry<TaskOutcome>, 3> kTaskOutcomeNames{{
    {TaskOutcome::SistemdeTamamlandi,   "SISTEMDE_TAMAMLANDI"},
    {TaskOutcome::BaskaYoldaTamamlandi, "BASKA_YOLDA_TAMAMLANDI"},
    {TaskOutcome::Terk,                 "TERK"},
}};

constexpr std::array<NameEntry<DataSource>, 5> kDataSourceNames{{
    {DataSource::Otomatik,         "OTOMATIK"},
    {DataSource::CalisanBildirimi, "CALISAN_BILDIRIMI"},
    {DataSource::YoneticiTahmini,  "YONETICI_TAHMINI"},
    {DataSource::Dogrulanmis,      "DOGRULANMIS"},
    {DataSource::SupheliKacis,     "SUPHELI_KACIS"},
}};

constexpr std::array<NameEntry<EventType>, 2> kEventTypeNames{{
    {EventType::Friction,   "FRICTION"},
    {EventType::Workaround, "WORKAROUND"},
}};

constexpr std::array<NameEntry<FrictionKind>, 4> kFrictionKindNames{{
    {FrictionKind::Hata,     "HATA"},
    {FrictionKind::Yavaslik, "YAVASLIK"},
    {FrictionKind::Tekrar,   "TEKRAR"},
    {FrictionKind::Terk,     "TERK"},
}};

constexpr std::array<NameEntry<BaselineMethod>, 2> kBaselineMethodNames{{
    {BaselineMethod::Manuel, "MANUEL"},
    {BaselineMethod::Medyan, "MEDYAN"},
}};

constexpr std::array<NameEntry<RootCause>, 4> kRootCauseNames{{
    {RootCause::TeknikHata,       "TEKNIK_HATA"},
    {RootCause::KullanimZorlugu,  "KULLANIM_ZORLUGU"},
    {RootCause::EgitimEksigi,     "EGITIM_EKSIGI"},
    {RootCause::SurecUyumsuzlugu, "SUREC_UYUMSUZLUGU"},
}};

constexpr std::array<NameEntry<IssueStatus>, 3> kIssueStatusNames{{
    {IssueStatus::Acik,        "ACIK"},
    {IssueStatus::Inceleniyor, "INCELENIYOR"},
    {IssueStatus::Cozuldu,     "COZULDU"},
}};

constexpr std::array<NameEntry<EscapeAnswer>, 2> kEscapeAnswerNames{{
    {EscapeAnswer::Evet,  "EVET"},
    {EscapeAnswer::Hayir, "HAYIR"},
}};

} // namespace (anonim)

// --- Dışa açık fonksiyonlar: her biri tek satır, işi tablo + şablon yapar ----

std::string_view toString(TaskOutcome v)    { return nameOf(kTaskOutcomeNames, v, "TaskOutcome"); }
std::string_view toString(DataSource v)     { return nameOf(kDataSourceNames, v, "DataSource"); }
std::string_view toString(EventType v)      { return nameOf(kEventTypeNames, v, "EventType"); }
std::string_view toString(FrictionKind v)   { return nameOf(kFrictionKindNames, v, "FrictionKind"); }
std::string_view toString(BaselineMethod v) { return nameOf(kBaselineMethodNames, v, "BaselineMethod"); }
std::string_view toString(RootCause v)      { return nameOf(kRootCauseNames, v, "RootCause"); }
std::string_view toString(IssueStatus v)    { return nameOf(kIssueStatusNames, v, "IssueStatus"); }
std::string_view toString(EscapeAnswer v)   { return nameOf(kEscapeAnswerNames, v, "EscapeAnswer"); }

TaskOutcome    parseTaskOutcome(std::string_view t)    { return valueOf(kTaskOutcomeNames, t, "TaskOutcome"); }
DataSource     parseDataSource(std::string_view t)     { return valueOf(kDataSourceNames, t, "DataSource"); }
EventType      parseEventType(std::string_view t)      { return valueOf(kEventTypeNames, t, "EventType"); }
FrictionKind   parseFrictionKind(std::string_view t)   { return valueOf(kFrictionKindNames, t, "FrictionKind"); }
BaselineMethod parseBaselineMethod(std::string_view t) { return valueOf(kBaselineMethodNames, t, "BaselineMethod"); }
RootCause      parseRootCause(std::string_view t)      { return valueOf(kRootCauseNames, t, "RootCause"); }
IssueStatus    parseIssueStatus(std::string_view t)    { return valueOf(kIssueStatusNames, t, "IssueStatus"); }
EscapeAnswer   parseEscapeAnswer(std::string_view t)   { return valueOf(kEscapeAnswerNames, t, "EscapeAnswer"); }

} // namespace apppulse::domain
