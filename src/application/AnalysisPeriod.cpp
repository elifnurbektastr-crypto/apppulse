#include "application/AnalysisPeriod.h"

#include "domain/DomainError.h"

#include <string>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

constexpr double kMinutesPerDay = 24.0 * 60.0;

struct YearMonth {
    int year;
    int month;
};

// "2026-11-03T09:15:00" -> 2026, 11 (DateTime'ın kendi metin biçiminden).
YearMonth yearMonthOf(const DateTime& value)
{
    const std::string iso = value.toString();
    return {std::stoi(iso.substr(0, 4)), std::stoi(iso.substr(5, 2))};
}

DateTime monthStart(YearMonth ym)
{
    return DateTime(ym.year, ym.month, 1);
}

YearMonth nextMonth(YearMonth ym)
{
    return ym.month == 12 ? YearMonth{ym.year + 1, 1} : YearMonth{ym.year, ym.month + 1};
}

YearMonth previousMonth(YearMonth ym)
{
    return ym.month == 1 ? YearMonth{ym.year - 1, 12} : YearMonth{ym.year, ym.month - 1};
}

DateTime startOfDay(const DateTime& value)
{
    return DateTime::parse(value.toString().substr(0, 10) + "T00:00:00");
}

} // namespace (anonim)

AnalysisPeriod chooseAnalysisPeriod(const DateTime& firstStart, const DateTime& lastStart)
{
    if (lastStart < firstStart) {
        throw DomainError("Dönem seçilemedi: son deneme ilk denemeden önce");
    }
    const DateTime dataStart = startOfDay(firstStart);
    const DateTime dataEnd = startOfDay(lastStart).plusMinutes(kMinutesPerDay);   // son günün ertesi, hariç
    const double tolerance = kMonthEdgeToleranceDays * kMinutesPerDay;

    // Aday: son denemenin ayı. Verinin sonu o ayın bitişine en çok 3 gün uzaksa tam sayılır;
    // değilse bir önceki ay (o ay zaten verinin içinde bitmiştir).
    YearMonth candidate = yearMonthOf(lastStart);
    const DateTime candidateEnd = monthStart(nextMonth(candidate));
    if (dataEnd.minutesUntil(candidateEnd) > tolerance) {
        candidate = previousMonth(candidate);
    }
    const DateTime start = monthStart(candidate);
    const DateTime end = monthStart(nextMonth(candidate));
    // Ayın başı da veride olmalı (en çok 3 gün geç başlayabilir).
    if (start.minutesUntil(dataStart) <= tolerance && !(dataEnd.minutesUntil(end) > tolerance)) {
        return {start, end, true};
    }
    return {dataStart, dataEnd, false};
}

std::vector<AnalysisPeriod> monthsInData(const DateTime& firstStart, const DateTime& lastStart)
{
    if (lastStart < firstStart) {
        throw DomainError("Aylar listelenemedi: son deneme ilk denemeden önce");
    }
    const DateTime dataStart = startOfDay(firstStart);
    const DateTime dataEnd = startOfDay(lastStart).plusMinutes(kMinutesPerDay);
    const double tolerance = kMonthEdgeToleranceDays * kMinutesPerDay;
    std::vector<AnalysisPeriod> months;
    const YearMonth last = yearMonthOf(lastStart);
    for (YearMonth ym = yearMonthOf(firstStart);; ym = nextMonth(ym)) {
        AnalysisPeriod period;
        period.start = monthStart(ym);
        period.end = monthStart(nextMonth(ym));
        period.fullMonth = period.start.minutesUntil(dataStart) <= tolerance
                        && dataEnd.minutesUntil(period.end) <= tolerance;
        months.push_back(period);
        if (ym.year == last.year && ym.month == last.month) {
            break;
        }
    }
    return months;
}

} // namespace apppulse::application
