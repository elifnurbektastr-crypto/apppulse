#pragma once
// -----------------------------------------------------------------------------
// UsageEvent - bir iş denemesi sırasında yaşanan olayların SOYUT taban sınıfı
// -----------------------------------------------------------------------------
//                       UsageEvent (soyut)
//                        /              \
//              FrictionEvent        WorkaroundEvent
//         (hata, yavaşlık, tekrar)   (başka araca kaçış)
//
// HOCANIN SORUSU: "Neden burada kalıtım kullandın?" (Karar 2)
//   İki olay türünün ortak verisi var (ne zaman oldu, veri nereden geldi, hangi
//   soruna ait) ve AYNI SORUYA FARKLI CEVAP veriyorlar: "Bu olay kaç dakika
//   kaybettirdi?" Friction için cevap tekrar sayısından, Workaround için başka
//   araçta geçen süreden çıkar. Bu, polimorfizmin tam tanımı:
//       for (const auto& e : olaylar) toplam += e->estimatedLostMinutes(v);
//   Çağıran kod olayın türünü bilmez, sormaz; her olay kendi hesabını yapar.
//
//   Kalıtım YALNIZCA burada var. ResolutionEvent ayrı sınıf yapılmadı (Karar 1),
//   çünkü kendine özgü bir davranışı yoktu; içi boş kalıtım olurdu.
//
//   Alternatif: Tek bir "Event" sınıfı + tür alanı + if/switch. Yeni bir tür
//   eklendiğinde her switch'i bulup değiştirmek gerekirdi; unutulan bir switch
//   sessiz hataya yol açar. Kalıtımda yeni tür = yeni sınıf, eski kod değişmez
//   (Açık/Kapalı ilkesi).
//
// ÖNEMLİ (Karar 8): estimatedLostMinutes() bir YEDEK TAHMİNDİR. Normalde kayıp,
// denemenin ölçülen fazla süresidir (gerçek - beklenen); olaylar bu kaybın
// NEDENİNİ açıklar, üstüne eklenmez. Bu fonksiyon yalnızca o iş türü için
// beklenen süre (baseline) bilinmiyorsa kullanılır.
//
// Hangi denemeye ait olduğu (task_attempt_id) burada tutulmuyor: Olayın sahibi
// TaskAttempt'tir ve onu kendi listesinde taşır. Aynı bilgiyi iki yerde tutmak,
// ikisinin birbirini tutmaması riskini getirirdi.

#include "domain/DateTime.h"
#include "domain/Enums.h"

#include <cstdint>
#include <optional>

namespace apppulse::domain {

// İleri bildirim (forward declaration): Burada yalnızca "Assumptions diye bir
// sınıf var" demek yeterli, çünkü sadece referans olarak kullanıyoruz.
// Tam tanımı (#include) gerektiren .cpp dosyalarıdır. Böylece bu başlığı ekleyen
// her dosya gereksiz yere Assumptions.h'yi de derlemek zorunda kalmaz.
class Assumptions;

class UsageEvent {
public:
    // SANAL YIKICI ŞART: Olaylar unique_ptr<UsageEvent> (taban sınıf işaretçisi)
    // içinde tutulacak. Taban işaretçi üzerinden silinen bir nesnenin yıkıcısı
    // sanal değilse, alt sınıfın yıkıcısı çalışmaz (tanımsız davranış; örneğin
    // WorkaroundEvent'in altTool string'i serbest bırakılmaz).
    virtual ~UsageEvent() = default;

    // KOPYALAMA YASAK: Taban sınıf türünden kopyalama "dilimleme" (slicing)
    // yaratır: FrictionEvent'i UsageEvent olarak kopyalarsanız alt sınıfa ait
    // alanlar kesilip atılır. Olaylar zaten unique_ptr ile tek sahipli; kopyaya
    // ihtiyaç yok. "= delete" derleyiciye bu işlemleri yasaklatır.
    UsageEvent(const UsageEvent&) = delete;
    UsageEvent& operator=(const UsageEvent&) = delete;

    // --- Alt sınıfların doldurmak ZORUNDA olduğu fonksiyonlar ("= 0": saf sanal) -
    // Saf sanal fonksiyonu olan sınıf soyuttur: new UsageEvent(...) yazılamaz.
    // Bu doğru; "türü belirsiz bir olay" gerçek dünyada yoktur.

    // Veritabanındaki event_type sütunu için olayın türü.
    virtual EventType type() const = 0;

    // Yedek kayıp tahmini (dakika). Varsayımlar parametre olarak gelir, çünkü
    // örneğin "tekrar başına kaç dakika" yöneticinin ayarladığı bir değerdir.
    virtual double estimatedLostMinutes(const Assumptions& assumptions) const = 0;

    // --- Ortak veriler ----------------------------------------------------------
    std::optional<std::int64_t> id() const { return id_; }
    const DateTime& occurredAt() const { return occurredAt_; }
    DataSource source() const { return source_; }

    // Olayın bağlı olduğu sorun. Boşsa kayıp "sınıflandırılmamış" gösterilir
    // (Bölüm 7.3). Olay önce kaydedilir, sonra bir soruna bağlanabilir; bu
    // yüzden kurucuda değil, sonradan atanır.
    std::optional<std::int64_t> issueId() const { return issueId_; }
    void setIssueId(std::optional<std::int64_t> issueId);

    // Veritabanına kaydedilince repository kimliği atar.
    void setId(std::int64_t id);

protected:
    // protected kurucu: Yalnızca alt sınıflar çağırabilir. (Sınıf zaten soyut;
    // bu, niyeti ayrıca açıkça belirtir.)
    UsageEvent(DateTime occurredAt, DataSource source);

private:
    std::optional<std::int64_t> id_;        // Kaydedilmemişse boş.
    DateTime occurredAt_;
    DataSource source_;
    std::optional<std::int64_t> issueId_;   // Sınıflandırılmamışsa boş.
};

} // namespace apppulse::domain
