#include "ui/AssumptionsPanel.h"

#include "ui/Theme.h"
#include "application/AnnualVolume.h"
#include "application/AssumptionChanges.h"
#include "application/InvestmentLeakage.h"
#include "ui/UiText.h"

#include <QDoubleSpinBox>
#include <QFont>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>

#include <exception>
#include <utility>
#include <vector>

namespace apppulse::ui {

using namespace apppulse::application;
using namespace apppulse::domain;

AssumptionsPanel::AssumptionsPanel(IAssumptionsRepository& assumptions, IStructureRepository& structure,
                                   QWidget* parent)
    : QGroupBox(QStringLiteral("Değiştirilebilir (bilimsel sabit değil)"), parent)
    , assumptions_(assumptions)
    , structure_(structure)
{
    auto* form = new QFormLayout(this);
    hourlyCost_ = new QDoubleSpinBox;
    hourlyCost_->setRange(0.0, 100000.0);
    hourlyCost_->setDecimals(0);
    hourlyCost_->setSingleStep(25.0);
    hourlyCost_->setSuffix(QStringLiteral(" %1/saat").arg(currencySymbol()));
    form->addRow(QStringLiteral("Saatlik maliyet:"), hourlyCost_);

    slownessThreshold_ = new QDoubleSpinBox;
    slownessThreshold_->setRange(1.0, 5.0);
    slownessThreshold_->setDecimals(2);
    slownessThreshold_->setSingleStep(0.05);
    slownessThreshold_->setPrefix(QStringLiteral("× "));
    form->addRow(QStringLiteral("Yavaşlık eşiği:"), slownessThreshold_);

    confidenceDelta_ = new QDoubleSpinBox;
    confidenceDelta_->setRange(0.0, 0.5);   // Assumptions kuralı: 0 - 0,5
    confidenceDelta_->setDecimals(2);
    confidenceDelta_->setSingleStep(0.05);
    confidenceDelta_->setPrefix(QStringLiteral("± "));
    confidenceDelta_->setToolTip(QStringLiteral("Senaryo aralığının genişliği: kötümser/iyimser senaryoda "
                                                "her güven katsayısından çıkarılan/eklenen pay"));
    form->addRow(QStringLiteral("Güven payı (senaryo):"), confidenceDelta_);

    // İş birimi 5: Yatırım tutarı. Boş bırakılabilir ("bilinmiyor"): Bu yüzden sayı kutusu
    // (her zaman bir sayı gösterir) yerine metin alanı.
    investment_ = new QLineEdit;
    investment_->setPlaceholderText(QStringLiteral("boş = bilinmiyor (örn. 2.500.000)"));
    investment_->setToolTip(QStringLiteral("Yazılıma yapılan tek seferlik yatırım (TL). Girilmezse "
                                           "yatırım sızıntısı gösterilmez."));
    form->addRow(QStringLiteral("Yatırım tutarı (%1):").arg(currencySymbol()), investment_);

    // Tampon 14b (S4): Seçili modülün yıllık işlem sayısı. Modüle ait olduğu için yalnızca
    // filtrede tek modül seçiliyken açık; boş = bilinmiyor (veriden tahmin edilir).
    annualVolume_ = new QLineEdit;
    annualVolume_->setToolTip(QStringLiteral(
        "Bu modülde yılda kaç iş yapılıyor (ERP raporlarından). Girilirse yıllık kayıp "
        "\"iş başına kayıp × bu sayı\" ile hesaplanır; boşsa sayı verideki geçmişten tahmin edilir. "
        "Kısa veride (bir yıldan az) yoğun ya da sakin bir ay yılı yanıltabilir."));
    form->addRow(QStringLiteral("Yıllık işlem sayısı:"), annualVolume_);

    // Güven katsayıları iki sütunlu ızgarada: Tampon 8'de 5. kaynak eklenince tek sütun
    // alt alanı uzatıp üstteki öncelik tablosunu sıkıştırıyordu.
    auto* weightsGrid = new QGridLayout;
    weightsGrid->setContentsMargins(0, 0, 0, 0);
    for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
        weights_[i] = new QDoubleSpinBox;
        weights_[i]->setRange(0.0, 1.0);
        weights_[i]->setDecimals(2);
        weights_[i]->setSingleStep(0.05);
        const int row = static_cast<int>(i / 2);
        const int column = static_cast<int>(i % 2) * 2;
        auto* label = new QLabel(dataSourceLabel(kAllDataSources[i]) + ':');
        weightsGrid->addWidget(label, row, column);
        weightsGrid->addWidget(weights_[i], row, column + 1);
    }
    form->addRow(new QLabel(QStringLiteral("<b>Güven katsayıları</b> (0–1)")));
    form->addRow(weightsGrid);
    // Tampon 10 (karar 2): Değer değişti ama kaydedilmedi -> rakamlar ESKİ varsayımlarla.
    // Bunu söyleyen bir şey olmazsa kullanıcı "değiştirdim ama hiçbir şey olmadı" sanar.
    unsavedLabel_ = new QLabel(QStringLiteral("● Kaydedilmemiş değişiklik var: rakamlar henüz eski varsayımlarla."));
    unsavedLabel_->setWordWrap(true);
    unsavedLabel_->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(theme::kAmber.darker(130).name()));   // koyu turuncu: dikkat (metin + simge)
    unsavedLabel_->setVisible(false);
    form->addRow(unsavedLabel_);
    saveButton_ = new QPushButton(QStringLiteral("Kaydet ve yeniden hesapla"));
    form->addRow(saveButton_);

    connect(saveButton_, &QPushButton::clicked, this, [this] { save(); });
    // Kaydedilmemiş değişiklik: formdaki her alan değişince denetlenir.
    for (QDoubleSpinBox* box : {hourlyCost_, slownessThreshold_, confidenceDelta_}) {
        connect(box, &QDoubleSpinBox::valueChanged, this, [this](double) { updateUnsavedState(); });
    }
    for (QDoubleSpinBox* box : weights_) {
        connect(box, &QDoubleSpinBox::valueChanged, this, [this](double) { updateUnsavedState(); });
    }
    connect(investment_, &QLineEdit::textChanged, this, [this](const QString&) { updateUnsavedState(); });
    connect(annualVolume_, &QLineEdit::textChanged, this, [this](const QString&) { updateUnsavedState(); });
}

