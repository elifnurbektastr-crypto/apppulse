#pragma once
// -----------------------------------------------------------------------------
// PriorityTable - "Öncelik listesi" kutusu (Tampon 16b)
// -----------------------------------------------------------------------------
// Ekrandaki ana tablo: sorunlar seçili sıralamaya göre (net fayda / geri ödeme), kök neden
// seçim kutuları, senaryo aralığı, sağlamlık, geri ödeme, uyarılar. Sıralanan sütunun
// başlığında ok (▼/▲); hangi sıralama olduğu verinin kendisinden gelir (DashboardData::order).
//
// Kök neden değişince tablo bunu KAYDETMEZ (depoyu bilmez); yalnızca sinyalle bildirir
// (rootCauseChanged). Kaydı ve yeniden hesabı MainWindow yapar (Observer kalıbı, karar 3).
//
// Neden QGroupBox'tan türüyor? Ekrandaki "Öncelik listesi" çerçeveli kutusunun kendisi bu
// parça; eskiden MainWindow bir QGroupBox kurup içini dolduruyordu.

#include "domain/Enums.h"
#include "ui/IDashboardView.h"

#include <QGroupBox>

#include <cstdint>
#include <optional>

class QTableWidget;

namespace apppulse::ui {

class PriorityTable : public QGroupBox, public IDashboardView {
    Q_OBJECT   // sinyal tanımladığı için gerekli (moc)

public:
    explicit PriorityTable(QWidget* parent = nullptr);

    void showData(const application::DashboardData& dashboard) override;

signals:
    // Kullanıcı bir satırın kök nedenini seçim kutusundan değiştirdi.
    // DİKKAT (alıcı için): Bu sinyal seçim kutusunun KENDİ sinyalinin içinden çıkar. Alıcı
    // tabloyu hemen yeniden kurarsa (showData) o kutu silinir; sinyali işlenmekte olan bir
    // nesneyi silmek tanımsız davranıştır. Yeniden hesabı olay kuyruğuna koyun (QueuedConnection).
    void rootCauseChanged(std::int64_t issueId, domain::RootCause cause);

    // Tampon 21a: Çözüm maliyeti ya da oran hücresi düzenlendi (boş = değişmedi). Aynı uyarı geçerli:
    // tablo düzenleme sinyalinin içinden çıkar, alıcı yeniden hesabı kuyruğa koymalı.
    void economicsChanged(std::int64_t issueId, std::optional<double> solutionCost,
                          std::optional<double> remediableRatio);
    void editRejected(const QString& message);   // girilen metin sayı değil

private:
    void updateSortIndicator(application::PriorityOrder order);

    QTableWidget* table_ = nullptr;
    bool filling_ = false;   // showData doldururken itemChanged sayılmaz
};

} // namespace apppulse::ui
