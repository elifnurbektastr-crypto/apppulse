#pragma once
// -----------------------------------------------------------------------------
// TaskAttempt - bir çalışanın bir işi yapma denemesi
// -----------------------------------------------------------------------------
// Ürünün omurgası (Bölüm 3): Hata (FrictionEvent), kaçış (WorkaroundEvent) ve
// sonuç (TaskOutcome) aynı denemenin altında birleşir. Böylece "3 hata aldı,
// Excel'e geçti, iş normalden 25 dk uzun sürdü" tek bir hikâye olarak okunur.
//
// SAHİPLİK (RAII):
//   Deneme, olaylarını std::vector<std::unique_ptr<UsageEvent>> içinde tutar.
//     - unique_ptr: "Bu nesnenin TEK sahibi benim." Deneme yok olunca vektör,
//       vektör yok olunca her unique_ptr, o da olayı otomatik siler. Hiçbir
//       yerde "delete" yazmıyoruz; bellek sızıntısı olamaz.
//     - Neden işaretçi? UsageEvent soyut; vektörde doğrudan UsageEvent nesnesi
//       tutulamaz. Farklı boyutlu alt sınıflar ancak işaretçi üzerinden aynı
//       listede durabilir.
//     - Neden shared_ptr değil? Olayın birden fazla sahibi yok. shared_ptr
//       gereksiz sayaç maliyeti getirir ve "kim sahibi?" sorusunu bulanıklaştırır.
//
//   Sonuç: TaskAttempt KOPYALANAMAZ, yalnızca TAŞINABİLİR (move). Bu istenen
//   davranış: Bir denemenin iki kopyası aynı olayların iki sahibi olurdu.
//   Bu kuralı aşağıda "= delete" / "= default" ile AÇIKÇA yazıyoruz. Neden
//   derleyiciye bırakmıyoruz? std::vector, içeriği kopyalanamasa bile dışarıya
//   "kopyalanabilirim" diye görünür; hata ancak biri gerçekten kopyalamaya
//   kalkınca, okunması zor bir şablon hatası olarak çıkar. Açık bildirim hem
//   niyeti belgeler hem de anlaşılır bir derleme hatası verir. (Bunu
//   TaskAttemptTest'teki static_assert yakaladı.)
//
// Hesaplamalar (yavaş mı, kayıp kaç dakika, aykırı mı) burada DEĞİL,
// application katmanında (AnalyticsService): Onlar varsayımlara ve beklenen
// süreye bağlı. Deneme sadece kendi ölçümünü (süresini) bilir.

#include "domain/DateTime.h"
#include "domain/Enums.h"
#include "domain/UsageEvent.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::domain {

class TaskAttempt {
public:
    // taskType: iş türü, örn. "stok_guncelleme" (beklenen süre bu düzeyde tutulur)
    // userCode: kuruma özel tuzla üretilmiş hash (Karar 7, KVKK). Kişi adı DEĞİL.
    // endedAt:  deneme bitmemiş/terk edilmiş ve bitiş zamanı bilinmiyorsa boş.
    //
    // Kural (şemadaki CHECK): endedAt, startedAt'ten önce olamaz. Ters zamanlı
    // kayıt veri hatasıdır; DomainError fırlatılır ve deneme hiç oluşmaz.
    TaskAttempt(std::int64_t moduleId, std::string taskType, std::string userCode,
                DateTime startedAt, std::optional<DateTime> endedAt, TaskOutcome outcome);

    // Kopyalama yasak, taşıma serbest (yukarıdaki SAHİPLİK notuna bakın).
    TaskAttempt(const TaskAttempt&) = delete;
    TaskAttempt& operator=(const TaskAttempt&) = delete;
    TaskAttempt(TaskAttempt&&) = default;
    TaskAttempt& operator=(TaskAttempt&&) = default;
    ~TaskAttempt() = default;

    std::optional<std::int64_t> id() const { return id_; }
    void setId(std::int64_t id);

    std::int64_t moduleId() const { return moduleId_; }
    const std::string& taskType() const { return taskType_; }
    const std::string& userCode() const { return userCode_; }
    const DateTime& startedAt() const { return startedAt_; }
    const std::optional<DateTime>& endedAt() const { return endedAt_; }
    TaskOutcome outcome() const { return outcome_; }

    // Tampon 12 (S1 düzeltmesi): İş büyüklüğü, ör. faturadaki kalem sayısı. İsteğe bağlı:
    // ERP bu bilgiyi veriyorsa beklenen süre büyüklüğe göre gruplanır (büyük iş büyük
    // işlerle karşılaştırılır). Yoksa boş; hesap eskisi gibi çalışır. 0'dan büyük olmalı.
    // Neden kurucu parametresi değil? İsteğe bağlı bir bilgi; mevcut tüm çağrılar değişmesin.
    const std::optional<int>& workUnits() const { return workUnits_; }
    void setWorkUnits(std::optional<int> units);

    // Gerçek süre (dakika) = endedAt - startedAt. Bu bir ÖLÇÜMDÜR (otomatik zaman
    // damgaları), tahmin değil. Bitiş zamanı yoksa boş döner: süresi
    // bilinmeyen deneme için 0 dakika demek yanlış olurdu.
    std::optional<double> durationMinutes() const;

    // Olayı denemeye ekler ve SAHİPLİĞİNİ devralır. Çağıran std::move ile verir:
    //     attempt.addEvent(std::make_unique<FrictionEvent>(...));
    // Bundan sonra olayın sahibi denemedir. Boş işaretçi (nullptr) reddedilir.
    void addEvent(std::unique_ptr<UsageEvent> event);

    // Olaylara salt okunur erişim. Vektör const olduğu için dışarıdan olay
    // eklenip silinemez; ekleme yalnızca addEvent üzerinden (kural denetimiyle).
    const std::vector<std::unique_ptr<UsageEvent>>& events() const { return events_; }

private:
    std::optional<std::int64_t> id_;
    std::int64_t moduleId_;
    std::string taskType_;
    std::string userCode_;
    DateTime startedAt_;
    std::optional<DateTime> endedAt_;
    TaskOutcome outcome_;
    std::optional<int> workUnits_;
    std::vector<std::unique_ptr<UsageEvent>> events_;
};

} // namespace apppulse::domain
