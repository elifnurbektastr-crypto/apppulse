#pragma once
// -----------------------------------------------------------------------------
// AssumptionsPanel - "Varsayımlar" formu ve kaydetme (Tampon 16c)
// -----------------------------------------------------------------------------
// Saatlik maliyet, yavaşlık eşiği, güven payı, güven katsayıları, yatırım tutarı ve seçili
// modülün yıllık işlem sayısı. Formdaki değer kayıtlıdan farklıysa "Kaydedilmemiş değişiklik
// var" uyarısı (Tampon 10). Kaydedince depolara yazar ve saved sinyaliyle bildirir.
//
// Neden kaydetme bu sınıfta? Formu bilen tek parça bu; MainWindow formun alanlarını bilmek
// zorunda kalmasın (karar 4). Yeniden hesap ve durum çubuğu mesajı MainWindow'da kalır:
// "Yıllık kayıp X → Y" için hesaptan önceki ve sonraki rakam gerekir, ikisi de orada.
//
// İş kuralı yok: Kurallar domain'de (Assumptions/Module setter'ları) ve application'da
// (updateInvestmentCost, updateModuleAnnualVolume, describeAssumptionChanges).

#include "domain/Assumptions.h"
#include "domain/IAssumptionsRepository.h"
#include "domain/IStructureRepository.h"

#include <QGroupBox>
#include <QStringList>

#include <array>
#include <cstdint>
#include <optional>
#include <string>

class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace apppulse::ui {

class AssumptionsPanel : public QGroupBox {
    Q_OBJECT   // sinyal tanımladığı için gerekli (moc)

public:
    // Depolara sahip değil (referans); panelden uzun yaşamalılar (main.cpp'de oluşturulur).
    AssumptionsPanel(domain::IAssumptionsRepository& assumptions, domain::IStructureRepository& structure,
                     QWidget* parent = nullptr);

    // Hangi kurumun varsayımları, hangi uygulamanın yatırımı? (Demo yeniden oluşturulunca değişir.)
    void setContext(std::int64_t organizationId, std::int64_t applicationId);
    // Filtrede seçili modül (boş = tüm modüller): Yıllık işlem sayısı alanı ona aittir.
    void setSelectedModule(std::optional<std::int64_t> moduleId, std::string moduleName);
    // Formu depolardaki kayıtlı değerlerle doldurur (uyarı kalkar).
    void loadFromStore();

signals:
    // Kaydedildi. changes: "saatlik maliyet 300 → 450 TL/saat" gibi değişen alanlar (boş olabilir).
    // hadPrevious: Kayıttan önce varsayım var mıydı? (Yoksa "değişiklik yok" denmez.)
    void saved(const QStringList& changes, bool hadPrevious);

private:
    void save();
    void updateUnsavedState();          // formdaki değerler kayıtlıdan farklı mı? (uyarıyı gösterir/gizler)
    void loadAnnualVolumeField();       // alanı seçili modülün kayıtlı değeriyle doldurur (yoksa kapatır)
    std::optional<double> storedAnnualVolume() const;
    // Formdaki değerlerden kurulmuş varsayımlar (kayıtlı olanın üzerine). Varsayım yoksa boş.
    std::optional<domain::Assumptions> formAssumptions() const;
    void showError(const QString& title, const QString& message);

    domain::IAssumptionsRepository& assumptions_;
    domain::IStructureRepository& structure_;
    std::int64_t organizationId_ = 0;
    std::int64_t applicationId_ = 0;
    std::optional<std::int64_t> moduleId_;
    std::string moduleName_;

    QDoubleSpinBox* hourlyCost_ = nullptr;
    QDoubleSpinBox* slownessThreshold_ = nullptr;
    QDoubleSpinBox* confidenceDelta_ = nullptr;
    QLineEdit* investment_ = nullptr;
    QLineEdit* annualVolume_ = nullptr;   // Tampon 14b: seçili modülün yıllık işlem sayısı
    // kAllDataSources sırasında; boyut listeden gelir (yeni kaynak eklenince kendiliğinden büyür).
    std::array<QDoubleSpinBox*, domain::kAllDataSources.size()> weights_{};
    QLabel* unsavedLabel_ = nullptr;      // Tampon 10: kaydet düğmesinin üstündeki uyarı
    QPushButton* saveButton_ = nullptr;
};

} // namespace apppulse::ui
