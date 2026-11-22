#pragma once
// -----------------------------------------------------------------------------
// EscapeTab - "Kaçış teyitleri" sekmesi, YÖNETİCİ görünümü (Tampon 16a; içerik Tampon 8)
// -----------------------------------------------------------------------------
// Onaylı tasarım: Yönetici KİMLİK GÖRMEZ. Bu sekme yalnızca iş türü başına toplu özeti
// (EscapeSummary) alır; kullanıcı kodu, tarih-saat ya da tek tek deneme gösterilmez.
// Soruyu çalışan kendi ekranında cevaplar (Dosya -> Çalışan ekranı, simülasyon).
//
// Sekme adı bekleyen soru sayısını söyler ("Kaçış teyitleri (3 bekliyor)"). Ad sekme
// çubuğuna (QTabWidget) aittir; bu parça onu bilmez, yalnızca SAYIYI sinyalle bildirir
// (pendingCountChanged); MainWindow sekme adını günceller. (Observer kalıbı, karar 3.)

#include "application/EscapeCheckService.h"
#include "ui/IDashboardView.h"

#include <QWidget>

class QTableWidget;

namespace apppulse::ui {

class EscapeTab : public QWidget, public IDashboardView {
    Q_OBJECT   // sinyal tanımladığı için gerekli (moc)

public:
    // escapes: sahibi değil (referans); sekmeden uzun yaşamalı (main.cpp'de oluşturulur).
    explicit EscapeTab(const application::EscapeCheckService& escapes, QWidget* parent = nullptr);

    // Seçili modüller dashboard.volumes'tan gelir (filtre: tek modül ya da hepsi).
    void showData(const application::DashboardData& dashboard) override;

signals:
    void pendingCountChanged(int pending);

private:
    const application::EscapeCheckService& escapes_;
    QTableWidget* table_ = nullptr;
};

} // namespace apppulse::ui
