#pragma once
// -----------------------------------------------------------------------------
// DomainError - iş kuralı ihlallerini bildiren istisna sınıfı
// -----------------------------------------------------------------------------
// Ne zaman fırlatılır? Domain'e kurallara aykırı veri geldiğinde:
//   - oran 0-1 aralığının dışında,
//   - "2026-02-30" gibi var olmayan bir tarih,
//   - veritabanında tanımsız bir enum metni ("BILINMEYEN_SONUC").
//
// Neden hata kodu döndürmek yerine istisna?
//   Geçersiz bir nesnenin hiç oluşmaması gerekir. Kurucu fonksiyon değer
//   döndüremez; kuralı bozan veriyi reddetmenin C++'taki standart yolu istisnadır.
//   Ayrıca hata sessizce yutulamaz: yakalanmazsa program durur ve fark ederiz.
//
// Neden std::runtime_error kullanmadık da kendi sınıfımızı yazdık?
//   Üst katman (örn. UI) "bu bir iş kuralı hatası, kullanıcıya göster" ile
//   "bu beklenmedik bir sistem hatası" durumlarını ayırabilsin diye:
//       catch (const DomainError& e)       { /* kullanıcıya anlamlı mesaj */ }
//       catch (const std::exception& e)    { /* genel hata */ }
//   std::runtime_error'dan türettiğimiz için genel catch blokları da onu yakalar.
//
// İleride altyapı katmanında da benzer bir sınıf (örn. DatabaseError) olacak;
// o, domain'e değil infrastructure'a ait olacak.

#include <stdexcept>

namespace apppulse::domain {

class DomainError : public std::runtime_error {
public:
    // "Kalıtılan kurucu" (inheriting constructor): runtime_error'ın
    // DomainError("mesaj") kurucusunu aynen devralırız; tekrar yazmaya gerek yok.
    using std::runtime_error::runtime_error;
};

} // namespace apppulse::domain
