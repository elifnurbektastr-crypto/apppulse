#pragma once
// -----------------------------------------------------------------------------
// SimulatorAdapter - gerçekçi, TEKRARLANABİLİR demo verisi üreten ERP simülatörü
// -----------------------------------------------------------------------------
// IEventSourceAdapter'ın ilk uygulaması. Gerçek bir ERP log'u okumak yerine,
// verilen profillere göre denemeler ve olaylar üretir. Üretilen her şey
// "simüle" olarak etiketlenir (isSimulated() == true).
//
// Bir denemenin üretimi (iş günlerinde, iş saatleri içinde):
//   1. Normal süre: tipik sürenin etrafında normal dağılım (varsayılan %15 sapma).
//   2. Nadiren AYKIRI: unutulmuş açık ekran (500-900 dk), olaysız.
//   3. Soruna özgü olasılıkla SÜRTÜNME: 1-4 tekrar, her biri 3-7 dk ekler.
//        -> olasılıkla Excel'e KAÇIŞ (10-30 dk, çalışan bildirimi): BASKA_YOLDA
//        -> değilse olasılıkla TERK
//        -> değilse sistemde biter (tekrarlar kadar uzamış olarak)
//   4. Sürtünme yoksa küçük olasılıkla OLAYSIZ YAVAŞLIK (süre × 1,4-1,9):
//      "sınıflandırılmamış" kaybın kaynağı.
//
// TEKRARLANABİLİRLİK: Aynı tohum (seed) + aynı profiller = aynı veri.
// fetchAttempts her çağrıda rastgele sayı üretecini tohumdan YENİDEN başlatır;
// bu yüzden const'tur ve iki çağrı aynı sonucu verir.
// SINIR: C++ standardı std::normal_distribution vb. dağılımların iç
// algoritmasını sabitlemez. Aynı tohum FARKLI bir derleyicide farklı sayılar
// üretebilir. Testler bu yüzden tam değerlere değil özelliklere bakar.
//
// Demo varsayımı (docs/VARSAYIMLAR.md, Bölüm 12): Gerçekte olayı bir soruna
// insan bağlar; simülatör nedeni bildiği için sürtünmelerin %80'ini bağlı
// üretir. Kaçış olayı, onu tetikleyen sürtünmeyle aynı soruna bağlanır.

#include "domain/Enums.h"
#include "domain/IEventSourceAdapter.h"

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace apppulse::infrastructure {

// Bir sorunun bir iş türünde nasıl "davrandığı".
struct SimulatedIssueProfile {
    std::int64_t issueId = 0;
    domain::FrictionKind kind = domain::FrictionKind::Hata;
    double frictionProbability = 0.0;   // denemede bu sorunun ortaya çıkma olasılığı
    double escapeProbability = 0.0;     // sürtünmeden sonra Excel'e kaçma olasılığı
    double abandonProbability = 0.0;    // kaçmadıysa işi bırakma olasılığı

    // Önce/sonra demosu için: Bu andan itibaren başlayan denemelerde sürtünme olasılığı
    // 'frictionProbabilityAfter' olur (iyileştirme uygulandı). Boşsa olasılık hiç değişmez.
    std::optional<domain::DateTime> improvedFrom;
    double frictionProbabilityAfter = 0.0;
};

// Bir modüldeki bir iş türünün profili.
struct SimulatedTaskProfile {
    std::int64_t moduleId = 0;
    std::string taskType;
    double typicalMinutes = 0.0;   // sorunsuz bir denemenin tipik süresi
    int attemptsPerDay = 0;        // iş günü başına deneme sayısı
    std::vector<SimulatedIssueProfile> issues;
};

// Tüm profiller için ortak ayarlar. Varsayılanlar demo senaryosu içindir.
struct SimulationSettings {
    unsigned seed = 42;
    double durationSpread = 0.15;              // normal sürenin göreli standart sapması
    int maxRetries = 4;
    double minutesPerRetryMin = 3.0;
    double minutesPerRetryMax = 7.0;
    double excelMinutesMin = 10.0;
    double excelMinutesMax = 30.0;
    double classifiedShare = 0.8;              // sürtünmelerin soruna bağlı üretilen payı
    double silentSlownessProbability = 0.03;   // olaysız yavaş deneme
    double outlierProbability = 0.005;         // unutulmuş açık ekran
    int workdayStartMinute = 8 * 60 + 30;      // 08:30
    int workdayEndMinute = 17 * 60 + 30;       // 17:30
    int userCount = 12;                        // farklı (anonim) kullanıcı kodu sayısı
};

class SimulatorAdapter final : public domain::IEventSourceAdapter {
public:
    // Profiller ve ayarlar doğrulanır (olasılıklar 0-1, süreler > 0 ...);
    // geçersizse DomainError.
    explicit SimulatorAdapter(std::vector<SimulatedTaskProfile> profiles,
                              SimulationSettings settings = {});

    std::string sourceName() const override { return "ERP Simülatörü"; }
    bool isSimulated() const override { return true; }

    // 'from' gece yarısı olmalı (günler oradan sayılır). Hafta sonları atlanır.
    // Dönen liste başlangıç zamanına göre sıralıdır.
    std::vector<domain::TaskAttempt> fetchAttempts(const domain::DateTime& from,
                                                   const domain::DateTime& to) const override;

private:
    domain::TaskAttempt simulateAttempt(const SimulatedTaskProfile& profile,
                                        const domain::DateTime& day, std::mt19937& rng) const;

    std::vector<SimulatedTaskProfile> profiles_;
    SimulationSettings settings_;
};

} // namespace apppulse::infrastructure
