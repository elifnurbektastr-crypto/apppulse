#pragma once
// -----------------------------------------------------------------------------
// IIssueRepository - sorunları (Issue) saklama arayüzü
// -----------------------------------------------------------------------------
// save(): id boşsa ekler, doluysa günceller (durum, kök neden, çözüm maliyeti
// ve oranlar yönetici tarafından değiştirilebilir).
// Güncellenecek kayıt veritabanında yoksa hata fırlatır.

#include "domain/Issue.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace apppulse::domain {

class IIssueRepository {
public:
    virtual ~IIssueRepository() = default;

    virtual void save(Issue& issue) = 0;
    virtual std::optional<Issue> findById(std::int64_t id) const = 0;
    virtual std::vector<Issue> findByModule(std::int64_t moduleId) const = 0;
};

} // namespace apppulse::domain
