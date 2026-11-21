#pragma once
// -----------------------------------------------------------------------------
// RootCauseAdvisor - kök nedene göre önerilen aksiyon (İş birimi 2, Bölüm 7.7)
// -----------------------------------------------------------------------------
// Ana fikir: Her yavaşlık "kodu düzeltin" demek DEĞİLDİR. Aynı kayıp, nedenine
// göre farklı bir ekibin farklı bir işi olabilir:
//
//   Teknik hata        -> Hatayı düzelt        (Yazılım / BT ekibi)
//   Kullanım zorluğu   -> Arayüzü iyileştir    (Ürün / UX ekibi)
//   Eğitim eksiği      -> Eğitim ver           (İK / eğitim birimi ve ekip yöneticisi)
//   Süreç uyumsuzluğu  -> Süreci gözden geçir  (Süreç sahibi / iş birimi)
//
// HOCANIN SORUSU: "Neden her kök neden için ayrı bir sınıf (polimorfizm) yok?"
//   Nedenler arasında bir DAVRANIŞ farkı yok; yalnızca farklı metin ve sorumlu
//   var. Bu bir veri eşlemesidir, tablo ile ifade edilir (Enums.cpp'deki gibi).
//   Kalıtımı yalnızca gerçek davranış farkında kullanıyoruz (Karar 2) ve
//   gereksiz desen eklemiyoruz (Bölüm 12). Neden sayısı ya da kuralları
//   karmaşıklaşırsa (örn. nedene göre farklı hesap) o zaman sınıflara geçilir.
//
// Önceliği ETKİLEMEZ: Kök neden "ne yapılacağını" söyler; net fayda her sorunun
// kendi oranı ve maliyetinden hesaplanır (onaylanan karar 2).
//
// Metinler panel ve konsol demosunda aynı olsun diye burada, tek yerde.

#include "domain/Enums.h"

#include <string>

namespace apppulse::application {

enum class ActionType {
    FixDefect,          // Hatayı düzelt
    ImproveInterface,   // Arayüzü iyileştir
    ProvideTraining,    // Eğitim ver
    ReviewProcess       // Süreci gözden geçir
};

struct RecommendedAction {
    ActionType type = ActionType::FixDefect;
    std::string title;         // kısa: "Eğitim ver"
    std::string owner;         // sorumlu: "İK / eğitim birimi ve ekip yöneticisi"
    std::string description;   // bir-iki cümle
};

// Geçersiz (tanımsız) bir enum değeri verilirse DomainError.
RecommendedAction recommendActionFor(domain::RootCause cause);

// Kök neden yazılımın kendisinde mi? Yalnızca TEKNIK_HATA için true.
// Panelin "kaybın %X'i teknik değil" göstergesi bunu kullanır.
bool isTechnical(domain::RootCause cause);

} // namespace apppulse::application
