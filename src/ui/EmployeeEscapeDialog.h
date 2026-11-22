#pragma once
// -----------------------------------------------------------------------------
// EmployeeEscapeDialog - "Bu işi başka yolla mı yaptın?" ÇALIŞAN ekranı (simülasyon, Tampon 8)
// -----------------------------------------------------------------------------
// Onaylı tasarım: Soru çalışana aittir. Çalışan YALNIZCA KENDİ sorularını görür ve
// kendisi cevaplar; yönetici paneli kimlik görmez, yalnızca toplu özeti görür.
//
// Gerçek üründe bu soru çalışanın kendi ekranında (ör. ERP bildirimi) çıkar. Prototipte
// ayrı bir pencere o ekranı taklit eder; "giriş" de anonim kodun seçilmesiyle simüle edilir.
//
// Neden ayrı sınıf (MainWindow'un içinde değil)? Yönetici penceresi kimlikli veriye hiç
// dokunmasın: Kimlikli bekleyen liste yalnızca bu pencerede ve yalnızca seçilen kod için alınır.

#include "application/EscapeCheckService.h"
#include "domain/Assumptions.h"

#include <QDialog>

#include <cstdint>
#include <vector>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace apppulse::ui {

class EmployeeEscapeDialog : public QDialog {
public:
    EmployeeEscapeDialog(application::EscapeCheckService& escapes, std::vector<std::int64_t> moduleIds,
                         domain::Assumptions assumptions, QWidget* parent = nullptr);

    // Pencere açıkken verilen cevap sayısı (kapanınca panel yeniden hesaplasın mı?).
    int answeredCount() const { return answered_; }

private:
    void reloadUsers();
    void reloadQuestions();
    void answer(bool confirmed);

    application::EscapeCheckService& escapes_;
    std::vector<std::int64_t> moduleIds_;
    domain::Assumptions assumptions_;
    std::vector<application::SuspectedEscape> questions_;   // seçili çalışanın, listeyle aynı sırada
    int answered_ = 0;

    QComboBox* user_ = nullptr;
    QListWidget* list_ = nullptr;
    QLineEdit* tool_ = nullptr;
    QDoubleSpinBox* minutes_ = nullptr;
    QPushButton* yes_ = nullptr;
    QPushButton* no_ = nullptr;
    QLabel* status_ = nullptr;
};

} // namespace apppulse::ui
