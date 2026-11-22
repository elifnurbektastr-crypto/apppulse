#include "infrastructure/SqliteTaskAttemptRepository.h"

#include "domain/DomainError.h"
#include "domain/FrictionEvent.h"
#include "domain/WorkaroundEvent.h"
#include "infrastructure/SqliteDatabase.h"
#include "infrastructure/SqliteStatement.h"
#include "infrastructure/SqliteTransaction.h"

#include <memory>
#include <unordered_map>
#include <utility>

namespace apppulse::infrastructure {

using namespace apppulse::domain;

namespace {

// Sütun sırası SELECT ile birebir aynı olmalı; numaraları isimlendirmek,
// "getText(3) neydi?" sorusunu ortadan kaldırır.
namespace attemptCol {
constexpr int kId = 0, kModuleId = 1, kTaskType = 2, kUserCode = 3,
              kStartedAt = 4, kEndedAt = 5, kOutcome = 6, kWorkUnits = 7;
}
namespace eventCol {
constexpr int kId = 0, kAttemptId = 1, kEventType = 2, kOccurredAt = 3, kDataSource = 4,
              kIssueId = 5, kFrictionKind = 6, kSeverity = 7, kRetryCount = 8,
              kAltTool = 9, kMinutesSpent = 10;
}

// Veritabanında INTEGER 64 bittir; domain'de severity/retryCount int.
std::optional<int> toOptionalInt(const std::optional<std::int64_t>& value)
{
    if (!value.has_value()) {
        return std::nullopt;
    }
    return static_cast<int>(*value);
}

// --- Kaydetme yardımcıları ----------------------------------------------------------

void bindEvent(SqliteStatement& insert, std::int64_t attemptId, const UsageEvent& event)
{
    insert.bind(1, attemptId);
    insert.bind(2, event.issueId());
    insert.bind(3, toString(event.type()));
    insert.bind(4, event.occurredAt().toString());
    insert.bind(5, toString(event.source()));

    // Türe özgü sütunlar. Kullanılmayan sütunlar NULL kalır: şemadaki CHECK
    // kısıtı (tek tablo kalıtımı, Karar 4) tam olarak bunu bekliyor.
    //
    // Neden burada türe göre ayrım yapıyoruz, polimorfizm kuralına aykırı değil mi?
    //   Hesaplama (estimatedLostMinutes) "davranış"tır ve polimorfik kalır.
    //   Saklama ise nesneyi TABLO SÜTUNLARINA açmaktır; bu bilgi domain'e değil
    //   altyapıya aittir. Domain sınıflarına "kendini SQL'e yaz" metodu koysaydık
    //   domain SQLite'a bağımlı olurdu. Türe göre ayrım bu yüzden yalnızca bu
    //   sınırda, tek bir yerde yapılıyor.
    // Neden dynamic_cast değil? type() zaten türü söylüyor; doğrulanmış türe
    // static_cast güvenli ve çalışma zamanı tip sorgusu gerektirmiyor.
    switch (event.type()) {
    case EventType::Friction: {
        const auto& friction = static_cast<const FrictionEvent&>(event);
        insert.bind(6, toString(friction.kind()));
        insert.bind(7, friction.severity());
        insert.bind(8, friction.retryCount());
        insert.bindNull(9);
        insert.bindNull(10);
        break;
    }
    case EventType::Workaround: {
        const auto& workaround = static_cast<const WorkaroundEvent&>(event);
        insert.bindNull(6);
        insert.bindNull(7);
        insert.bindNull(8);
        insert.bind(9, workaround.altTool());
        insert.bind(10, workaround.minutesSpent());
        break;
    }
    }
}

// --- Okuma yardımcıları ---------------------------------------------------------

TaskAttempt readAttempt(const SqliteStatement& row)
{
    std::optional<DateTime> endedAt;
    if (const auto text = row.getOptionalText(attemptCol::kEndedAt)) {
        endedAt = DateTime::parse(*text);
    }

    // Domain kurucusu veriyi yeniden doğrular. Veritabanı elle bozulmuşsa
    // (örn. geçersiz tarih) DomainError ile açıkça fark ederiz.
    TaskAttempt attempt(row.getInt64(attemptCol::kModuleId),
                        row.getText(attemptCol::kTaskType),
                        row.getText(attemptCol::kUserCode),
                        DateTime::parse(row.getText(attemptCol::kStartedAt)),
                        endedAt,
                        parseTaskOutcome(row.getText(attemptCol::kOutcome)));
    attempt.setId(row.getInt64(attemptCol::kId));
    attempt.setWorkUnits(toOptionalInt(row.getOptionalInt64(attemptCol::kWorkUnits)));   // Tampon 12
    return attempt;   // TaskAttempt taşınarak döner (kopya yok, zaten yasak)
}

// "Fabrika" fonksiyonu: Satırdaki event_type'a bakıp doğru alt sınıfı üretir.
// Dönüş tipi taban sınıf işaretçisi; çağıran türü bilmeden kullanır.
std::unique_ptr<UsageEvent> readEvent(const SqliteStatement& row)
{
    const DateTime occurredAt = DateTime::parse(row.getText(eventCol::kOccurredAt));
    const DataSource source = parseDataSource(row.getText(eventCol::kDataSource));

    std::unique_ptr<UsageEvent> event;
    switch (parseEventType(row.getText(eventCol::kEventType))) {
    case EventType::Friction:
        event = std::make_unique<FrictionEvent>(
            occurredAt, source,
            parseFrictionKind(row.getText(eventCol::kFrictionKind)),
            toOptionalInt(row.getOptionalInt64(eventCol::kSeverity)),
            toOptionalInt(row.getOptionalInt64(eventCol::kRetryCount)));
        break;
    case EventType::Workaround:
        event = std::make_unique<WorkaroundEvent>(
            occurredAt, source,
            row.getText(eventCol::kAltTool),
            row.getDouble(eventCol::kMinutesSpent));
        break;
    }

    event->setId(row.getInt64(eventCol::kId));
    event->setIssueId(row.getOptionalInt64(eventCol::kIssueId));
    return event;
}

} // namespace (anonim)

SqliteTaskAttemptRepository::SqliteTaskAttemptRepository(SqliteDatabase& database)
    : database_(database)
{
}

void SqliteTaskAttemptRepository::save(TaskAttempt& attempt)
{
    if (attempt.id().has_value()) {
        throw DomainError("Deneme zaten kaydedilmiş (id: " + std::to_string(*attempt.id()) + ")");
    }

    // Bildirim sırası önemli: C++'ta yerel nesneler TERS sırada yok edilir.
    // tx önce oluşturulduğu için EN SON yok edilir; yani sorgular (statement)
    // kapandıktan sonra gerekirse ROLLBACK çalışır.
    SqliteTransaction tx(database_);

    SqliteStatement insertAttempt(database_,
        "INSERT INTO task_attempt (module_id, task_type, user_code, started_at, ended_at, outcome, work_units) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    insertAttempt.bind(1, attempt.moduleId());
    insertAttempt.bind(2, attempt.taskType());
    insertAttempt.bind(3, attempt.userCode());
    insertAttempt.bind(4, attempt.startedAt().toString());
    if (attempt.endedAt().has_value()) {
        insertAttempt.bind(5, attempt.endedAt()->toString());
    } else {
        insertAttempt.bindNull(5);
    }
    insertAttempt.bind(6, toString(attempt.outcome()));
    if (attempt.workUnits().has_value()) {
        insertAttempt.bind(7, static_cast<std::int64_t>(*attempt.workUnits()));
    } else {
        insertAttempt.bindNull(7);
    }
    insertAttempt.step();
    const std::int64_t attemptId = database_.lastInsertRowId();

    // Aynı hazırlanmış sorguyu her olay için reset() ile yeniden kullanıyoruz.
    SqliteStatement insertEvent(database_,
        "INSERT INTO usage_event (task_attempt_id, issue_id, event_type, occurred_at, data_source,"
        "                         friction_kind, severity, retry_count, alt_tool, minutes_spent) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");

    std::vector<std::int64_t> eventIds;
    eventIds.reserve(attempt.events().size());   // kaç eleman geleceğini biliyoruz
    for (const auto& event : attempt.events()) {
        insertEvent.reset();
        bindEvent(insertEvent, attemptId, *event);
        insertEvent.step();
        eventIds.push_back(database_.lastInsertRowId());
    }

    tx.commit();

    // Buraya yalnızca COMMIT başarılıysa gelinir. Kimlikleri ŞİMDİ yazıyoruz.
    attempt.setId(attemptId);
    for (std::size_t i = 0; i < eventIds.size(); ++i) {
        attempt.events()[i]->setId(eventIds[i]);
    }
}

void SqliteTaskAttemptRepository::addEvent(std::int64_t attemptId, UsageEvent& event)
{
    if (event.id().has_value()) {
        throw DomainError("Olay zaten kaydedilmiş (id: " + std::to_string(*event.id()) + ")");
    }
    // Deneme yoksa yabancı anahtar (PRAGMA foreign_keys = ON) INSERT'i reddeder;
    // DatabaseError yerine anlaşılır bir mesaj için önce kendimiz bakıyoruz.
    {
        SqliteStatement exists(database_, "SELECT COUNT(*) FROM task_attempt WHERE id = ?");
        exists.bind(1, attemptId);
        exists.step();
        if (exists.getInt64(0) == 0) {
            throw DomainError("Olay eklenecek deneme bulunamadı (id: " + std::to_string(attemptId) + ")");
        }
    }
    SqliteStatement insert(database_,
        "INSERT INTO usage_event (task_attempt_id, issue_id, event_type, occurred_at, data_source,"
        "                         friction_kind, severity, retry_count, alt_tool, minutes_spent) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    bindEvent(insert, attemptId, event);
    insert.step();
    event.setId(database_.lastInsertRowId());   // tek INSERT: transaction gerekmez
}

std::optional<TaskAttempt> SqliteTaskAttemptRepository::findById(std::int64_t id) const
{
    std::vector<TaskAttempt> found = load("ta.id = ?", id);
    if (found.empty()) {
        return std::nullopt;
    }
    return std::move(found.front());   // taşı: TaskAttempt kopyalanamaz
}

std::vector<TaskAttempt> SqliteTaskAttemptRepository::findByModule(std::int64_t moduleId) const
{
    return load("ta.module_id = ?", moduleId);
}

std::vector<TaskAttempt> SqliteTaskAttemptRepository::load(const std::string& filter,
                                                           std::int64_t value) const
{
    // 1) Denemeler
    std::vector<TaskAttempt> attempts;
    // Deneme id'si -> vektördeki konumu. Olayları sahiplerine hızlıca dağıtmak için.
    std::unordered_map<std::int64_t, std::size_t> indexById;
    {
        SqliteStatement select(database_,
            "SELECT ta.id, ta.module_id, ta.task_type, ta.user_code, ta.started_at, ta.ended_at, ta.outcome,"
            "       ta.work_units "
            "FROM task_attempt ta WHERE " + filter + " ORDER BY ta.started_at, ta.id");
        select.bind(1, value);
        while (select.step()) {
            attempts.push_back(readAttempt(select));
            indexById[*attempts.back().id()] = attempts.size() - 1;
        }
    }   // süslü parantez: sorgu burada kapanır (RAII), ikincisine geçmeden kaynak bırakılır

    if (attempts.empty()) {
        return attempts;
    }

    // 2) Bu denemelerin tüm olayları, TEK sorguda
    SqliteStatement select(database_,
        "SELECT e.id, e.task_attempt_id, e.event_type, e.occurred_at, e.data_source, e.issue_id,"
        "       e.friction_kind, e.severity, e.retry_count, e.alt_tool, e.minutes_spent "
        "FROM usage_event e JOIN task_attempt ta ON ta.id = e.task_attempt_id "
        "WHERE " + filter + " ORDER BY e.task_attempt_id, e.occurred_at, e.id");
    select.bind(1, value);
    while (select.step()) {
        const std::int64_t attemptId = select.getInt64(eventCol::kAttemptId);
        attempts[indexById.at(attemptId)].addEvent(readEvent(select));
    }
    return attempts;
}

} // namespace apppulse::infrastructure
