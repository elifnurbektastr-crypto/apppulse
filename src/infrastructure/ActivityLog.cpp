#include "infrastructure/ActivityLog.h"

#include <algorithm>
#include <map>
#include <optional>
#include <utility>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

const std::string kFile(kActivityLogFileName);

std::optional<ActivityKind> parseKind(const std::string& text)
{
    std::string code;
    for (const char c : text) {
        code += (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
    }
    static const std::map<std::string, ActivityKind> kKinds = {
        {"EKRAN", ActivityKind::Screen}, {"HATA", ActivityKind::Error},  {"KACIS", ActivityKind::Escape},
        {"BOSTA", ActivityKind::Idle},   {"AKTIF", ActivityKind::Active}, {"DIGER", ActivityKind::Other},
    };
    const auto found = kKinds.find(code);
    return found == kKinds.end() ? std::nullopt : std::optional<ActivityKind>(found->second);
}

double minutesBetween(const DateTime& from, const DateTime& to)
{
    return std::max(0.0, from.minutesUntil(to));
}

// Tek bir kişinin (kodun) zaman çizelgesi üzerinde açık olan iş ve o anki durum.
class Timeline {
public:
    explicit Timeline(std::vector<ImportedAttempt>& out)
        : out_(out)
    {
    }

    void handle(const ActivityEvent& e)
    {
        expireLongAbsence(e.at);
        switch (e.kind) {
        case ActivityKind::Screen: onScreen(e); break;
        case ActivityKind::Error:  onError(e); break;
        case ActivityKind::Escape: onEscape(e); break;
        case ActivityKind::Idle:   onIdle(e.at); break;
        case ActivityKind::Active: onActive(e.at); break;
        case ActivityKind::Other:  onOther(e.at); break;
        }
    }

    // Günlüğün sonu: açık iş, son bilinen ana kadar sayılır.
    void finish(const DateTime& lastAt)
    {
        expireLongAbsence(lastAt);
        if (open_) {
            close(lastAt);
        }
    }

private:
    enum class Mode { OnScreen, Away, InEscape, Idle };

    struct Open {
        ImportedAttempt attempt;
        double activeMinutes = 0.0;
        double escapeMinutes = 0.0;
        std::string escapeTool;
        std::map<std::string, int> hits;   // sorun -> hata penceresi sayısı
        int unnamedHits = 0;
        bool endedInEscape = false;        // son durum: kaçış aracından ekrana dönülmedi
    };

    void open(const ActivityEvent& e)
    {
        Open o;
        o.attempt.line = e.line;
        o.attempt.module = e.module;
        o.attempt.taskType = e.taskType;
        o.attempt.userCode = e.userCode;
        o.attempt.startedAt = e.at;
        open_ = std::move(o);
        mode_ = Mode::OnScreen;
        since_ = e.at;
    }

    // O anki parçanın süresini işe yazar (ekranda -> etkin, kaçışta -> kaçış).
    void settle(const DateTime& at)
    {
        if (!open_) {
            return;
        }
        if (mode_ == Mode::OnScreen) {
            open_->activeMinutes += minutesBetween(since_, at);
        } else if (mode_ == Mode::InEscape) {
            open_->escapeMinutes += minutesBetween(since_, at);
        }
        since_ = at;
    }

    void close(const DateTime& at)
    {
        settle(at);
        if (mode_ == Mode::InEscape) {
            open_->endedInEscape = true;
        }
        Open& o = *open_;
        const double minutes = o.activeMinutes + o.escapeMinutes;
        if (minutes * 60.0 >= kMinimumAttemptSeconds) {
            o.attempt.endedAt = o.attempt.startedAt.plusMinutes(minutes);
            o.attempt.outcome = o.endedInEscape && o.escapeMinutes > 0.0 ? TaskOutcome::BaskaYoldaTamamlandi
                                                                          : TaskOutcome::SistemdeTamamlandi;
            if (o.escapeMinutes > 0.0) {
                o.attempt.escapeTool = o.escapeTool;
                o.attempt.escapeMinutes = o.escapeMinutes;
            }
            if (!o.attempt.issues.empty()) {
                o.attempt.retryCount = o.hits[o.attempt.issues.front()];
            } else if (o.unnamedHits > 0) {
                o.attempt.retryCount = o.unnamedHits;   // sorunu belirsiz hata (sınıflandırılmamış)
            }
            out_.push_back(std::move(o.attempt));
        }
        open_.reset();
    }

    // Ekrandan 5 dk'dan uzun uzak kalındıysa iş, ayrıldığı anda bitmiştir; kaçış aracında 60 dk'dan
    // uzun kalındıysa kaçış bu işle ilgisizdir: iş kaçışa geçtiği anda (kaçış sayılmadan) biter.
    void expireLongAbsence(const DateTime& now)
    {
        if (!open_) {
            return;
        }
        if (mode_ == Mode::Away && minutesBetween(since_, now) > kAwayEndsAttemptMinutes) {
            close(since_);
        } else if (mode_ == Mode::InEscape && minutesBetween(since_, now) > kEscapeMaxMinutes) {
            mode_ = Mode::Away;   // kaçış süresi sayılmasın
            open_->endedInEscape = false;
            close(since_);
        }
    }

    void onScreen(const ActivityEvent& e)
    {
        if (open_ && open_->attempt.module == e.module && open_->attempt.taskType == e.taskType) {
            settle(e.at);   // kaçıştan dönüldüyse kaçış dakikası yazılır; uzakta/boşta geçen sayılmaz
            open_->endedInEscape = false;
            mode_ = Mode::OnScreen;
            since_ = e.at;
            return;
        }
        if (open_) {
            close(e.at);   // başka bir ekrana geçildi: iş burada biter
        }
        open(e);
    }

    void onError(const ActivityEvent& e)
    {
        if (!open_ || mode_ == Mode::InEscape) {
            return;   // işe ait değil (iş yokken ya da kaçış aracındayken)
        }
        if (e.name.empty()) {
            ++open_->unnamedHits;
            return;
        }
        if (open_->hits[e.name]++ == 0) {
            open_->attempt.issues.push_back(e.name);   // ilk görülme sırası
        }
    }

    void onEscape(const ActivityEvent& e)
    {
        if (!open_) {
            return;   // iş yokken açılan Excel bu işin kaçışı değil
        }
        settle(e.at);
        if (open_->escapeTool.empty()) {
            open_->escapeTool = e.name;
        }
        mode_ = Mode::InEscape;
        since_ = e.at;
    }

    void onIdle(const DateTime& at)
    {
        if (!open_ || mode_ == Mode::Away || mode_ == Mode::Idle) {
            return;
        }
        settle(at);
        modeBeforeIdle_ = mode_;
        mode_ = Mode::Idle;
        since_ = at;
    }

    void onActive(const DateTime& at)
    {
        if (!open_ || mode_ != Mode::Idle) {
            return;
        }
        mode_ = modeBeforeIdle_;   // boşta geçen süre sayılmaz
        since_ = at;
    }

    void onOther(const DateTime& at)
    {
        if (!open_ || mode_ == Mode::Away) {
            return;
        }
        settle(at);
        if (mode_ == Mode::InEscape) {
            open_->endedInEscape = true;   // kaçış aracından ekrana dönmeden ayrıldı
        }
        mode_ = Mode::Away;
        since_ = at;
    }

    std::vector<ImportedAttempt>& out_;
    std::optional<Open> open_;
    Mode mode_ = Mode::Away;
    Mode modeBeforeIdle_ = Mode::OnScreen;
    DateTime since_ = DateTime(2000, 1, 1);
};

} // namespace (anonim)