void AssumptionsPanel::setContext(std::int64_t organizationId, std::int64_t applicationId)
{
    organizationId_ = organizationId;
    applicationId_ = applicationId;
}

void AssumptionsPanel::setSelectedModule(std::optional<std::int64_t> moduleId, std::string moduleName)
{
    moduleId_ = moduleId;
    moduleName_ = std::move(moduleName);
    loadAnnualVolumeField();   // Tampon 14b: alan seçili modüle ait
    updateUnsavedState();
}

void AssumptionsPanel::loadFromStore()
{
    const std::optional<Assumptions> stored = assumptions_.findByOrganization(organizationId_);
    if (!stored.has_value()) {
        return;   // MainWindow::refresh() kullanıcıyı uyaracak
    }
    hourlyCost_->setValue(stored->hourlyCost());
    slownessThreshold_->setValue(stored->slownessThreshold());
    confidenceDelta_->setValue(stored->confidenceDelta());

    const std::optional<Application> application = structure_.findApplication(applicationId_);
    const std::optional<double> investment = application ? application->investmentCost() : std::nullopt;
    investment_->setText(investment ? formatNumber(*investment, 0) : QString());
    for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
        weights_[i]->setValue(stored->confidenceWeight(kAllDataSources[i]));
    }
    loadAnnualVolumeField();
    updateUnsavedState();   // form kayıtlı değerlerle dolduruldu: uyarı yok
}

std::optional<double> AssumptionsPanel::storedAnnualVolume() const
{
    if (!moduleId_.has_value()) {
        return std::nullopt;
    }
    const std::optional<Module> module = structure_.findModule(*moduleId_);
    return module ? module->annualAttemptVolume() : std::nullopt;
}

void AssumptionsPanel::loadAnnualVolumeField()
{
    const QSignalBlocker blocker(annualVolume_);   // doldurmak "kullanıcı değiştirdi" sayılmasın
    const bool moduleSelected = moduleId_.has_value();
    annualVolume_->setEnabled(moduleSelected);
    if (!moduleSelected) {
        annualVolume_->clear();
        annualVolume_->setPlaceholderText(QStringLiteral("önce filtreden bir modül seçin"));
        return;
    }
    annualVolume_->setPlaceholderText(QStringLiteral("boş = veriden tahmin (örn. 2.730)"));
    const std::optional<double> stored = storedAnnualVolume();
    annualVolume_->setText(stored ? formatNumber(*stored, 0) : QString());
}

std::optional<Assumptions> AssumptionsPanel::formAssumptions() const
{
    std::optional<Assumptions> stored = assumptions_.findByOrganization(organizationId_);
    if (!stored.has_value()) {
        return std::nullopt;
    }
    try {
        // Kutuların aralıkları Assumptions kurallarıyla aynı; yine de kural setter'da denetlenir.
        stored->setHourlyCost(hourlyCost_->value());
        stored->setSlownessThreshold(slownessThreshold_->value());
        stored->setConfidenceDelta(confidenceDelta_->value());
        for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
            stored->setConfidenceWeight(kAllDataSources[i], weights_[i]->value());
        }
    } catch (const std::exception&) {
        return std::nullopt;
    }
    return stored;
}

