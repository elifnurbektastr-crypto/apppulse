#include "domain/DateTime.h"

#include "domain/DomainError.h"

#include <cmath>
#include <iomanip>
#include <sstream>

namespace apppulse::domain {

namespace {

constexpr std::int64_t kSecondsPerDay = 24 * 60 * 60;

bool isLeapYear(int year)
{
    // Gregoryen takvim kuralı: 4'e bölünen yıllar artık yıldır;
    // ama 100'e bölünenler değildir; ama 400'e bölünenler yine artık yıldır.
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int daysInMonth(int year, int month)
{
    constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return kDays[month - 1];
}

// Takvim tarihi -> 1970-01-01'den bu yana gün sayısı.
// Howard Hinnant'ın yaygın olarak kullanılan, kamuya açık algoritması:
// http://howardhinnant.github.io/date_algorithms.html  (days_from_civil)
// Fikir: Yılı Mart'ta başlatırsak Şubat (değişken uzunluklu ay) yılın sonuna
// düşer ve hesap sadeleşir. Ayrıntısını ezberlemek gerekmez; testler doğruluyor.
std::int64_t daysFromCivil(int year, int month, int day)
{
    const std::int64_t y = year - (month <= 2 ? 1 : 0);
    const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
    const std::int64_t yearOfEra = y - era * 400;                               // [0, 399]
    const std::int64_t shiftedMonth = month > 2 ? month - 3 : month + 9;        // Mart = 0
    const std::int64_t dayOfYear = (153 * shiftedMonth + 2) / 5 + day - 1;      // [0, 365]
    const std::int64_t dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
    return era * 146097 + dayOfEra - 719468;
}

struct CivilDate {
    int year;
    int month;
    int day;
};

// Gün sayısı -> takvim tarihi (yukarıdakinin tersi; civil_from_days).
CivilDate civilFromDays(std::int64_t days)
{
    days += 719468;
    const std::int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const std::int64_t dayOfEra = days - era * 146097;                                   // [0, 146096]
    const std::int64_t yearOfEra =
        (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;      // [0, 399]
    const std::int64_t dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const std::int64_t shiftedMonth = (5 * dayOfYear + 2) / 153;                         // Mart = 0
    const std::int64_t day = dayOfYear - (153 * shiftedMonth + 2) / 5 + 1;
    const std::int64_t month = shiftedMonth < 10 ? shiftedMonth + 3 : shiftedMonth - 9;
    const std::int64_t year = yearOfEra + era * 400 + (month <= 2 ? 1 : 0);
    return {static_cast<int>(year), static_cast<int>(month), static_cast<int>(day)};
}

// text[pos .. pos+length) aralığındaki rakamları sayıya çevirir.
// Neden std::stoi değil? stoi "12ab" gibi metinlerin başını okuyup sessizce
// devam eder ve "+5" gibi işaretleri kabul eder. Biz her karakterin rakam
// olduğundan emin olmak istiyoruz.
int readDigits(std::string_view text, std::size_t pos, std::size_t length)
{
    int value = 0;
    for (std::size_t i = pos; i < pos + length; ++i) {
        const char c = text[i];
        if (c < '0' || c > '9') {
            throw DomainError("Geçersiz tarih metni: '" + std::string(text)
                              + "' (beklenen biçim: YYYY-MM-DDTHH:MM:SS)");
        }
        value = value * 10 + (c - '0');
    }
    return value;
}

void requireInRange(int value, int min, int max, const char* fieldName)
{
    if (value < min || value > max) {
        throw DomainError(std::string("Geçersiz ") + fieldName + ": " + std::to_string(value)
                          + " (izin verilen: " + std::to_string(min) + "-" + std::to_string(max) + ")");
    }
}

} // namespace (anonim)

DateTime::DateTime(int year, int month, int day, int hour, int minute, int second)
{
    // Önce doğrula, sonra hesapla: geçersiz bir DateTime nesnesi hiç oluşamaz.
    requireInRange(year, 1, 9999, "yıl");       // ISO biçimi 4 haneli yıl ister.
    requireInRange(month, 1, 12, "ay");
    requireInRange(day, 1, daysInMonth(year, month), "gün");
    requireInRange(hour, 0, 23, "saat");
    requireInRange(minute, 0, 59, "dakika");
    requireInRange(second, 0, 59, "saniye");

    seconds_ = daysFromCivil(year, month, day) * kSecondsPerDay
             + static_cast<std::int64_t>(hour) * 3600
             + static_cast<std::int64_t>(minute) * 60
             + second;
}

DateTime DateTime::parse(std::string_view text)
{
    // Konumlar:   0123456789012345678
    // Biçim:      YYYY-MM-DDTHH:MM:SS   (tam 19 karakter)
    const bool shapeOk = text.size() == 19
                      && text[4] == '-' && text[7] == '-'
                      && (text[10] == 'T' || text[10] == ' ')
                      && text[13] == ':' && text[16] == ':';
    if (!shapeOk) {
        throw DomainError("Geçersiz tarih metni: '" + std::string(text)
                          + "' (beklenen biçim: YYYY-MM-DDTHH:MM:SS)");
    }

    // Sayısal aralık denetimi (ay 1-12 vb.) kurucu fonksiyonda yapılır;
    // kuralları iki yerde tekrarlamıyoruz.
    return DateTime(readDigits(text, 0, 4),    // yıl
                    readDigits(text, 5, 2),    // ay
                    readDigits(text, 8, 2),    // gün
                    readDigits(text, 11, 2),   // saat
                    readDigits(text, 14, 2),   // dakika
                    readDigits(text, 17, 2));  // saniye
}

namespace {

struct DayAndSecond {
    std::int64_t days;           // 1970-01-01'den bu yana gün
    std::int64_t secondOfDay;    // 0 - 86399
};

// seconds_ negatif olabilir (1970 öncesi). C++'ta tamsayı bölmesi sıfıra
// doğru yuvarlar (-1 / 86400 == 0); biz aşağı yuvarlamak istiyoruz, düzeltiyoruz.
DayAndSecond splitSeconds(std::int64_t seconds)
{
    std::int64_t days = seconds / kSecondsPerDay;
    std::int64_t secondOfDay = seconds % kSecondsPerDay;
    if (secondOfDay < 0) {
        secondOfDay += kSecondsPerDay;
        --days;
    }
    return {days, secondOfDay};
}

} // namespace (anonim)

int DateTime::isoWeekday() const
{
    // 1970-01-01 bir Perşembe'ydi (ISO: 4). Gün sayısının 7'ye göre kalanı
    // haftanın gününü verir; negatif günler için kalanı pozitife çeviriyoruz.
    const std::int64_t days = splitSeconds(seconds_).days;
    const std::int64_t mondayBased = ((days % 7) + 7 + 3) % 7;   // 0 = Pazartesi
    return static_cast<int>(mondayBased) + 1;
}

int DateTime::minuteOfDay() const
{
    return static_cast<int>(splitSeconds(seconds_).secondOfDay / 60);
}

std::string DateTime::toString() const
{
    const auto [days, secondsOfDay] = splitSeconds(seconds_);   // yapılandırılmış bağlama
    const CivilDate date = civilFromDays(days);

    // ostringstream: C++ usulü metin biçimlendirme. setw(2) + setfill('0')
    // "9"u "09" yapar. (Alternatif: C'nin snprintf'i; daha kısa ama tip güvenli değil.)
    std::ostringstream out;
    out << std::setfill('0')
        << std::setw(4) << date.year << '-'
        << std::setw(2) << date.month << '-'
        << std::setw(2) << date.day << 'T'
        << std::setw(2) << secondsOfDay / 3600 << ':'
        << std::setw(2) << (secondsOfDay % 3600) / 60 << ':'
        << std::setw(2) << secondsOfDay % 60;
    return out.str();
}

double DateTime::minutesUntil(const DateTime& later) const
{
    return static_cast<double>(later.seconds_ - seconds_) / 60.0;
}

DateTime DateTime::plusMinutes(double minutes) const
{
    if (!std::isfinite(minutes)) {
        throw DomainError("Eklenecek dakika geçerli bir sayı olmalı");
    }
    DateTime result = *this;   // kopya; *this değişmez
    result.seconds_ += static_cast<std::int64_t>(std::llround(minutes * 60.0));
    return result;
}

} // namespace apppulse::domain
