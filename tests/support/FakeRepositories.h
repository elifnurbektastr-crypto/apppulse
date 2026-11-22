#pragma once
// -----------------------------------------------------------------------------
// Testler için sahte (fake) depolar ve hesaplayıcılar
// -----------------------------------------------------------------------------
// Domain arayüzlerini bellekteki listelerle uygular. Application katmanı bu
// sayede VERİTABANI OLMADAN test edilir (Dependency Inversion'ın faydası).

#include "application/IBaselineCalculator.h"
#include "domain/IInterventionRepository.h"
#include "domain/IIssueRepository.h"
#include "domain/IStructureRepository.h"
#include "domain/IEscapeCheckRepository.h"
#include "domain/ITaskAttemptRepository.h"
#include "domain/WorkaroundEvent.h"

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

    // Tampon 8: Eklenen olaylar kaydedilir (testler neyin eklendiğine bakar); üretici
    // fonksiyon değişmediği için sonraki findByModule bunları GÖSTERMEZ.
    struct AddedEvent {
        std::int64_t attemptId = 0;
        domain::EventType type = domain::EventType::Workaround;
        domain::DataSource source = domain::DataSource::Otomatik;
        std::optional<std::int64_t> issueId;
        domain::DateTime occurredAt = domain::DateTime(2000, 1, 1);
        double minutes = 0.0;   // kaçışsa harcanan dakika
    };
    void addEvent(std::int64_t attemptId, domain::UsageEvent& event) override
    {
        AddedEvent added;
        added.attemptId = attemptId;
        added.type = event.type();
        added.source = event.source();
        added.issueId = event.issueId();
        added.occurredAt = event.occurredAt();
        if (event.type() == domain::EventType::Workaround) {
            added.minutes = static_cast<const domain::WorkaroundEvent&>(event).minutesSpent();
        }
        added_.push_back(added);
        event.setId(static_cast<std::int64_t>(1000 + added_.size()));
    }
    const std::vector<AddedEvent>& added() const { return added_; }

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
    std::vector<AddedEvent> added_;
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

// Tampon 8: Cevaplar bellekte; confirm/deny çağrıları kaydedilir.
class FakeEscapeCheckRepository final : public domain::IEscapeCheckRepository {
public:
    struct Call {
        domain::EscapeCheck check;
        std::int64_t eventId;
        std::string altTool;
        double minutes;
    };
    explicit FakeEscapeCheckRepository(std::vector<domain::EscapeCheck> existing = {})
        : existing_(std::move(existing))
    {
    }
    void confirm(const domain::EscapeCheck& check, std::int64_t eventId, const std::string& altTool,
                 double minutes) override
    {
        calls_.push_back({check, eventId, altTool, minutes});
    }
    void deny(const domain::EscapeCheck& check, std::int64_t eventId) override
    {
        calls_.push_back({check, eventId, std::string(), 0.0});
    }
    std::vector<domain::EscapeCheck> findByModule(std::int64_t /*moduleId*/) const override { return existing_; }
    const std::vector<Call>& calls() const { return calls_; }

private:
    std::vector<domain::EscapeCheck> existing_;
    std::vector<Call> calls_;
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

// İyileştirme kayıtları; findByModule için sorun -> modül eşlemesi kurucuda verilir.
class FakeInterventionRepository final : public domain::IInterventionRepository {
public:
    FakeInterventionRepository(std::vector<domain::Intervention> interventions = {},
                               std::map<std::int64_t, std::int64_t> moduleOfIssue = {})
        : interventions_(std::move(interventions))
        , moduleOfIssue_(std::move(moduleOfIssue))
    {
    }
    void save(domain::Intervention& intervention) override { interventions_.push_back(intervention); }
    std::vector<domain::Intervention> findByIssue(std::int64_t issueId) const override
    {
        std::vector<domain::Intervention> result;
        std::copy_if(interventions_.begin(), interventions_.end(), std::back_inserter(result),
                     [&](const domain::Intervention& i) { return i.issueId() == issueId; });
        return result;
    }
    std::vector<domain::Intervention> findByModule(std::int64_t moduleId) const override
    {
        std::vector<domain::Intervention> result;
        std::copy_if(interventions_.begin(), interventions_.end(), std::back_inserter(result),
                     [&](const domain::Intervention& i) {
                         const auto it = moduleOfIssue_.find(i.issueId());
                         return it != moduleOfIssue_.end() && it->second == moduleId;
                     });
        return result;
    }

private:
    std::vector<domain::Intervention> interventions_;
    std::map<std::int64_t, std::int64_t> moduleOfIssue_;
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
    void save(domain::Module& module) override   // Tampon 14b: yıllık işlem sayısı testleri
    {
        for (auto& stored : modules_) {
            if (stored.id() == module.id()) {
                stored = module;
                return;
            }
        }
        modules_.push_back(module);
    }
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
    std::optional<domain::Module> findModule(std::int64_t id) const override
    {
        for (const auto& module : modules_) {
            if (module.id() == id) {
                return module;
            }
        }
        return std::nullopt;
    }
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
