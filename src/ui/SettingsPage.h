#pragma once
// -----------------------------------------------------------------------------
// SettingsPage - "Ayarlar" (Tampon 21e): dil, görünüm, para birimi, Genel bakış kartları
// -----------------------------------------------------------------------------
// "Kaydet ve yeniden başlat": tercih %APPDATA%\AppPulse\Panel.ini'ye yazılır, panel kendini yeniden açar.
// Neden yeniden başlatma? Dil ve tema her pencere parçasının metnini ve rengini değiştirir; açık pencerede
// hepsini tek tek güncellemek yerine yeniden açmak hem basit hem hatasızdır (gösterilen veri kaynağı korunur).

#include "ui/AppSettings.h"

#include <QWidget>

#include <functional>
#include <map>

class QCheckBox;
class QComboBox;

namespace apppulse::ui {

class SettingsPage : public QWidget {
public:
    explicit SettingsPage(AppSettings current, QWidget* parent = nullptr);

    // "Kaydet ve yeniden başlat" (ayar kaydedildikten sonra çağrılır).
    void setOnRestart(std::function<void()> handler) { onRestart_ = std::move(handler); }

private:
    AppSettings collect() const;

    AppSettings current_;
    QComboBox* language_ = nullptr;
    QComboBox* theme_ = nullptr;
    QComboBox* accent_ = nullptr;
    QComboBox* fontSize_ = nullptr;
    QComboBox* currency_ = nullptr;
    std::map<QString, QCheckBox*> cards_;
    std::function<void()> onRestart_;
};

} // namespace apppulse::ui
