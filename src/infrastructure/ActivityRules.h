#pragma once
// -----------------------------------------------------------------------------
// ActivityRules - pencereyi ekrana eşleyen kurallar (Tampon 18b; ajan 18c kullanır)
// -----------------------------------------------------------------------------
// Ajan çalışanın bilgisayarında önde olan pencereyi (uygulama + başlık) görür. KVKK (onaylı
// karar 2): Ham başlık HİÇ saklanmaz; ajan onu bu kurallarla bir ekran adına çevirir ve yalnızca
// sonucu olay günlüğüne yazar. Kurala uymayan pencere "DIGER" olur (hangi uygulama olduğu da
// yazılmaz).
//
// kurallar.csv (';' ayraç, UTF-8, ilk satır başlık; İLK UYAN kural geçerlidir, sıra önemlidir):
//   tur;uygulama;baslik_icerir;modul;is_turu;ad
//   EKRAN;erp.exe;Mal Kabul;Depo;mal_kabul;          -> hedef sistemin bir ekranı (iş)
//   HATA;erp.exe;E-42;;;Barkod okuma hatası          -> hata penceresi (sorun adıyla)
//   HATA;erp.exe;Hata;;;                             -> hata penceresi (sorunu belirsiz)
//   KACIS;excel.exe;;;;Excel                         -> kaçış aracı (başka yolla yapma)
//
// Eşleme: uygulama adı ve başlık BÜYÜK/KÜÇÜK HARFE DUYARSIZ karşılaştırılır; Türkçe harfler de
// (İ/ı/I/i aynı sayılır: "MAL KABUL" = "Mal Kabul"). baslik_icerir boşsa başlığa bakılmaz.

#include "infrastructure/CsvImport.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace apppulse::infrastructure {

enum class RuleKind {
    Screen,   // EKRAN: hedef sistemin bir ekranı -> modül + iş türü
    Error,    // HATA: hata penceresi -> sürtünme olayı (ad = sorun adı, boşsa belirsiz)
    Escape    // KACIS: kaçış aracı -> ad = araç adı (ör. Excel)
};

struct ActivityRule {
    int line = 0;
    RuleKind kind = RuleKind::Screen;
    std::string application;   // "erp.exe"
    std::string titleContains; // boş = başlığa bakma
    std::string module;        // yalnızca EKRAN
    std::string taskType;      // yalnızca EKRAN
    std::string name;          // HATA: sorun adı (boş olabilir); KACIS: araç adı
};

struct ActivityRules {
    std::vector<ActivityRule> rules;
    std::vector<ImportError> errors;   // dosya: "kurallar.csv"
    bool ok() const { return errors.empty(); }
};

inline constexpr std::string_view kRulesFileName = "kurallar.csv";

ActivityRules parseActivityRules(std::string_view csv);

// Önde olan pencereyi eşler; hiçbir kurala uymuyorsa boş (= DIGER). Ham başlık yalnızca bu
// fonksiyonun içinde kullanılır; sonuç yalnızca kuralın kendisidir.
std::optional<ActivityRule> matchWindow(const ActivityRules& rules, std::string_view application,
                                        std::string_view title);

// Karşılaştırma için metni sadeleştirir: ASCII ve Türkçe büyük harfler küçülür, İ/I/ı -> i.
std::string foldForMatch(std::string_view text);

} // namespace apppulse::infrastructure
