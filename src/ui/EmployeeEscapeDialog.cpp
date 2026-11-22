#include "ui/EmployeeEscapeDialog.h"

#include "ui/UiText.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <exception>
#include <utility>

namespace apppulse::ui {

using namespace apppulse::application;
using namespace apppulse::domain;

EmployeeEscapeDialog::EmployeeEscapeDialog(EscapeCheckService& escapes, std::vector<std::int64_t> moduleIds,
                                           Assumptions assumptions, QWidget* parent)
    : QDialog(parent)
    , escapes_(escapes)
    , moduleIds_(std::move(moduleIds))
    , assumptions_(std::move(assumptions))
{
    setWindowTitle(QStringLiteral("Çalışan ekranı (simülasyon)"));
    resize(720, 460);
    auto* root = new QVBoxLayout(this);

    auto* intro = new QLabel(QStringLiteral(
        "<b>Bu pencere çalışanın kendi ekranını taklit eder.</b> Gerçek üründe bu soru çalışana kendi "
        "ekranında (ör. ERP bildirimi) çıkar; yönetici cevapları kişi bazında görmez, yalnızca toplu sonucu görür. "
        "Prototipte \"giriş\" anonim kodun seçilmesiyle simüle edilir."));
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto* login = new QFormLayout;
    user_ = new QComboBox;
    login->addRow(QStringLiteral("Giriş yapan çalışan (anonim kod):"), user_);
    root->addLayout(login);

    root->addWidget(new QLabel(QStringLiteral("Senin için bekleyen sorular:")));
    list_ = new QListWidget;
    root->addWidget(list_, 1);

    auto* answerRow = new QHBoxLayout;
    answerRow->addWidget(new QLabel(QStringLiteral("Hangi araçla?")));
    tool_ = new QLineEdit(QStringLiteral("Excel"));
    tool_->setMaximumWidth(150);
    answerRow->addWidget(tool_);
    answerRow->addWidget(new QLabel(QStringLiteral("Sistem dışında ne kadar sürdü?")));
    minutes_ = new QDoubleSpinBox;
    minutes_->setRange(0.0, 480.0);
    minutes_->setDecimals(0);
    minutes_->setSuffix(QStringLiteral(" dk"));
    answerRow->addWidget(minutes_);
    answerRow->addStretch(1);
    root->addLayout(answerRow);

    auto* buttons = new QHBoxLayout;
    yes_ = new QPushButton(QStringLiteral("Evet, başka yolla yaptım"));
    no_ = new QPushButton(QStringLiteral("Hayır, başka araç kullanmadım"));
    buttons->addWidget(yes_);
    buttons->addWidget(no_);
    buttons->addStretch(1);
    root->addLayout(buttons);

    status_ = new QLabel;
    status_->setWordWrap(true);
    root->addWidget(status_);

    auto* close = new QDialogButtonBox(QDialogButtonBox::Close);
    close->button(QDialogButtonBox::Close)->setText(QStringLiteral("Kapat"));
    root->addWidget(close);

    connect(close, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(user_, &QComboBox::currentIndexChanged, this, [this](int) { reloadQuestions(); });
    connect(list_, &QListWidget::currentRowChanged, this, [this](int row) {
        const bool valid = row >= 0 && row < static_cast<int>(questions_.size());
        yes_->setEnabled(valid);
        no_->setEnabled(valid);
        if (valid) {
            minutes_->setValue(questions_[static_cast<std::size_t>(row)].estimatedMinutes);
        }
    });
    connect(yes_, &QPushButton::clicked, this, [this] { answer(true); });
    connect(no_, &QPushButton::clicked, this, [this] { answer(false); });

    reloadUsers();
}

void EmployeeEscapeDialog::reloadUsers()
{
    const QString previous = user_->currentText();
    {
        const QSignalBlocker blocker(user_);   // doldururken her eklemede liste yenilenmesin
        user_->clear();
        for (const std::string& code : escapes_.usersWithPending(moduleIds_, assumptions_)) {
            user_->addItem(toQString(code));
        }
        const int index = user_->findText(previous);
        if (index >= 0) {
            user_->setCurrentIndex(index);
        }
    }
    reloadQuestions();
}

void EmployeeEscapeDialog::reloadQuestions()
{
    questions_.clear();
    list_->clear();
    if (user_->count() > 0) {
        // Yalnızca seçili çalışanın soruları: Başkasının sorusu bu ekrana hiç gelmez.
        questions_ = escapes_.pendingFor(moduleIds_, user_->currentText().toStdString(), assumptions_);
    }
    for (const SuspectedEscape& q : questions_) {
        const QString when = formatDate(q.startedAt) + QLatin1Char(' ') + toQString(q.startedAt.toString()).mid(11, 5);
        const QString what = q.reason == SuspicionReason::Abandoned
                                 ? QStringLiteral("hata aldıktan sonra işi sistemde bitirmedin")
                                 : QStringLiteral("hata aldın ve iş beklenenden çok uzun sürdü");
        list_->addItem(QStringLiteral("%1 · %2: %3. Bu işi başka bir yolla mı yaptın?")
                           .arg(when, toQString(q.taskType), what));
    }
    if (questions_.empty()) {
        list_->addItem(QStringLiteral("Bekleyen sorun yok. Teşekkürler!"));
        yes_->setEnabled(false);
        no_->setEnabled(false);
    } else {
        list_->setCurrentRow(0);
    }
}

void EmployeeEscapeDialog::answer(bool confirmed)
{
    const int row = list_->currentRow();
    if (row < 0 || row >= static_cast<int>(questions_.size())) {
        return;
    }
    const SuspectedEscape question = questions_[static_cast<std::size_t>(row)];   // kopya: liste yenilenecek
    const QString tool = tool_->text().trimmed();
    if (confirmed && tool.isEmpty()) {
        status_->setText(QStringLiteral("Lütfen hangi araçla yaptığını yaz."));
        return;
    }
    const QDateTime now = QDateTime::currentDateTime();
    const DateTime answeredAt(now.date().year(), now.date().month(), now.date().day(), now.time().hour(),
                              now.time().minute(), now.time().second());
    try {
        if (confirmed) {
            escapes_.confirm(question.attemptId, question.suspectedEventId, tool.toStdString(), minutes_->value(),
                             answeredAt);
        } else {
            escapes_.deny(question.attemptId, question.suspectedEventId, answeredAt);
        }
    } catch (const std::exception& e) {
        status_->setText(QStringLiteral("Cevap kaydedilemedi: ") + QString::fromUtf8(e.what()));
        return;
    }
    ++answered_;
    status_->setText(confirmed ? QStringLiteral("Cevabın kaydedildi (%1, %2 dk). Teşekkürler!")
                                     .arg(tool, formatNumber(minutes_->value(), 0))
                               : QStringLiteral("Cevabın kaydedildi. Teşekkürler!"));
    reloadUsers();   // bu çalışanın sorusu bittiyse listeden düşer
}

} // namespace apppulse::ui
