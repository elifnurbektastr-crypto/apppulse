#pragma once
// -----------------------------------------------------------------------------
// ITaskBaselineRepository - beklenen süreleri saklama arayüzü (tablo: task_baseline)
// -----------------------------------------------------------------------------

#include "domain/TaskBaseline.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace apppulse::domain {

class ITaskBaselineRepository {
public:
    virtual ~ITaskBaselineRepository() = default;

    // Bu modül + iş türü için kayıt yoksa boş.
    virtual std::optional<TaskBaseline> find(std::int64_t moduleId, const std::string& taskType) const = 0;
    virtual std::vector<TaskBaseline> findByModule(std::int64_t moduleId) const = 0;

    // Varsa üzerine yazar, yoksa ekler (anahtar: modül + iş türü).
    virtual void save(const TaskBaseline& baseline) = 0;

    // Yöneticinin girdiği değeri siler; o iş türü yeniden medyanla hesaplanır.
    // Kayıt yoksa bir şey yapmaz (silinmiş bir şeyi silmek hata değildir).
    virtual void remove(std::int64_t moduleId, const std::string& taskType) = 0;
};

} // namespace apppulse::domain