ActivityLog parseActivityLog(std::string_view csv)
{
    ActivityLog log;
    const std::vector<CsvRow> rows = splitCsv(csv);
    if (rows.empty()) {
        log.errors.push_back({kFile, 0, "dosya boş (başlık satırı yok)"});
        return log;
    }
    const auto index = columnIndex(rows.front());
    for (const char* required : {"zaman", "kod", "olay"}) {
        if (index.count(required) == 0) {
            log.errors.push_back({kFile, rows.front().line, std::string("zorunlu sütun eksik: \"") + required + "\""});
        }
    }
    if (!log.errors.empty()) {
        return log;
    }
    for (std::size_t r = 1; r < rows.size(); ++r) {
        const CsvRow& row = rows[r];
        const std::size_t before = log.errors.size();
        auto fail = [&](const std::string& message) { log.errors.push_back({kFile, row.line, message}); };

        ActivityEvent e;
        e.line = row.line;
        const std::string at = cellAt(row, index, "zaman");
        if (const auto parsed = parseImportDate(at)) {
            e.at = *parsed;
        } else {
            fail("zaman okunamadı: \"" + at + "\" (ör. 03.11.2026 09:15:00)");
        }
        e.userCode = cellAt(row, index, "kod");
        if (e.userCode.empty()) {
            fail("\"kod\" boş (anonim kod)");
        }
        const std::string kind = cellAt(row, index, "olay");
        if (const auto parsed = parseKind(kind)) {
            e.kind = *parsed;
        } else {
            fail("olay tanınmadı: \"" + kind + "\" (EKRAN, HATA, KACIS, BOSTA, AKTIF ya da DIGER)");
        }
        e.module = cellAt(row, index, "modul");
        e.taskType = cellAt(row, index, "is_turu");
        e.name = cellAt(row, index, "ad");
        if (log.errors.size() == before && e.kind == ActivityKind::Screen && (e.module.empty() || e.taskType.empty())) {
            fail("EKRAN olayında \"modul\" ve \"is_turu\" dolu olmalı");
        }
        if (log.errors.size() == before && e.kind == ActivityKind::Escape && e.name.empty()) {
            fail("KACIS olayında \"ad\" (araç adı) dolu olmalı");
        }
        if (log.errors.size() == before) {
            log.events.push_back(std::move(e));
        }
    }
    if (log.ok() && log.events.empty()) {
        log.errors.push_back({kFile, 0, "hiç olay yok"});
    }
    return log;
}

ImportData convertActivityLog(const std::vector<ActivityEvent>& events)
{
    // Kod -> o kişinin olayları (zamana göre; eşit zamanda dosyadaki sıra korunur).
    std::map<std::string, std::vector<const ActivityEvent*>> byUser;
    for (const ActivityEvent& e : events) {
        byUser[e.userCode].push_back(&e);
    }
    ImportData data;
    for (auto& [code, list] : byUser) {
        std::stable_sort(list.begin(), list.end(),
                         [](const ActivityEvent* a, const ActivityEvent* b) { return a->at < b->at; });
        Timeline timeline(data.attempts);
        for (const ActivityEvent* e : list) {
            timeline.handle(*e);
        }
        timeline.finish(list.back()->at);
    }
    // Dosyadaki sıraya göre (okunabilir, deterministik): başlangıç zamanı, sonra satır.
    std::stable_sort(data.attempts.begin(), data.attempts.end(), [](const ImportedAttempt& a, const ImportedAttempt& b) {
        return a.startedAt < b.startedAt || (a.startedAt == b.startedAt && a.line < b.line);
    });
    return data;
}

} // namespace apppulse::infrastructure
