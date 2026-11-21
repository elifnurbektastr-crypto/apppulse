#pragma once
// -----------------------------------------------------------------------------
// IEventSourceAdapter - iş denemelerinin GELDİĞİ kaynak (Adapter deseni)
// -----------------------------------------------------------------------------
// HOCANIN SORUSU: "Gerçek bir ERP'ye nasıl bağlanırdınız?"
//   Her ERP'nin kayıt biçimi farklı (log dosyası, veritabanı tablosu, API...).
//   Adapter deseni: Her kaynak için bir "çevirici" yazılır; hepsi aynı arayüzü
//   sunar ve kaynağın kendi biçimini domain nesnelerine (TaskAttempt +
//   olaylar) çevirir. Ürünün geri kalanı kaynağın ne olduğunu bilmez.
//
//       IEventSourceAdapter
//         ├─ SimulatorAdapter   (bu sürüm: demo verisi üretir)
//         ├─ CsvAdapter         (planlanan: dışa aktarılmış log dosyası)
//         └─ SapAdapter vb.     (gerçek entegrasyon: kapsam dışı, Bölüm 9)
//
// Arayüz domain'de, uygulamalar infrastructure'da (Dependency Inversion, Bölüm 5).

#include "domain/DateTime.h"
#include "domain/TaskAttempt.h"

#include <string>
#include <vector>

namespace apppulse::domain {

class IEventSourceAdapter {
public:
    virtual ~IEventSourceAdapter() = default;

    // Raporlarda verinin kaynağını göstermek için (örn. "ERP Simülatörü").
    virtual std::string sourceName() const = 0;

    // Veri simüle mi? Demo verileri raporda AÇIKÇA etiketlenmeli (Bölüm 10).
    virtual bool isSimulated() const = 0;

    // [from, to) aralığında başlayan denemeler, olaylarıyla birlikte.
    // Dönen denemeler henüz KAYDEDİLMEMİŞTİR (id'siz); kaydetmek çağıranın işi.
    virtual std::vector<TaskAttempt> fetchAttempts(const DateTime& from, const DateTime& to) const = 0;
};

} // namespace apppulse::domain
