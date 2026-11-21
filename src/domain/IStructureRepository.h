#pragma once
// -----------------------------------------------------------------------------
// IStructureRepository - kurum / uygulama / modül ağacını saklama arayüzü
// -----------------------------------------------------------------------------
// Neden üç varlık tek arayüzde (diğerlerinde varlık başına arayüz varken)?
//   Bu üçü tek bir ağacın katmanları ve sorguları birebir aynı biçimde:
//   "id ile bul" ve "üst kayda göre listele". Üç ayrı, neredeyse aynı arayüz
//   yazmak tekrar olurdu. Issue ve Assumptions'ın sorguları farklı olduğu için
//   onların kendi arayüzleri var.
//
// save() kuralı: id boşsa EKLER (ve id atar), doluysa GÜNCELLER.
//   Ana veri (kurum adı, yatırım tutarı) yönetici tarafından düzeltilebilir.
//   (Ölçüm verisi olan TaskAttempt'te güncelleme yok; ölçüm değiştirilmez.)
//
// Hatalar: ITaskAttemptRepository'deki notla aynı (uygulamaya özgü, runtime_error türevi).

#include "domain/Application.h"
#include "domain/Module.h"
#include "domain/Organization.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace apppulse::domain {

class IStructureRepository {
public:
    virtual ~IStructureRepository() = default;

    // Aşırı yükleme (overload): Parametre tipine göre doğru save seçilir.
    virtual void save(Organization& organization) = 0;
    virtual void save(Application& application) = 0;
    virtual void save(Module& module) = 0;

    virtual std::optional<Organization> findOrganization(std::int64_t id) const = 0;
    virtual std::vector<Organization> findAllOrganizations() const = 0;

    virtual std::optional<Application> findApplication(std::int64_t id) const = 0;
    virtual std::vector<Application> findApplicationsByOrganization(std::int64_t organizationId) const = 0;

    virtual std::optional<Module> findModule(std::int64_t id) const = 0;
    virtual std::vector<Module> findModulesByApplication(std::int64_t applicationId) const = 0;
};

} // namespace apppulse::domain
