#include "infrastructure/SimulatorAdapter.h"

#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/Validation.h"
#include "domain/WorkaroundEvent.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <optional>
#include <utility>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

constexpr double kMinutesPerDay = 24.0 * 60.0;
constexpr double kShareBeforeFriction = 0.3;   // sürtünme, işin ~%30'u yapılmışken çıkar
constexpr double kOutlierMinMinutes = 500.0;
constexpr double kOutlierMaxMinutes = 900.0;

void validateProbability(double value, const char* name)
{
    validation::requireBetween(value, 0.0, 1.0, name);
}

// --- Rastgele sayı kısayolları ---------------------------------------------------
// std::mt19937: "Mersenne Twister" sözde rastgele sayı üreteci. Tohumdan
// başlatılır; aynı tohum aynı sayı dizisini üretir. Dağılım nesneleri
// (uniform, bernoulli...) üretecin ham sayılarını istenen biçime çevirir.

double uniformReal(std::mt19937& rng, double min, double max)
{
    return std::uniform_real_distribution<double>(min, max)(rng);
}

int uniformInt(std::mt19937& rng, int min, int max)
{
    return std::uniform_int_distribution<int>(min, max)(rng);
}

bool chance(std::mt19937& rng, double probability)
{
    return std::bernoulli_distribution(probability)(rng);
}

// Anonim kullanıcı kodu (KVKK, Karar 7: kişi adı yok). Simüle olduğu belli olsun.
std::string userCode(int index)
{
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "sim-u%02d", index);
    return buffer;
}

} // namespace (anonim)

SimulatorAdapter::SimulatorAdapter(std::vector<SimulatedTaskProfile> profiles, SimulationSettings settings)
    : profiles_(std::move(profiles))
    , settings_(settings)
{
    // Geçersiz bir ayar sessizce garip veri üretmesin; baştan reddet.
    validation::requireAtLeast(settings_.durationSpread, 0.0, "Süre sapması");
    if (settings_.maxRetries < 1) {
        throw DomainError("En fazla tekrar sayısı en az 1 olmalı");
    }
    if (settings_.minutesPerRetryMin > settings_.minutesPerRetryMax
        || settings_.excelMinutesMin > settings_.excelMinutesMax) {
        throw DomainError("Simülasyon aralıklarında alt sınır üst sınırdan büyük olamaz");
    }
    validateProbability(settings_.classifiedShare, "Sınıflandırılmış pay");
    validateProbability(settings_.silentSlownessProbability, "Olaysız yavaşlık olasılığı");
    validateProbability(settings_.outlierProbability, "Aykırı değer olasılığı");
    if (settings_.workdayStartMinute < 0 || settings_.workdayEndMinute > 24 * 60
        || settings_.workdayStartMinute >= settings_.workdayEndMinute) {
        throw DomainError("İş saatleri geçersiz");
    }
    if (settings_.userCount < 1) {
        throw DomainError("Kullanıcı sayısı en az 1 olmalı");
    }

    for (const SimulatedTaskProfile& profile : profiles_) {
        validation::requirePositiveId(profile.moduleId, "Modül kimliği");
        validation::requireNotBlank(profile.taskType, "İş türü");
        validation::requireGreaterThan(profile.typicalMinutes, 0.0, "Tipik süre");
        if (profile.attemptsPerDay < 0) {
            throw DomainError("Günlük deneme sayısı negatif olamaz");
        }
        for (const SimulatedIssueProfile& issue : profile.issues) {
            validation::requirePositiveId(issue.issueId, "Sorun kimliği");
            validateProbability(issue.frictionProbability, "Sürtünme olasılığı");
            validateProbability(issue.escapeProbability, "Kaçış olasılığı");
            validateProbability(issue.abandonProbability, "Terk olasılığı");
            validateProbability(issue.frictionProbabilityAfter, "İyileştirme sonrası sürtünme olasılığı");
        }
    }
}

std::vector<TaskAttempt> SimulatorAdapter::fetchAttempts(const DateTime& from, const DateTime& to) const
{
    if (!(from < to)) {
        throw DomainError("Simülasyon aralığı geçersiz: bitiş başlangıçtan sonra olmalı");
    }
    if (from.minuteOfDay() != 0) {
        throw DomainError("Simülasyon başlangıcı gece yarısı olmalı: " + from.toString());
    }

    // Her çağrıda tohumdan yeniden başla: aynı çağrı = aynı veri (tekrarlanabilirlik).
    std::mt19937 rng(settings_.seed);

    std::vector<TaskAttempt> attempts;
    for (DateTime day = from; day < to; day = day.plusMinutes(kMinutesPerDay)) {
        if (day.isoWeekday() > 5) {
            continue;   // Cumartesi (6) ve Pazar (7) çalışılmıyor
        }
        for (const SimulatedTaskProfile& profile : profiles_) {
            for (int i = 0; i < profile.attemptsPerDay; ++i) {
                attempts.push_back(simulateAttempt(profile, day, rng));
            }
        }
    }

    // Gerçek bir log gibi zaman sırasında olsun. std::sort elemanları TAŞIYARAK
    // yer değiştirir; TaskAttempt kopyalanamasa da taşınabildiği için sorun yok.
    std::sort(attempts.begin(), attempts.end(), [](const TaskAttempt& a, const TaskAttempt& b) {
        return a.startedAt() < b.startedAt();
    });
    return attempts;
}

