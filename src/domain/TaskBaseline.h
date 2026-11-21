#pragma once
// -----------------------------------------------------------------------------
// TaskBaseline - bir iş türünün beklenen süresi (modül + iş türü düzeyinde)
// -----------------------------------------------------------------------------
// Örnek: "Stok modülünde stok_guncelleme işi normalde 12 dakika sürer."
// Kayıp süre bu değere göre ölçülür: kayıp = gerçek süre - beklenen süre.
//
// Bu sınıf yalnızca SAKLANAN değeri temsil eder (yöneticinin girdiği MANUEL
// değer). Medyan her seferinde hesaplanır ve saklanmaz
// (docs/VARSAYIMLAR.md, Bölüm 2).
//
// Kimliği (id) yok: Tablonun anahtarı (module_id, task_type) ikilisidir.
// Bir modülde bir iş türünün tek bir beklenen süresi olur.

#include "domain/Enums.h"

#include <cstdint>
#include <string>

namespace apppulse::domain {

class TaskBaseline {
public:
    // expectedMinutes > 0 olmalı: Sıfır dakikalık "beklenen süre" her denemeyi
    // sonsuz yavaş gösterirdi.
    TaskBaseline(std::int64_t moduleId, std::string taskType, double expectedMinutes,
                 BaselineMethod method);

    std::int64_t moduleId() const { return moduleId_; }
    const std::string& taskType() const { return taskType_; }
    double expectedMinutes() const { return expectedMinutes_; }
    BaselineMethod method() const { return method_; }

private:
    std::int64_t moduleId_;
    std::string taskType_;
    double expectedMinutes_;
    BaselineMethod method_;
};

} // namespace apppulse::domain
