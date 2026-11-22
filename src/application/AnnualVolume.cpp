#include "application/AnnualVolume.h"

#include "domain/DomainError.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

constexpr double kMinutesPerDay = 24.0 * 60.0;

double daysBetween(const DateTime& from, const DateTime& to)
{
    return from.minutesUntil(to) / kMinutesPerDay;
}

// Verinin ilk günü 00:00 (ilk deneme 08:37'de başladıysa o gün yine tam gün sayılır).
DateTime startOfDay(const DateTime& value)
{
    return DateTime::parse(value.toString().substr(0, 10) + "T00:00:00");
}

} // namespace (anonim)

double AnnualVolume::factor() const
{
    if (source == VolumeSource::PeriodOnly || periodAttempts == 0) {
        return periodDays > 0.0 ? kDaysPerYear / periodDays : 0.0;
    }
    return annualAttempts / static_cast<double>(periodAttempts);
}

AnnualVolume estimateAnnualVolume(const std::vector<TaskAttempt>& all, const DateTime& periodStart,
                                  const DateTime& periodEnd, const AnnualizationInput& input)
{
    AnnualVolume volume;
    volume.periodDays = daysBetween(periodStart, periodEnd);
    for (const TaskAttempt& attempt : all) {
        if (periodStart <= attempt.startedAt() && attempt.startedAt() < periodEnd) {
            ++volume.periodAttempts;
        }
    }
    if (volume.periodAttempts == 0) {
        return volume;   // PeriodOnly: kayıp 0, çarpanın önemi yok
    }

    // a) Elle girilen hacim her şeyden önce gelir: şirket kendi yılını bizden iyi bilir.
    if (input.manualAnnualAttempts.has_value() && *input.manualAnnualAttempts > 0.0) {
        volume.source = VolumeSource::Manual;
        volume.annualAttempts = *input.manualAnnualAttempts;
        return volume;
    }

    // Geçmiş: historyEnd'den önce başlayan denemeler (dönem dahil).
    const DateTime historyEnd = input.historyEnd.value_or(periodEnd);
    std::optional<DateTime> firstStart;
    for (const TaskAttempt& attempt : all) {
        if (attempt.startedAt() < historyEnd && (!firstStart || attempt.startedAt() < *firstStart)) {
            firstStart = attempt.startedAt();
        }
    }
    // Geçmiş en geç dönemin başında başlar: Dönemin işsiz günleri de gözlenmiştir (o günlerde iş
    // olmaması da bilgidir). Yoksa ayın 18'inde başlayan veri 13 günü 30 güne kıyaslayıp yılı şişirirdi.
    const DateTime firstDay = startOfDay(*firstStart);   // dönemde deneme var -> boş olamaz
    const DateTime dataStart = firstDay < periodStart ? firstDay : periodStart;
    const double availableDays = daysBetween(dataStart, historyEnd);

    if (availableDays >= kDaysPerYear) {
        // b) Son 365 gün: tam bir yıl, mevsimler kendiliğinden içinde.
        const DateTime yearStart = historyEnd.plusMinutes(-kDaysPerYear * kMinutesPerDay);
        int count = 0;
        for (const TaskAttempt& attempt : all) {
            if (yearStart <= attempt.startedAt() && attempt.startedAt() < historyEnd) {
                ++count;
            }
        }
        volume.source = VolumeSource::FullYearHistory;
        volume.annualAttempts = count;
        volume.historyDays = kDaysPerYear;
        return volume;
    }

    // c) Bir yıldan kısa: eldeki geçmişin ortalaması × 365.
    int historyCount = 0;
    int outsidePeriodCount = 0;
    for (const TaskAttempt& attempt : all) {
        if (attempt.startedAt() < historyEnd) {
            ++historyCount;
            if (attempt.startedAt() < periodStart || periodEnd <= attempt.startedAt()) {
                ++outsidePeriodCount;
            }
        }
    }
    volume.source = VolumeSource::PartialHistory;
    volume.historyDays = availableDays;
    volume.annualAttempts = historyCount / availableDays * kDaysPerYear;

    // Karar 4: Dönem, kendisi dışındaki geçmişe göre tipik mi? (Dönemi kıyasa katmak farkı sulandırırdı.)
    const double outsideDays = availableDays - volume.periodDays;
    if (outsideDays >= 1.0 && outsidePeriodCount > 0) {
        const double periodDaily = volume.periodAttempts / volume.periodDays;
        const double outsideDaily = outsidePeriodCount / outsideDays;
        volume.intensityRatio = periodDaily / outsideDaily;
        volume.seasonalityWarning = *volume.intensityRatio > 1.0 + kSeasonalityTolerance
                                 || *volume.intensityRatio < 1.0 - kSeasonalityTolerance;
    }
    return volume;
}

void updateModuleAnnualVolume(IStructureRepository& structure, std::int64_t moduleId,
                              std::optional<double> annualAttempts)
{
    std::optional<Module> module = structure.findModule(moduleId);
    if (!module.has_value()) {
        throw DomainError("Modül bulunamadı (id: " + std::to_string(moduleId) + ")");
    }
    module->setAnnualAttemptVolume(annualAttempts);   // domain kuralı: > 0 (değilse DomainError)
    structure.save(*module);                          // id dolu -> güncelleme
}

} // namespace apppulse::application