TaskAttempt SimulatorAdapter::simulateAttempt(const SimulatedTaskProfile& profile, const DateTime& day,
                                              std::mt19937& rng) const
{
    const SimulationSettings& s = settings_;

    // Başlangıç: iş saatleri içinde, iş mesai bitmeden tamamlanabilecek bir an.
    const double earliest = s.workdayStartMinute;
    const double latest = std::max(earliest + 1.0, s.workdayEndMinute - profile.typicalMinutes);
    const DateTime start = day.plusMinutes(uniformReal(rng, earliest, latest));
    const std::string user = userCode(uniformInt(rng, 1, s.userCount));

    // Sorunsuz süre: normal dağılım; çok kısa uç değerleri kesiyoruz.
    std::normal_distribution<double> normal(profile.typicalMinutes, s.durationSpread * profile.typicalMinutes);
    const double base = std::max(0.4 * profile.typicalMinutes, normal(rng));

    // Aykırı: unutulmuş açık ekran.
    if (chance(rng, s.outlierProbability)) {
        return TaskAttempt(profile.moduleId, profile.taskType, user, start,
                           start.plusMinutes(uniformReal(rng, kOutlierMinMinutes, kOutlierMaxMinutes)),
                           TaskOutcome::SistemdeTamamlandi);
    }

    // Sürtünme: profildeki sorunlardan İLK tetiklenen (bir denemede en fazla bir sorun).
    for (const SimulatedIssueProfile& issue : profile.issues) {
        // İyileştirme uygulandıysa (önce/sonra demosu) o tarihten sonra düşük olasılık.
        const double probability = issue.improvedFrom.has_value() && !(start < *issue.improvedFrom)
                                       ? issue.frictionProbabilityAfter
                                       : issue.frictionProbability;
        if (!chance(rng, probability)) {
            continue;
        }

        const int retries = uniformInt(rng, 1, s.maxRetries);
        double retryMinutes = 0.0;
        for (int r = 0; r < retries; ++r) {
            retryMinutes += uniformReal(rng, s.minutesPerRetryMin, s.minutesPerRetryMax);
        }
        const double beforeFriction = base * kShareBeforeFriction;
        const DateTime frictionAt = start.plusMinutes(beforeFriction);

        // Demo varsayımı: %80'i soruna bağlı; kaçış da aynı soruna bağlanır.
        const std::optional<std::int64_t> issueId =
            chance(rng, s.classifiedShare) ? std::optional<std::int64_t>(issue.issueId) : std::nullopt;

        auto friction = std::make_unique<FrictionEvent>(
            frictionAt, DataSource::Otomatik, issue.kind, std::min(retries, 3), retries);
        friction->setIssueId(issueId);

        std::unique_ptr<WorkaroundEvent> workaround;
        double duration = 0.0;
        TaskOutcome outcome = TaskOutcome::SistemdeTamamlandi;

        if (chance(rng, issue.escapeProbability)) {
            const double excelMinutes = uniformReal(rng, s.excelMinutesMin, s.excelMinutesMax);
            workaround = std::make_unique<WorkaroundEvent>(
                frictionAt.plusMinutes(retryMinutes), DataSource::CalisanBildirimi, "Excel", excelMinutes);
            workaround->setIssueId(issueId);
            duration = beforeFriction + retryMinutes + excelMinutes;
            outcome = TaskOutcome::BaskaYoldaTamamlandi;
        } else if (chance(rng, issue.abandonProbability)) {
            duration = beforeFriction + retryMinutes;
            outcome = TaskOutcome::Terk;
        } else {
            duration = base + retryMinutes;
        }

        TaskAttempt attempt(profile.moduleId, profile.taskType, user, start,
                            start.plusMinutes(duration), outcome);
        attempt.addEvent(std::move(friction));
        if (workaround) {
            attempt.addEvent(std::move(workaround));
        }
        return attempt;
    }

    // Sürtünme yok: Küçük olasılıkla olaysız yavaşlık, yoksa normal deneme.
    double duration = base;
    if (chance(rng, s.silentSlownessProbability)) {
        duration *= uniformReal(rng, 1.4, 1.9);
    }
    return TaskAttempt(profile.moduleId, profile.taskType, user, start, start.plusMinutes(duration),
                       TaskOutcome::SistemdeTamamlandi);
}

} // namespace apppulse::infrastructure
