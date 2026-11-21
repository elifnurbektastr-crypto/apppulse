#pragma once
// -----------------------------------------------------------------------------
// DateTime - saat dilimsiz tarih-saat (saniye hassasiyetinde)
// -----------------------------------------------------------------------------
// Ne işe yarar? Veritabanındaki "2026-11-18T09:30:00" metnini okur ve iki an
// arasındaki dakika farkını verir. Bu fark, denemenin gerçek süresinin
// (dolayısıyla kayıp sürenin) ölçümüdür (Bölüm 7.2).
//
// Neden kendi sınıfımız?
//   C++17'de hazır bir ISO tarih ayrıştırıcısı yok (std::chrono::parse C++20'de
//   geldi). std::get_time + mktime ise bilgisayarın yerel saat dilimine ve yaz
//   saati uygulamasına bağlıdır; aynı veri farklı bilgisayarda farklı sonuç verebilir.
//   Alternatif: Howard Hinnant'ın "date" kütüphanesi. Güçlüdür ama tek bir
//   ihtiyaç için dış bağımlılık getirir.
//
// Onaylanan karar: Saat dilimi YOK. Tüm zamanlar aynı yerel saat kabul edilir;
// biz yalnızca aradaki farkı kullanıyoruz. Bu nedenle yaz saati geçişine denk
// gelen bir denemede 1 saatlik hata olabilir. Prototip için kabul edilebilir,
// docs/ altında varsayım olarak belgelenecek.
//
// İçeride ne tutuluyor? 1970-01-01T00:00:00'dan bu yana geçen saniye sayısı.
// Karşılaştırma ve fark almak böylece basit tamsayı işlemi olur.
// Değer nesnesidir (value object): oluşturulduktan sonra değişmez.

#include <cstdint>
#include <string>
#include <string_view>

namespace apppulse::domain {

class DateTime {
public:
    // Parçalardan oluşturur; geçersiz tarih/saatte DomainError fırlatır.
    // (Örn. 2026-02-29 geçersizdir, 2026 artık yıl değil.)
    // Varsayılan argümanlar: DateTime(2026, 11, 18) gece yarısını verir.
    DateTime(int year, int month, int day, int hour = 0, int minute = 0, int second = 0);

    // "YYYY-MM-DDTHH:MM:SS" biçimindeki metni okur.
    // Ayraç olarak 'T' yerine boşluk da kabul edilir, çünkü SQLite'ın kendi
    // datetime() fonksiyonu "2026-11-18 09:30:00" biçiminde üretir.
    // Neden kurucu fonksiyon değil de statik fonksiyon? "DateTime::parse(metin)"
    // yazınca ne yaptığı okunur; ayrıca string alan bir kurucu, string'lerin
    // istemeden DateTime'a dönüşmesine yol açabilirdi.
    static DateTime parse(std::string_view text);

    // Her zaman 'T' ayraçlı ISO biçiminde yazar: "2026-11-18T09:30:00"
    std::string toString() const;

    // Bu andan 'later' anına kadar geçen dakika (kesirli olabilir: 90 sn = 1,5 dk).
    // 'later' daha önceyse sonuç NEGATİF olur. Bu genel bir yardımcı olduğu için
    // burada hata fırlatmıyoruz; "bitiş başlangıçtan önce olamaz" kuralı
    // TaskAttempt'in işidir ve orada uygulanır (şemadaki CHECK kısıtı gibi).
    double minutesUntil(const DateTime& later) const;

    // Bu andan 'minutes' dakika sonrası (negatifse öncesi). Kesirli dakika en yakın
    // saniyeye yuvarlanır. Nesneyi DEĞİŞTİRMEZ, yeni bir DateTime döndürür
    // (değer nesnesi). Simülatör ve testler "başlangıç + 30 dk" üretmek için kullanır.
    DateTime plusMinutes(double minutes) const;

    // ISO haftanın günü: 1 = Pazartesi ... 7 = Pazar. (Simülatör hafta sonunu atlar.)
    int isoWeekday() const;

    // Gece yarısından bu yana geçen tam dakika (0 - 1439). Örn. 09:30 -> 570.
    int minuteOfDay() const;

    // Karşılaştırma operatörleri. "friend" olarak tanımlandılar ki private
    // seconds_ alanına erişebilsinler. C++20'de tek bir <=> yeterdi; C++17'de
    // altısını yazmak gerekiyor.
    friend bool operator==(const DateTime& a, const DateTime& b) { return a.seconds_ == b.seconds_; }
    friend bool operator!=(const DateTime& a, const DateTime& b) { return a.seconds_ != b.seconds_; }
    friend bool operator< (const DateTime& a, const DateTime& b) { return a.seconds_ <  b.seconds_; }
    friend bool operator<=(const DateTime& a, const DateTime& b) { return a.seconds_ <= b.seconds_; }
    friend bool operator> (const DateTime& a, const DateTime& b) { return a.seconds_ >  b.seconds_; }
    friend bool operator>=(const DateTime& a, const DateTime& b) { return a.seconds_ >= b.seconds_; }

private:
    std::int64_t seconds_;   // 1970-01-01T00:00:00'dan bu yana saniye.
};

} // namespace apppulse::domain
