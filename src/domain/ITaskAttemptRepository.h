#pragma once
// -----------------------------------------------------------------------------
// ITaskAttemptRepository - iş denemelerini saklama/okuma ARAYÜZÜ
// -----------------------------------------------------------------------------
// HOCANIN SORUSU: "Arayüz neden domain'de, SQLite sınıfı neden infrastructure'da?"
//   Bağımlılığı Tersine Çevirme İlkesi (Dependency Inversion, Bölüm 5):
//
//       application (AnalyticsService) ──kullanır──▶ ITaskAttemptRepository  (domain)
//                                                           ▲
//                                                      uygular │
//                                       SqliteTaskAttemptRepository (infrastructure)
//
//   Hesap servisi yalnızca bu arayüzü bilir; verinin SQLite'tan mı, CSV'den mi,
//   testteki sahte bir listeden mi geldiğini bilmez. Böylece:
//     - Hesap kodu veritabanı olmadan test edilebilir (sahte repository ile),
//     - Veritabanı değişirse hesap kodu değişmez,
//     - domain hâlâ hiçbir şeye bağımlı değildir (bu dosya SQLite içermez).
//   Alternatif: Servisler doğrudan SqliteTaskAttemptRepository kullanırdı.
//   Daha az dosya, ama iş mantığı SQLite'a yapışırdı.
//
// Neden diyagramdaki tek "IRepository" yerine varlık başına arayüz?
//   Her varlığın sorguları farklı (denemeler modüle göre, varsayımlar kuruma
//   göre aranır). Tek genel arayüz ya çok genel kalır ya da şişer.
//   (PROJE_OZETI.md Bölüm 6'daki notla uyumlu.)
//
// Hatalar: Uygulamalar kendi altyapı hatalarını fırlatabilir (örn. SQLite için
// DatabaseError). Hepsi std::runtime_error'dan türer; üst katman onu yakalar.

#include "domain/TaskAttempt.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace apppulse::domain {

class ITaskAttemptRepository {
public:
    // Arayüz de bir taban sınıftır: Uygulamalar taban işaretçi/referans
    // üzerinden kullanılacağı için sanal yıkıcı şart (UsageEvent'teki gerekçe).
    virtual ~ITaskAttemptRepository() = default;

    // Yeni denemeyi TÜM olaylarıyla birlikte kaydeder: ya hepsi ya hiçbiri.
    // Başarılı olursa denemeye ve olaylarına id atanır (setId).
    // Deneme zaten kaydedilmişse (id dolu) DomainError fırlatır.
    // Parametre const değil, çünkü kayıt sonrası id'ler nesneye yazılır.
    virtual void save(TaskAttempt& attempt) = 0;

    // Tampon 8: KAYITLI bir denemeye sonradan olay ekler (ör. tespit edilen şüpheli kaçış).
    // Başarılı olursa olaya id atanır. Deneme yoksa ya da olayın id'si zaten doluysa hata.
    // Neden ayrı fonksiyon? save() denemeyi bir kez, olaylarıyla birlikte yazar; şüphe ise
    // deneme kaydedildikten SONRA, diğer denemelere bakılarak tespit edilir.
    virtual void addEvent(std::int64_t attemptId, UsageEvent& event) = 0;

    // id ile bulamazsa boş optional döner (hata değil: "yok" geçerli bir cevap).
    virtual std::optional<TaskAttempt> findById(std::int64_t id) const = 0;

    // Bir modüldeki tüm denemeler, olaylarıyla birlikte, başlangıç zamanına göre sıralı.
    // TaskAttempt taşınabilir olduğu için vector içinde değerle döndürülebilir.
    virtual std::vector<TaskAttempt> findByModule(std::int64_t moduleId) const = 0;
};

} // namespace apppulse::domain
