#include "infrastructure/ActivityRules.h"

#include <array>
#include <utility>

namespace apppulse::infrastructure {

namespace {

const std::string kFile(kRulesFileName);

std::optional<RuleKind> parseKind(const std::string& text)
{
    std::string code;
    for (const char c : text) {
        code += (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
    }
    if (code == "EKRAN") {
        return RuleKind::Screen;
    }
    if (code == "HATA") {
        return RuleKind::Error;
    }
    if (code == "KACIS") {
        return RuleKind::Escape;
    }
    return std::nullopt;
}

} // namespace (anonim)

std::string foldForMatch(std::string_view text)
{
    // UTF-8 Türkçe harfler (2 bayt) -> küçük karşılığı. İ, I ve ı hepsi "i" olur: Başlıklar
    // "MAL KABUL", "Mal Kabul", "Malı" gibi farklı yazılabilir; eşleme yazıma takılmasın.
    static const std::array<std::pair<std::string_view, std::string_view>, 7> kTurkish = {{
        {"\xC4\xB0", "i"},          // İ
        {"\xC4\xB1", "i"},          // ı
        {"\xC3\x87", "\xC3\xA7"},   // Ç -> ç
        {"\xC4\x9E", "\xC4\x9F"},   // Ğ -> ğ
        {"\xC3\x96", "\xC3\xB6"},   // Ö -> ö
        {"\xC5\x9E", "\xC5\x9F"},   // Ş -> ş
        {"\xC3\x9C", "\xC3\xBC"},   // Ü -> ü
    }};
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size();) {
        bool replaced = false;
        for (const auto& [from, to] : kTurkish) {
            if (text.substr(i, from.size()) == from) {
                out += to;
                i += from.size();
                replaced = true;
                break;
            }
        }
        if (replaced) {
            continue;
        }
        const char c = text[i];
        out += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
        ++i;
    }
    return out;
}

ActivityRules parseActivityRules(std::string_view csv)
{
    ActivityRules result;
    const std::vector<CsvRow> rows = splitCsv(csv);
    if (rows.empty()) {
        result.errors.push_back({kFile, 0, "dosya boş (başlık satırı yok)"});
        return result;
    }
    const auto index = columnIndex(rows.front());
    for (const char* required : {"tur", "uygulama"}) {
        if (index.count(required) == 0) {
            result.errors.push_back({kFile, rows.front().line, std::string("zorunlu sütun eksik: \"") + required + "\""});
        }
    }
    if (!result.errors.empty()) {
        return result;
    }
    for (std::size_t r = 1; r < rows.size(); ++r) {
        const CsvRow& row = rows[r];
        const std::size_t before = result.errors.size();
        auto fail = [&](const std::string& message) { result.errors.push_back({kFile, row.line, message}); };

        ActivityRule rule;
        rule.line = row.line;
        const std::string kind = cellAt(row, index, "tur");
        if (const auto parsed = parseKind(kind)) {
            rule.kind = *parsed;
        } else {
            fail("tür tanınmadı: \"" + kind + "\" (EKRAN, HATA ya da KACIS)");
        }
        rule.application = cellAt(row, index, "uygulama");
        rule.titleContains = cellAt(row, index, "baslik_icerir");
        rule.module = cellAt(row, index, "modul");
        rule.taskType = cellAt(row, index, "is_turu");
        rule.name = cellAt(row, index, "ad");
        if (rule.application.empty()) {
            fail("\"uygulama\" boş (ör. erp.exe)");
        }
        if (result.errors.size() == before && rule.kind == RuleKind::Screen
            && (rule.module.empty() || rule.taskType.empty())) {
            fail("EKRAN kuralında \"modul\" ve \"is_turu\" dolu olmalı");
        }
        if (result.errors.size() == before && rule.kind == RuleKind::Escape && rule.name.empty()) {
            fail("KACIS kuralında \"ad\" (araç adı, ör. Excel) dolu olmalı");
        }
        if (result.errors.size() == before) {
            result.rules.push_back(std::move(rule));
        }
    }
    if (result.ok() && result.rules.empty()) {
        result.errors.push_back({kFile, 0, "hiç kural yok"});
    }
    return result;
}

std::optional<ActivityRule> matchWindow(const ActivityRules& rules, std::string_view application,
                                        std::string_view title)
{
    const std::string app = foldForMatch(application);
    const std::string foldedTitle = foldForMatch(title);
    for (const ActivityRule& rule : rules.rules) {
        if (foldForMatch(rule.application) != app) {
            continue;
        }
        if (!rule.titleContains.empty() && foldedTitle.find(foldForMatch(rule.titleContains)) == std::string::npos) {
            continue;
        }
        return rule;
    }
    return std::nullopt;
}

} // namespace apppulse::infrastructure
