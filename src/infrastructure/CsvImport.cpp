#include "infrastructure/CsvImport.h"

#include "domain/DomainError.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

std::string trim(std::string_view text)
{
    const auto isSpace = [](char c) { return c == ' ' || c == '\t'; };
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && isSpace(text[begin])) {
        ++begin;
    }
    while (end > begin && isSpace(text[end - 1])) {
        --end;
    }
    return std::string(text.substr(begin, end - begin));
}

// Yalnızca ASCII harfler: Sütun adları ve kodlar ASCII (Türkçe harf beklenmez).
std::string upperAscii(std::string text)
{
    for (char& c : text) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return text;
}

std::string lowerAscii(std::string text)
{
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return text;
}

std::optional<int> parseInt(std::string_view text)
{
    int value = 0;
    const char* first = text.data();
    const char* last = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc() || ptr != last) {
        return std::nullopt;
    }
    return value;
}

bool allDigits(std::string_view text)
{
    return !text.empty() && std::all_of(text.begin(), text.end(), [](char c) { return c >= '0' && c <= '9'; });
}

std::optional<TaskOutcome> parseOutcome(const std::string& text)
{
    const std::string code = upperAscii(text);
    if (code == "SISTEMDE" || code == toString(TaskOutcome::SistemdeTamamlandi)) {
        return TaskOutcome::SistemdeTamamlandi;
    }
    if (code == "BASKA_YOLDA" || code == toString(TaskOutcome::BaskaYoldaTamamlandi)) {
        return TaskOutcome::BaskaYoldaTamamlandi;
    }
    if (code == toString(TaskOutcome::Terk)) {
        return TaskOutcome::Terk;
    }
    return std::nullopt;
}

std::optional<RootCause> parseCause(const std::string& text)
{
    const std::string code = upperAscii(text);
    for (RootCause cause : kAllRootCauses) {
        if (code == toString(cause)) {
            return cause;
        }
    }
    return std::nullopt;
}

// Başlık satırı -> sütun adı -> sıra. Zorunlu sütun eksikse ya da bilinmeyen sütun varsa hata.
struct Header {
    std::map<std::string, std::size_t> index;
    bool valid = true;
};

Header readHeader(const CsvRow& row, const std::vector<std::string>& required,
                  const std::vector<std::string>& optional, const std::string& file,
                  std::vector<ImportError>& errors)
{
    Header header;
    for (std::size_t i = 0; i < row.cells.size(); ++i) {
        const std::string name = lowerAscii(trim(row.cells[i]));
        if (name.empty()) {
            continue;   // sondaki boş sütun (Excel bazen ekler)
        }
        const bool known = std::find(required.begin(), required.end(), name) != required.end()
                        || std::find(optional.begin(), optional.end(), name) != optional.end();
        if (!known) {
            errors.push_back({file, row.line, "bilinmeyen sütun \"" + name + "\" (yazım yanlışı olabilir)"});
            header.valid = false;
        } else if (header.index.count(name) > 0) {
            errors.push_back({file, row.line, "\"" + name + "\" sütunu iki kez var"});
            header.valid = false;
        } else {
            header.index[name] = i;
        }
    }
    for (const std::string& name : required) {
        if (header.index.count(name) == 0) {
            errors.push_back({file, row.line, "zorunlu sütun eksik: \"" + name + "\""});
            header.valid = false;
        }
    }
    return header;
}

// Satırdaki bir hücre (sütun yoksa ya da satır kısaysa boş metin).
std::string cell(const CsvRow& row, const Header& header, const std::string& name)
{
    const auto found = header.index.find(name);
    if (found == header.index.end() || found->second >= row.cells.size()) {
        return {};
    }
    return trim(row.cells[found->second]);
}

const std::vector<std::string> kAttemptRequired = {"modul", "is_turu", "kullanici_kodu", "baslangic", "sonuc"};
const std::vector<std::string> kAttemptOptional = {"bitis", "is_buyuklugu", "sorunlar", "hata_tekrari",
                                                   "kacis_araci", "kacis_dk"};
const std::vector<std::string> kIssueRequired = {"modul", "sorun"};
const std::vector<std::string> kIssueOptional = {"kok_neden", "cozum_maliyeti", "giderilebilir_oran"};

