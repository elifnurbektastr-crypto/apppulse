#include "domain/Validation.h"

#include "domain/DomainError.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>
#include <string>

namespace apppulse::domain::validation {

namespace {

// Sayıyı okunur biçimde yazar: 1.33 -> "1.33", 480 -> "480".
// (std::to_string her zaman 6 ondalık basar: "1.330000". Hata mesajında çirkin.)
std::string formatNumber(double value)
{
    std::ostringstream out;
    out << value;
    return out.str();
}

[[noreturn]] void fail(std::string_view field, const std::string& rule, double given)
{
    // [[noreturn]]: Derleyiciye "bu fonksiyon asla normal dönmez" der.
    throw DomainError(std::string(field) + " " + rule + ", verilen: " + formatNumber(given));
}

} // namespace (anonim)

void requireFinite(double value, std::string_view field)
{
    if (!std::isfinite(value)) {
        throw DomainError(std::string(field) + " geçerli bir sayı olmalı (NaN/sonsuz olamaz)");
    }
}

void requireAtLeast(double value, double min, std::string_view field)
{
    requireFinite(value, field);
    if (value < min) {
        fail(field, "en az " + formatNumber(min) + " olmalı", value);
    }
}

void requireGreaterThan(double value, double min, std::string_view field)
{
    requireFinite(value, field);
    if (value <= min) {
        fail(field, formatNumber(min) + " değerinden büyük olmalı", value);
    }
}

void requireBetween(double value, double min, double max, std::string_view field)
{
    requireFinite(value, field);
    if (value < min || value > max) {
        fail(field, formatNumber(min) + " ile " + formatNumber(max) + " arasında olmalı", value);
    }
}

void requireNotBlank(std::string_view text, std::string_view field)
{
    // std::all_of: Tüm karakterler koşulu sağlıyor mu? (STL algoritması)
    // Boş metinde de true döner; yani "" ve "   " ikisi de reddedilir.
    // unsigned char dönüşümü: Türkçe harfler UTF-8'de 127'den büyük baytlardır;
    // char işaretli olduğunda negatif görünürler ve isspace'e negatif değer
    // vermek tanımsız davranıştır. Önce unsigned char'a çeviriyoruz.
    const bool blank = std::all_of(text.begin(), text.end(),
        [](char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; });
    if (blank) {
        throw DomainError(std::string(field) + " boş olamaz");
    }
}

void requirePositiveId(std::int64_t id, std::string_view field)
{
    if (id <= 0) {
        throw DomainError(std::string(field) + " pozitif olmalı, verilen: " + std::to_string(id));
    }
}

} // namespace apppulse::domain::validation
