#include "infrastructure/ActivityRecorder.h"

#include <cmath>
#include <utility>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

std::string kindCode(ActivityKind kind)
{
    switch (kind) {
    case ActivityKind::Screen: return "EKRAN";
    case ActivityKind::Error:  return "HATA";
    case ActivityKind::Escape: return "KACIS";
    case ActivityKind::Idle:   return "BOSTA";
    case ActivityKind::Active: return "AKTIF";
    case ActivityKind::Other:  return "DIGER";
    }
    return "DIGER";
}

// ';' ya da '"' içeren hücre tırnağa alınır (kural adlarında olabilir).
std::string cell(const std::string& text)
{
    if (text.find_first_of(";\"\r\n") == std::string::npos) {
        return text;
    }
    std::string quoted = "\"";
    for (const char c : text) {
        quoted += c;
        if (c == '"') {
            quoted += '"';
        }
    }
    return quoted + "\"";
}

// "2026-11-03T09:15:00" -> "03.11.2026 09:15:00" (Türkçe Excel'in okuduğu biçim).
std::string turkishDateTime(const DateTime& value)
{
    const std::string iso = value.toString();
    return iso.substr(8, 2) + "." + iso.substr(5, 2) + "." + iso.substr(0, 4) + " " + iso.substr(11, 8);
}

} // namespace (anonim)

ActivityRecorder::ActivityRecorder(ActivityRules rules, std::string userCode)
    : rules_(std::move(rules))
    , userCode_(std::move(userCode))
{
}

ActivityEvent ActivityRecorder::eventFor(const State& state, const DateTime& at) const
{
    ActivityEvent e;
    e.at = at;
    e.userCode = userCode_;
    e.kind = state.kind;
    e.module = state.module;
    e.taskType = state.taskType;
    e.name = state.name;
    return e;
}

std::vector<ActivityEvent> ActivityRecorder::observe(const WindowSample& sample)
{
    std::vector<ActivityEvent> events;
    const double threshold = kIdleThresholdMinutes * 60.0;

    // 1) Boşta kalma: BOSTA'nın zamanı son dokunuş anı (boşta geçen sürenin tamamı düşülsün).
    if (!idle_ && sample.idleSeconds >= threshold) {
        idle_ = true;
        events.push_back(eventFor({ActivityKind::Idle, {}, {}, {}},
                                  sample.at.plusMinutes(-std::floor(sample.idleSeconds) / 60.0)));
    } else if (idle_ && sample.idleSeconds < threshold) {
        idle_ = false;
        events.push_back(eventFor({ActivityKind::Active, {}, {}, {}}, sample.at));
    }

    // 2) Önde olan pencere: kurala göre durum; kurala uymayan her şey DIGER (ayrıntısız).
    State state;
    if (const auto rule = matchWindow(rules_, sample.application, sample.title)) {
        switch (rule->kind) {
        case RuleKind::Screen: state = {ActivityKind::Screen, rule->module, rule->taskType, {}}; break;
        case RuleKind::Error:  state = {ActivityKind::Error, {}, {}, rule->name}; break;
        case RuleKind::Escape: state = {ActivityKind::Escape, {}, {}, rule->name}; break;
        }
    }
    // İlk örnek DIGER ise yazmaya gerek yok (henüz bir iş yok).
    if ((!last_ && state.kind != ActivityKind::Other) || (last_ && !(*last_ == state))) {
        events.push_back(eventFor(state, sample.at));
        last_ = state;
    }
    return events;
}

std::vector<ActivityEvent> ActivityRecorder::stop(const DateTime& at)
{
    std::vector<ActivityEvent> events;
    if (last_ && last_->kind != ActivityKind::Other) {
        events.push_back(eventFor({ActivityKind::Other, {}, {}, {}}, at));
    }
    last_.reset();
    idle_ = false;
    return events;
}

std::string activityLogHeader()
{
    return "zaman;kod;olay;modul;is_turu;ad\r\n";
}

std::string formatActivityEvent(const ActivityEvent& e)
{
    return turkishDateTime(e.at) + ";" + cell(e.userCode) + ";" + kindCode(e.kind) + ";" + cell(e.module) + ";"
         + cell(e.taskType) + ";" + cell(e.name) + "\r\n";
}

std::string generateAnonymousCode(std::mt19937& random)
{
    static constexpr char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";   // I, O, 0, 1 yok
    std::uniform_int_distribution<std::size_t> pick(0, sizeof(kAlphabet) - 2);
    std::string code;
    for (int i = 0; i < 6; ++i) {
        code += kAlphabet[pick(random)];
    }
    return code;
}

} // namespace apppulse::infrastructure