void parseAttempts(std::string_view text, ImportData& data)
{
    const std::string file(kAttemptsFileName);
    const std::vector<CsvRow> rows = splitCsv(text);
    if (rows.empty()) {
        data.errors.push_back({file, 0, "dosya boş (başlık satırı yok)"});
        return;
    }
    const Header header = readHeader(rows.front(), kAttemptRequired, kAttemptOptional, file, data.errors);
    if (!header.valid) {
        return;   // sütunlar bilinmeden satırları denetlemek anlamsız hata yığını üretir
    }
    if (rows.size() == 1) {
        data.errors.push_back({file, 0, "hiç deneme satırı yok"});
        return;
    }
    for (std::size_t r = 1; r < rows.size(); ++r) {
        const CsvRow& row = rows[r];
        const std::size_t errorsBefore = data.errors.size();
        auto fail = [&](const std::string& message) { data.errors.push_back({file, row.line, message}); };

        ImportedAttempt attempt;
        attempt.line = row.line;
        attempt.module = cell(row, header, "modul");
        attempt.taskType = cell(row, header, "is_turu");
        attempt.userCode = cell(row, header, "kullanici_kodu");
        for (const auto& [value, name] : {std::pair{&attempt.module, "modul"}, std::pair{&attempt.taskType, "is_turu"},
                                          std::pair{&attempt.userCode, "kullanici_kodu"}}) {
            if (value->empty()) {
                fail(std::string("\"") + name + "\" boş");
            }
        }

        const std::string start = cell(row, header, "baslangic");
        if (const auto parsed = parseImportDate(start)) {
            attempt.startedAt = *parsed;
        } else {
            fail("başlangıç tarihi okunamadı: \"" + start + "\" (örn. 03.11.2026 09:15)");
        }
        const std::string end = cell(row, header, "bitis");
        if (!end.empty()) {
            if (const auto parsed = parseImportDate(end)) {
                attempt.endedAt = *parsed;
            } else {
                fail("bitiş tarihi okunamadı: \"" + end + "\"");
            }
        }
        if (attempt.endedAt && data.errors.size() == errorsBefore && *attempt.endedAt < attempt.startedAt) {
            fail("bitiş başlangıçtan önce");
        }

        const std::string outcome = cell(row, header, "sonuc");
        if (const auto parsed = parseOutcome(outcome)) {
            attempt.outcome = *parsed;
        } else {
            fail("sonuç tanınmadı: \"" + outcome + "\" (SISTEMDE, BASKA_YOLDA ya da TERK)");
        }
        if (!attempt.endedAt && attempt.outcome != TaskOutcome::Terk && data.errors.size() == errorsBefore) {
            fail("bitiş boş: yalnızca terk edilen (TERK) işlerde bitiş boş olabilir");
        }

        const std::string units = cell(row, header, "is_buyuklugu");
        if (!units.empty()) {
            const auto parsed = parseInt(units);
            if (!parsed || *parsed <= 0) {
                fail("iş büyüklüğü pozitif tam sayı olmalı: \"" + units + "\"");
            } else {
                attempt.workUnits = parsed;
            }
        }

        const std::string issues = cell(row, header, "sorunlar");
        std::stringstream parts(issues);
        for (std::string part; std::getline(parts, part, '|');) {
            const std::string title = trim(part);
            if (title.empty()) {
                fail("\"sorunlar\" içinde boş ad var (\"|\" fazla olabilir)");
            } else if (std::find(attempt.issues.begin(), attempt.issues.end(), title) == attempt.issues.end()) {
                attempt.issues.push_back(title);
            }
        }

        const std::string retries = cell(row, header, "hata_tekrari");
        if (!retries.empty()) {
            const auto parsed = parseInt(retries);
            if (!parsed || *parsed < 0) {
                fail("hata tekrarı 0 ya da pozitif tam sayı olmalı: \"" + retries + "\"");
            } else {
                attempt.retryCount = parsed;
            }
        }

        const std::string tool = cell(row, header, "kacis_araci");
        const std::string minutes = cell(row, header, "kacis_dk");
        if (tool.empty() != minutes.empty()) {
            fail("kaçış için araç ve dakika birlikte girilmeli (\"kacis_araci\" ve \"kacis_dk\")");
        } else if (!tool.empty()) {
            const auto parsed = parseTurkishNumber(minutes);
            if (!parsed || *parsed <= 0.0) {
                fail("kaçış dakikası pozitif sayı olmalı: \"" + minutes + "\"");
            } else {
                attempt.escapeTool = tool;
                attempt.escapeMinutes = parsed;
            }
        }

        if (data.errors.size() == errorsBefore) {
            data.attempts.push_back(std::move(attempt));
        }
    }
}

