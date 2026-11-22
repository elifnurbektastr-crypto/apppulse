#pragma once
// -----------------------------------------------------------------------------
// IEscapeCheckRepository - kaçış sorusunun cevaplarını saklama ARAYÜZÜ (Tampon 8)
// -----------------------------------------------------------------------------
// Neden "cevabı kaydet" ile "olayı değiştir" TEK işlemde?
//   İkisi ayrı ayrı yapılsaydı arada bir hata, cevabı kaydedilmiş ama olayı hâlâ
//   "şüpheli" duran (ya da tersi) bir deneme bırakabilirdi. Uygulama bunu tek bir
//   SQLite transaction'ında yapar: ya ikisi birden olur ya hiçbiri.
//
// Cevabın ANLAMI (evet -> bildirim olur, hayır -> silinir) application katmanında
// (EscapeCheckService, 8b) kararlaştırılır; depo yalnızca bu kararı atomik uygular
// ve şüpheli olayın gerçekten o denemeye ait ŞÜPHELİ bir kaçış olduğunu denetler.

#include "domain/EscapeCheck.h"

#include <cstdint>
#include <string>
#include <vector>

namespace apppulse::domain {

class IEscapeCheckRepository {
public:
    virtual ~IEscapeCheckRepository() = default;

    // "Evet": Şüpheli olay (suspectedEventId) çalışan bildirimine dönüşür; araç ve süre
    // çalışanın verdiği değerler olur. Cevap kaydı da yazılır. Tek transaction.
    // Olay bu denemenin şüpheli kaçışı değilse ya da deneme zaten cevaplanmışsa DomainError.
    virtual void confirm(const EscapeCheck& check, std::int64_t suspectedEventId, const std::string& altTool,
                         double minutesSpent) = 0;

    // "Hayır": Şüpheli olay silinir, cevap kaydı yazılır. Tek transaction. Hatalar confirm gibi.
    virtual void deny(const EscapeCheck& check, std::int64_t suspectedEventId) = 0;

    // Bir modüldeki denemelere verilmiş tüm cevaplar (cevap zamanına göre sıralı).
    virtual std::vector<EscapeCheck> findByModule(std::int64_t moduleId) const = 0;
};

} // namespace apppulse::domain
