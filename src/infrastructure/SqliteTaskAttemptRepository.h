#pragma once
// -----------------------------------------------------------------------------
// SqliteTaskAttemptRepository - ITaskAttemptRepository'nin SQLite uygulaması
// -----------------------------------------------------------------------------
// Görevi: Domain nesneleri (TaskAttempt + UsageEvent'ler) ile tablolar
// (task_attempt + usage_event) arasında çeviri yapmak. İş kuralı İÇERMEZ;
// kurallar domain sınıflarında, burada yalnızca "nasıl saklanır" bilgisi var.
//
// Kaydetme: Tek transaction (SqliteTransaction). Deneme ve olayları ya birlikte
// kaydedilir ya da hiçbiri. Kimlikler yalnızca COMMIT başarılı olduktan sonra
// nesnelere yazılır; böylece başarısız bir kayıttan sonra nesne, veritabanında
// olmayan bir id taşımaz.
//
// Okuma: Önce denemeler, sonra o denemelerin TÜM olayları TEK sorguyla okunur ve
// sahiplerine dağıtılır. Alternatif (her deneme için ayrı olay sorgusu) "N+1
// sorgu" sorunudur: 5000 deneme = 5001 sorgu.

#include "domain/ITaskAttemptRepository.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::infrastructure {

class SqliteDatabase;

// "final": Bu somut sınıftan türetilmesi planlanmıyor.
class SqliteTaskAttemptRepository final : public domain::ITaskAttemptRepository {
public:
    // Veritabanına SAHİP DEĞİL (referans). Veritabanı repository'den uzun yaşamalı;
    // tipik kullanımda ikisi de main() içinde oluşturulur ve birlikte yaşar.
    explicit SqliteTaskAttemptRepository(SqliteDatabase& database);

    void save(domain::TaskAttempt& attempt) override;
    void addEvent(std::int64_t attemptId, domain::UsageEvent& event) override;
    std::optional<domain::TaskAttempt> findById(std::int64_t id) const override;
    std::vector<domain::TaskAttempt> findByModule(std::int64_t moduleId) const override;

private:
    // findById ve findByModule'ün ortak işi. 'filter' yalnızca bu sınıfın içindeki
    // sabit SQL parçalarıdır (dışarıdan metin GELMEZ); değer ise bind ile verilir.
    std::vector<domain::TaskAttempt> load(const std::string& filter, std::int64_t value) const;

    SqliteDatabase& database_;
};

} // namespace apppulse::infrastructure