void AssumptionsPanel::updateUnsavedState()
{
    const std::optional<Assumptions> stored = assumptions_.findByOrganization(organizationId_);
    const std::optional<Assumptions> form = formAssumptions();
    const std::optional<Application> application = structure_.findApplication(applicationId_);
    const std::optional<double> storedInvestment = application ? application->investmentCost() : std::nullopt;
    bool investmentOk = false;
    const std::optional<double> formInvestment = parseAmount(investment_->text(), investmentOk);

    bool volumeOk = true;
    const std::optional<double> formVolume =
        annualVolume_->isEnabled() ? parseAmount(annualVolume_->text(), volumeOk) : storedAnnualVolume();

    bool unsaved = !investmentOk || !volumeOk;   // sayı olmayan metin de kaydedilmemiş (ve geçersiz) bir değişikliktir
    if (stored && form && investmentOk && volumeOk) {
        unsaved = !describeAssumptionChanges(*stored, *form, storedInvestment, formInvestment).empty()
               || describeAnnualVolumeChange("", storedAnnualVolume(), formVolume).has_value();
    }
    unsavedLabel_->setVisible(unsaved);
    QFont font = saveButton_->font();
    font.setBold(unsaved);
    saveButton_->setFont(font);
}

void AssumptionsPanel::save()
{
    // Domain kuralları (Assumptions setter'ları) burada da geçerli: Geçersiz bir
    // değer DomainError fırlatır ve kullanıcıya gösterilir; hiçbir şey kaydedilmez.
    // Yatırım tutarı önce okunur: Metin sayı değilse hiçbir şey kaydedilmeden durulur.
    bool investmentOk = false;
    const std::optional<double> investment = parseAmount(investment_->text(), investmentOk);
    if (!investmentOk) {
        showError(QStringLiteral("Yatırım tutarı geçersiz"),
                  QStringLiteral("Bir tutar girin (örn. 2.500.000) ya da \"bilinmiyor\" için boş bırakın."));
        return;
    }
    // Tampon 14b: Yıllık işlem sayısı (yalnızca tek modül seçiliyken). Boş = bilinmiyor.
    bool volumeOk = true;
    const std::optional<std::int64_t> volumeModule = annualVolume_->isEnabled() ? moduleId_ : std::nullopt;
    const std::optional<double> volume = volumeModule ? parseAmount(annualVolume_->text(), volumeOk) : std::nullopt;
    if (!volumeOk) {
        showError(QStringLiteral("Yıllık işlem sayısı geçersiz"),
                  QStringLiteral("Bir sayı girin (örn. 2.730) ya da \"veriden tahmin\" için boş bırakın."));
        return;
    }
    const std::optional<double> previousVolume = storedAnnualVolume();
    // Tampon 10 (karar 1): "önce → sonra" metni için kayıttan ÖNCEKİ durum.
    const std::optional<Assumptions> previous = assumptions_.findByOrganization(organizationId_);
    const std::optional<Application> previousApplication = structure_.findApplication(applicationId_);
    const std::optional<double> previousInvestment =
        previousApplication ? previousApplication->investmentCost() : std::nullopt;
    std::vector<std::string> changes;
    try {
        Assumptions updated = previous.value_or(Assumptions(hourlyCost_->value()));
        updated.setHourlyCost(hourlyCost_->value());
        updated.setSlownessThreshold(slownessThreshold_->value());
        updated.setConfidenceDelta(confidenceDelta_->value());
        for (std::size_t i = 0; i < kAllDataSources.size(); ++i) {
            updated.setConfidenceWeight(kAllDataSources[i], weights_[i]->value());
        }
        if (previous) {
            changes = describeAssumptionChanges(*previous, updated, previousInvestment, investment);
        }
        if (volumeModule) {
            // Tampon 14b. İLK kaydedilen bu: Domain kuralı (> 0) burada denetlenir; 0 girilirse
            // DomainError fırlar ve varsayımlar da kaydedilmez (varsayım değerleri yukarıdaki
            // setter'larda zaten denetlendi).
            updateModuleAnnualVolume(structure_, *volumeModule, volume);
            if (const auto text = describeAnnualVolumeChange(moduleName_, previousVolume, volume)) {
                changes.push_back(*text);
            }
        }
        assumptions_.save(organizationId_, updated);
        updateInvestmentCost(structure_, applicationId_, investment);   // İş birimi 5
    } catch (const std::exception& e) {
        showError(QStringLiteral("Varsayımlar kaydedilemedi"), QString::fromUtf8(e.what()));
        return;
    }
    updateUnsavedState();   // kaydedildi: uyarı kalkar

    QStringList changeTexts;
    for (const std::string& change : changes) {
        changeTexts << toQString(change);
    }
    emit saved(changeTexts, previous.has_value());
}

void AssumptionsPanel::showError(const QString& title, const QString& message)
{
    QMessageBox::warning(this, title, message);
}

} // namespace apppulse::ui
