#include "application/CsvReport.h"

#include "application/DisplayNames.h"

#include <charconv>
#include <cmath>

namespace apppulse::application {

using namespace apppulse::domain;

namespace {

// "2026-11-30T00:00:00" -> "30.11.2026"
std::string dottedDate(const DateTime& value)
{
    const std::string iso = value.toString();
    return iso.substr(8, 2) + '.' + iso.substr(5, 2) + '.' + iso.substr(0, 4);
}

// Dönem sonu hariç: son günü bulmak için bir dakika geri git.
DateTime lastDay(const DateTime& exclusiveEnd)
{
    return exclusiveEnd.plusMinutes(-1.0);
}

std::vector<std::string> keyValue(const std::string& key, const std::string& value)
{
    return {csvText(key), csvText(value)};
}

std::vector<std::string> keyNumber(const std::string& key, double value)
{
    return {csvText(key), csvNumber(value)};
}

} // namespace (anonim)

std::string csvText(std::string_view text)
{
    std::string value(text);
    // Excel bu karakterlerle başlayan hücreyi formül sayabilir ("=HYPERLINK(...)" gibi).
    // Başına ' konunca düz metin olarak gösterilir. (OWASP "CSV Injection" önerisi.)
    if (!value.empty()) {
        const char first = value.front();
        if (first == '=' || first == '+' || first == '-' || first == '@' || first == '\t' || first == '\r') {
            value.insert(value.begin(), '\'');
        }
    }
    // Ayraç, tırnak ya da satır sonu içeren hücre tırnak içine alınır; içteki tırnak ikilenir.
    const bool needsQuotes = value.find_first_of(";\"\r\n") != std::string::npos;
    if (!needsQuotes) {
        return value;
    }
    std::string quoted = "\"";
    for (char c : value) {
        if (c == '"') {
            quoted += '"';
        }
        quoted += c;
    }
    quoted += '"';
    return quoted;
}

std::string csvNumber(double value, int decimals)
{
    if (!std::isfinite(value)) {
        return {};
    }
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed, decimals);
    std::string text(buffer, result.ptr);
    // Yuvarlama sonucu "-0,00" çıkabilir (ör. -0.001): eksi işareti yanıltıcı, kaldırılır.
    if (text.front() == '-' && text.find_first_not_of("-0.") == std::string::npos) {
        text.erase(text.begin());
    }
    for (char& c : text) {
        if (c == '.') {
            c = ',';   // Türkçe ondalık ayracı
        }
    }
    return text;
}

std::string csvRow(const std::vector<std::string>& cells)
{
    std::string row;
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (i > 0) {
            row += kCsvSeparator;
        }
        row += cells[i];
    }
    row += kCsvLineEnd;
    return row;
}

std::string buildPriorityCsv(const DashboardData& data, const CsvReportContext& context)
{
    std::string out(kUtf8Bom);

    // --- Bilgi bloğu (karar 3) ---
    out += csvRow({csvText("AppPulse — Öncelik listesi")});
    if (context.simulated) {
        out += csvRow(keyValue("Veri", "SİMÜLE VERİ — gerçek bir şirkete ait değildir"));
    }
    out += csvRow(keyValue("Kurum", context.organizationName));
    out += csvRow(keyValue("Uygulama", context.applicationName));
    out += csvRow(keyValue("Kaynak", context.sourceName));
    out += csvRow(keyValue("Dönem", dottedDate(context.periodStart) + " – " + dottedDate(lastDay(context.periodEnd))));
    out += csvRow(keyValue("Modül", context.moduleFilter));
    out += csvRow(keyValue("Sıralama", context.sortOrder));
    out += csvRow(keyNumber("Saatlik maliyet (TL)", context.assumptions.hourlyCost()));
    out += csvRow(keyNumber("Yavaşlık eşiği (×)", context.assumptions.slownessThreshold()));
    out += csvRow(keyNumber("Güven payı (senaryo, ±)", context.assumptions.confidenceDelta()));
    for (DataSource source : kAllDataSources) {
        out += csvRow(keyNumber("Güven katsayısı: " + dataSourceName(source),
                                context.assumptions.confidenceWeight(source)));
    }
    out += csvRow(keyValue("Not", "Tutarlar yıllık ve güven ağırlıklıdır; net fayda = yıllık kayıp × oran − maliyet."));
    out += kCsvLineEnd;   // boş satır: bilgi bloğu ile tabloyu ayırır

    // --- Tablo ---
    out += csvRow({csvText("Sıra"), csvText("Durum"), csvText("Modül"), csvText("Sorun"), csvText("Kök neden"),
                   csvText("Önerilen aksiyon"), csvText("Sorumlu"), csvText("Yıllık kayıp (TL)"),
                   csvText("Giderilebilir oran"), csvText("Yıllık tasarruf (TL)"), csvText("Çözüm maliyeti (TL)"),
                   csvText("Net fayda (TL)"), csvText("Net fayda kötümser (TL)"), csvText("Net fayda iyimser (TL)"),
                   csvText("Sağlamlık"), csvText("Geri ödeme (ay)"), csvText("Geri ödeme durumu"),
                   csvText("Uyarı")});
    int rank = 0;
    for (const DashboardRow& row : data.priorities) {
        const ImprovementRecommendation& item = row.item;
        ++rank;
        // Geri ödeme: sayı sütunu Excel'de hesaplanabilsin; hiç geri ödenmiyorsa boş (karar 4).
        std::string paybackMonths;
        if (item.payback.kind == PaybackKind::Immediate) {
            paybackMonths = csvNumber(0.0, 1);
        } else if (item.payback.kind != PaybackKind::Never) {
            paybackMonths = csvNumber(item.payback.months, 1);
        }
        out += csvRow({
            csvNumber(rank, 0),
            csvText(item.recommended ? "Önerilir" : "Önerilmez"),
            csvText(row.moduleName),
            csvText(item.title),
            csvText(rootCauseName(item.rootCause)),
            csvText(item.action.title),
            csvText(item.action.owner),
            csvNumber(item.annualizedWeightedLossTl),
            csvNumber(item.remediableRatio),
            csvNumber(item.expectedAnnualSavingsTl),
            csvNumber(item.solutionCostTl),
            csvNumber(row.netBenefitTl.expected),
            csvNumber(row.netBenefitTl.pessimistic),
            csvNumber(row.netBenefitTl.optimistic),
            csvText(robustnessLabel(row.robustness)),
            paybackMonths,
            csvText(paybackKindName(item.payback.kind)),
            csvText(item.solutionCostMissing ? "Maliyet girilmemiş olabilir" : ""),
        });
    }
    return out;
}

std::string suggestedCsvFileName(const DateTime& periodStart, const DateTime& periodEnd)
{
    return "apppulse_oncelik_" + periodStart.toString().substr(0, 10) + "_"
         + lastDay(periodEnd).toString().substr(0, 10) + ".csv";
}

} // namespace apppulse::application
