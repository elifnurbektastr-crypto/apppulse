#pragma once
// -----------------------------------------------------------------------------
// Testler için sahte (fake) depolar ve hesaplayıcılar
// -----------------------------------------------------------------------------
// Domain arayüzlerini bellekteki listelerle uygular. Application katmanı bu
// sayede VERİTABANI OLMADAN test edilir (Dependency Inversion'ın faydası).

#include "application/IBaselineCalculator.h"
#include "domain/IIssueRepository.h"
#include "domain/IStructureRepository.h"
#include "domain/ITaskAttemptRepository.h"

#include <algorithm>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace apppulse::testing {

// TaskAttempt kopyalanamadığı için sahte depo hazır bir listeyi döndüremez
// (döndürmek kopyalamak demektir). Bunun yerine her çağrıda denemeleri YENİDEN
// ÜRETEN bir fonksiyon tutar. std::function: "çağrılabilir herhangi bir şey"
// (lambda, fonksiyon) saklayabilen kap. Modül filtresi uygulanır.
class FakeTaskAttemptRepository final : public domain::ITaskAttemptRepository {
public:
    explicit FakeTaskAttemptRepository(std::function<std::vector<domain::TaskAttempt>()> produce)
        : produce_(std::move(produce))
    {
    }
    void save(domain::TaskAttempt& /*attempt*/) override {}
    std::optional<domain::TaskAttempt> findById(std::int64_t /*id*/) const override { return std::nullopt; }
    std::vector<domain::TaskAttempt> findByModule(std::int64_t moduleId) const override
    {
        std::vector<domain::TaskAttempt> result;
        for (domain::TaskAttempt& attempt : produce_()) {
            if (attempt.moduleId() == moduleId) {
                result.push_back(std::move(attempt));
            }
        }
        return result;
    }

private:
    std::function<std::vector<domain::TaskAttempt>()> produce_;
};

// İş türü -> beklenen süre (test kontrolünde). Listede yoksa baseline yok.
class FixedBaselineCalculator final : public application::IBaselineCalculator {
public:
    explicit FixedBaselineCalculator(std::map<std::string, double> values) : values_(std::move(values)) {}

    std::optional<double> expectedMinutes(std::int64_t, const std::string& taskType,
                                          const std::vector<domain::TaskAttempt>&,
                                          const domain::Assumptions&) const override
    {
        const auto it = values_.find(taskType);
        if (it == values_.end()) {
            return std::nullopt;
        }
        return it->second;
    }

private:
    std::map<std::string, double> values_;
};

class FakeIssueRepository final : public domain::IIssueRepository {
public:
    explicit FakeIssueRepository(std::vector<domain::Issue> issues) : issues_(std::move(issues)) {}

    // Kayıtlı (id'li) sorunu günceller; böylece "kaydet sonra oku" testleri çalışır.
    void save(domain::Issue& issue) override
    {
        for (auto& stored : issues_) {
            if (stored.id() == issue.id()) {
                stored = issue;
                return;
            }
        }
        issues_.push_back(issue);
    }
    std::optional<domain::Issue> findById(std::int64_t id) const override
    {
        for (const auto& issue : issues_) {
            if (issue.id() == id) {
                return issue;
            }
        }
        return std::nullopt;
    }
    std::vector<domain::Issue> findByModule(std::int64_t moduleId) const override
    {
        std::vector<domain::Issue> result;
        std::copy_if(issues_.begin(), issues_.end(), std::back_inserter(result),
                     [&](const domain::Issue& issue) { return issue.moduleId() == moduleId; });
        return result;
    }

private:
    std::vector<domain::Issue> issues_;
};

// Modül ve uygulama listesi gereken testler için. Uygulamalar kaydedilip okunabilir
// (yatırım tutarı testleri); kurum metotları boş döner.
class FakeStructureRepository final : public domain::IStructureRepository {
public:
    explicit FakeStructureRepository(std::vector<domain::Module> modules,
                                     std::vector<domain::Application> applications = {})
        : modules_(std::move(modules))
        , applications_(std::move(applications))
    {
    }

    void save(domain::Organization&) override {}
    void save(domain::Application& application) override
    {
        for (auto& stored : applications_) {
            if (stored.id() == application.id()) {
                stored = application;
                return;
            }
        }
        applications_.push_back(application);
    }
    void save(domain::Module&) override {}
    std::optional<domain::Organization> findOrganization(std::int64_t) const override { return std::nullopt; }
    std::vector<domain::Organization> findAllOrganizations() const override { return {}; }
    std::optional<domain::Application> findApplication(std::int64_t id) const override
    {
        for (const auto& application : applications_) {
            if (application.id() == id) {
                return application;
            }
        }
        return std::nullopt;
    }
    std::vector<domain::Application> findApplicationsByOrganization(std::int64_t) const override { return {}; }
    std::optional<domain::Module> findModule(std::int64_t) const override { return std::nullopt; }
    std::vector<domain::Module> findModulesByApplication(std::int64_t applicationId) const override
    {
        std::vector<domain::Module> result;
        std::copy_if(modules_.begin(), modules_.end(), std::back_inserter(result),
                     [&](const domain::Module& m) { return m.applicationId() == applicationId; });
        return result;
    }

private:
    std::vector<domain::Module> modules_;
    std::vector<domain::Application> applications_;
};

} // namespace apppulse::testing