void parseIssues(std::string_view text, ImportData& data)
{
    const std::string file(kIssuesFileName);
    const std::vector<CsvRow> rows = splitCsv(text);
    if (rows.empty()) {
        return;   // boş sorun dosyası = sorun listesi yok (isteğe bağlı)
    }
    const Header header = readHeader(rows.front(), kIssueRequired, kIssueOptional, file, data.errors);
    if (!header.valid) {
        return;
    }
    std::set<std::pair<std::string, std::string>> seen;
    for (std::size_t r = 1; r < rows.size(); ++r) {
        const CsvRow& row = rows[r];
        const std::size_t errorsBefore = data.errors.size();
        auto fail = [&](const std::string& message) { data.errors.push_back({file, row.line, message}); };

        ImportedIssue issue;
        issue.line = row.line;
        issue.module = cell(row, header, "modul");
        issue.title = cell(row, header, "sorun");
        if (issue.module.empty()) {
            fail("\"modul\" boş");
        }
        if (issue.title.empty()) {
            fail("\"sorun\" boş");
        }
        if (!issue.module.empty() && !issue.title.empty() && !seen.insert({issue.module, issue.title}).second) {
            fail("aynı sorun iki kez var: " + issue.module + " / " + issue.title);
        }

        const std::string cause = cell(row, header, "kok_neden");
        if (!cause.empty()) {
            if (const auto parsed = parseCause(cause)) {
                issue.rootCause = *parsed;
            } else {
                fail("kök neden tanınmadı: \"" + cause
                     + "\" (TEKNIK_HATA, KULLANIM_ZORLUGU, EGITIM_EKSIGI ya da SUREC_UYUMSUZLUGU)");
            }
        }
        const std::string cost = cell(row, header, "cozum_maliyeti");
        if (!cost.empty()) {
            const auto parsed = parseTurkishNumber(cost);
            if (!parsed || *parsed < 0.0) {
                fail("çözüm maliyeti 0 ya da pozitif sayı olmalı: \"" + cost + "\"");
            } else {
                issue.solutionCost = *parsed;
            }
        }
        const std::string ratio = cell(row, header, "giderilebilir_oran");
        if (!ratio.empty()) {
            const auto parsed = parseTurkishNumber(ratio);
            if (!parsed || *parsed < 0.0 || *parsed > 1.0) {
                fail("giderilebilir oran 0 ile 1 arasında olmalı: \"" + ratio + "\" (örn. 0,6)");
            } else {
                issue.remediableRatio = *parsed;
            }
        }
        if (data.errors.size() == errorsBefore) {
            data.issues.push_back(std::move(issue));
        }
    }
}

std::optional<std::string> readFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

} // namespace (anonim)

std::string trimCell(std::string_view text)
{
    return trim(text);
}

std::map<std::string, std::size_t> columnIndex(const CsvRow& header)
{
    std::map<std::string, std::size_t> index;
    for (std::size_t i = 0; i < header.cells.size(); ++i) {
        const std::string name = lowerAscii(trim(header.cells[i]));
        if (!name.empty() && index.count(name) == 0) {
            index[name] = i;
        }
    }
    return index;
}

std::string cellAt(const CsvRow& row, const std::map<std::string, std::size_t>& index, const std::string& name)
{
    const auto found = index.find(name);
    if (found == index.end() || found->second >= row.cells.size()) {
        return {};
    }
    return trim(row.cells[found->second]);
}

std::string ImportError::toString() const
{
    return line > 0 ? file + ", satır " + std::to_string(line) + ": " + message : file + ": " + message;
}

std::vector<CsvRow> splitCsv(std::string_view text)
{
    if (text.substr(0, 3) == "\xEF\xBB\xBF") {
        text.remove_prefix(3);   // UTF-8 BOM (Excel "CSV UTF-8" böyle kaydeder)
    }
    std::vector<CsvRow> rows;
    CsvRow row;
    std::string current;
    bool inQuotes = false;
    int line = 1;
    row.line = 1;
    auto endRow = [&] {
        row.cells.push_back(std::move(current));
        current.clear();
        const bool blank = std::all_of(row.cells.begin(), row.cells.end(),
                                       [](const std::string& c) { return trim(c).empty(); });
        if (!blank) {
            rows.push_back(std::move(row));
        }
        row = CsvRow{};
    };
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < text.size() && text[i + 1] == '"') {
                    current += '"';   // "" = tırnağın kendisi
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                if (c == '\n') {
                    ++line;
                }
                current += c;
            }
            continue;
        }
        if (c == '"') {
            inQuotes = true;
        } else if (c == ';') {
            row.cells.push_back(std::move(current));
            current.clear();
        } else if (c == '\n') {
            endRow();
            ++line;
            row.line = line;
        } else if (c != '\r') {
            current += c;
        }
    }
    if (!current.empty() || !row.cells.empty()) {
        endRow();   // son satırda satır sonu olmayabilir
    }
    return rows;
}

