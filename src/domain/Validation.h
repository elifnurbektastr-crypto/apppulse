#pragma once
// -----------------------------------------------------------------------------
// Validation - domain sınıflarının ortak doğrulama yardımcıları
// -----------------------------------------------------------------------------
// Her fonksiyon kurala uymayan değerde DomainError fırlatır; uyuyorsa hiçbir şey
// yapmaz. Kullanımı: requireBetween(oran, 0.0, 1.0, "Giderilebilir oran");
//
// Neden ayrı dosya? Aynı kurallar (0-1 arası, negatif olamaz, boş olamaz)
// Assumptions, Issue ve olay sınıflarında tekrar ediyor. Tek yerde yazılırsa
// hata mesajları tutarlı olur ve bir düzeltme her yere birden yansır (DRY:
// "Don't Repeat Yourself").
//
// Neden sınıf değil de namespace içinde serbest fonksiyonlar? Saklanacak durum
// yok; bunlar sadece kontrol eden fonksiyonlar. Ayrı bir alt namespace
// (validation::) kullanıyoruz ki çağrı yerinde nereden geldikleri belli olsun.

#include <cstdint>
#include <string_view>

namespace apppulse::domain::validation {

// Sayı NaN ya da sonsuz olamaz. (NaN ile her karşılaştırma false döndüğü için
// diğer kontroller onu tek başına yakalayamaz; hepsi önce bunu çağırır.)
void requireFinite(double value, std::string_view field);

// value >= min
void requireAtLeast(double value, double min, std::string_view field);

// value > min  (sınırın kendisi de geçersiz)
void requireGreaterThan(double value, double min, std::string_view field);

// min <= value <= max
void requireBetween(double value, double min, double max, std::string_view field);

// Metin boş ya da yalnızca boşluk olamaz.
void requireNotBlank(std::string_view text, std::string_view field);

// Veritabanı kimlikleri (id) pozitiftir.
void requirePositiveId(std::int64_t id, std::string_view field);

} // namespace apppulse::domain::validation