std::optional<double> parseTurkishNumber(std::string_view input)
{
    std::string text = trim(input);
    if (text.empty()) {
        return std::nullopt;
    }
    if (text.find(',') != std::string::npos) {
        // Virgül varsa ondalıktır; noktalar binlik ayracı ("1.250,5").
        text.erase(std::remove(text.begin(), text.end(), '.'), text.end());
        std::replace(text.begin(), text.end(), ',', '.');
    } else {
        // Yalnızca nokta: Her noktadan sonra tam 3 rakam varsa binlik ("40.000", "2.500.000");
        // aksi hâlde ondalık ("2.5"). Not: "1.250" binlik sayılır (Türkçe yazım).
        std::vector<std::string> groups;
        std::stringstream parts(text);
        for (std::string part; std::getline(parts, part, '.');) {
            groups.push_back(part);
        }
        const bool thousands = groups.size() > 1
            && std::all_of(groups.begin() + 1, groups.end(), [](const std::string& g) { return g.size() == 3; })
            && allDigits(groups.front().empty() || groups.front()[0] != '-' ? groups.front() : groups.front().substr(1));
        if (thousands) {
            text.erase(std::remove(text.begin(), text.end(), '.'), text.end());
        }
    }
    double value = 0.0;
    const char* first = text.data();
    const char* last = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(first, last, value);
    if (ec != std::errc() || ptr != last) {
        return std::nullopt;
    }
    return value;
}

std::optional<DateTime> parseImportDate(std::string_view input)
{
    const std::string text = trim(input);
    // Tarih ve saat kısmını ayır: "03.11.2026 09:15" / "2026-11-03T09:15" / "2026-11-03 09:15".
    const std::size_t split = text.find_first_of(" T");
    if (split == std::string::npos) {
        return std::nullopt;   // saat zorunlu: sürenin ölçülmesi gerekir
    }
    const std::string datePart = text.substr(0, split);
    const std::string timePart = trim(std::string_view(text).substr(split + 1));

    int year = 0;
    int month = 0;
    int day = 0;
    auto three = [](const std::string& s, char sep) {
        std::vector<std::string> out;
        std::stringstream parts(s);
        for (std::string part; std::getline(parts, part, sep);) {
            out.push_back(part);
        }
        return out;
    };
    if (datePart.find('.') != std::string::npos) {
        const auto p = three(datePart, '.');   // gg.aa.yyyy
        if (p.size() != 3 || !allDigits(p[0]) || !allDigits(p[1]) || p[2].size() != 4 || !allDigits(p[2])) {
            return std::nullopt;
        }
        day = *parseInt(p[0]);
        month = *parseInt(p[1]);
        year = *parseInt(p[2]);
    } else {
        const auto p = three(datePart, '-');   // yyyy-aa-gg
        if (p.size() != 3 || p[0].size() != 4 || !allDigits(p[0]) || !allDigits(p[1]) || !allDigits(p[2])) {
            return std::nullopt;
        }
        year = *parseInt(p[0]);
        month = *parseInt(p[1]);
        day = *parseInt(p[2]);
    }
    const auto t = three(timePart, ':');   // ss:dd[:ss]
    if (t.size() < 2 || t.size() > 3 || !std::all_of(t.begin(), t.end(), [](const std::string& s) { return allDigits(s); })) {
        return std::nullopt;
    }
    try {
        return DateTime(year, month, day, *parseInt(t[0]), *parseInt(t[1]), t.size() == 3 ? *parseInt(t[2]) : 0);
    } catch (const DomainError&) {
        return std::nullopt;   // 31.02.2026 gibi geçersiz tarih
    }
}

void parseIssueList(std::string_view issuesCsv, ImportData& data)
{
    parseIssues(issuesCsv, data);
}

ImportData parseImport(std::string_view attemptsCsv, std::optional<std::string_view> issuesCsv)
{
    ImportData data;
    parseAttempts(attemptsCsv, data);
    if (issuesCsv.has_value()) {
        parseIssues(*issuesCsv, data);
    }
    return data;
}

ImportData readImportFolder(const std::filesystem::path& folder)
{
    const std::optional<std::string> attempts = readFile(folder / kAttemptsFileName);
    if (!attempts.has_value()) {
        ImportData data;
        data.errors.push_back({std::string(kAttemptsFileName), 0, "dosya bulunamadı ya da okunamadı (klasörde olmalı)"});
        return data;
    }
    const std::optional<std::string> issues = readFile(folder / kIssuesFileName);   // yoksa sorun listesi yok
    return issues ? parseImport(*attempts, std::string_view(*issues)) : parseImport(*attempts, std::nullopt);
}

} // namespace apppulse::infrastructure
