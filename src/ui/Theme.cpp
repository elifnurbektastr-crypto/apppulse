#include "ui/Theme.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace apppulse::ui {

namespace theme {

QString styleSheet()
{
    return QStringLiteral(R"(
QMainWindow, QWidget#page, QStackedWidget { background: #f4f5fa; }
QWidget { font-family: 'Segoe UI'; font-size: 13px; color: #1c2033; }
QFrame#card { background: #ffffff; border: 1px solid #e8e9f1; border-radius: 14px; }
QFrame#card QLabel { background: transparent; border: none; }
QLabel#cardTitle { font-size: 14px; font-weight: 600; }
QLabel#info { color: #a3a7b8; font-size: 13px; }
QLabel#kpiTitle { color: #8a8fa3; font-size: 12px; font-weight: 600; }
QLabel#kpiValue { font-size: 26px; font-weight: 700; }
QLabel#muted { color: #8a8fa3; font-size: 12px; }
QLabel#pageTitle { font-size: 22px; font-weight: 700; }
QLabel#pageSubtitle { color: #8a8fa3; font-size: 12px; }
QFrame#nav { background: #1f2440; border: none; }
QLabel#logo { background: #6c5ce7; color: #ffffff; border-radius: 12px; font-weight: 700; font-size: 15px; }
QToolButton#navButton { color: #8b90b0; background: transparent; border: none; border-radius: 12px;
                        font-family: 'Segoe MDL2 Assets'; font-size: 18px; }
QToolButton#navButton:hover { background: #2c3256; color: #ffffff; }
QToolButton#navButton:checked { background: #6c5ce7; color: #ffffff; }
QComboBox { background: #ffffff; border: 1px solid #e3e5ee; border-radius: 8px; padding: 5px 10px; min-height: 22px; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView { background: #ffffff; border: 1px solid #e3e5ee; selection-background-color: #eeecfd;
                              selection-color: #1c2033; }
QTableWidget { background: #ffffff; border: none; gridline-color: #eef0f6; alternate-background-color: #fafbfe;
               selection-background-color: #eeecfd; selection-color: #1c2033; }
QHeaderView::section { background: #ffffff; color: #8a8fa3; border: none; border-bottom: 1px solid #eef0f6;
                       padding: 6px; font-weight: 600; }
QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; color: #8a8fa3; padding: 8px 14px; border: none;
               border-bottom: 2px solid transparent; font-weight: 600; }
QTabBar::tab:selected { color: #6c5ce7; border-bottom: 2px solid #6c5ce7; }
QPushButton { background: #6c5ce7; color: #ffffff; border: none; border-radius: 8px; padding: 7px 14px; font-weight: 600; }
QPushButton:hover { background: #5b4bd6; }
QPushButton:disabled { background: #c9cce0; }
QLineEdit { background: #ffffff; border: 1px solid #e3e5ee; border-radius: 8px; padding: 4px 8px; }
QGroupBox { border: none; font-weight: 600; margin-top: 22px; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 0px; padding: 0px 0px 4px 0px; }
QMenuBar { background: #ffffff; border-bottom: 1px solid #e8e9f1; }
QMenuBar::item:selected { background: #eeecfd; }
QMenu { background: #ffffff; border: 1px solid #e3e5ee; }
QMenu::item:selected { background: #eeecfd; color: #1c2033; }
QStatusBar { background: #ffffff; color: #8a8fa3; border-top: 1px solid #e8e9f1; }
QToolTip { background: #1f2440; color: #ffffff; border: none; padding: 6px; }
QProgressBar { border: none; background: #eef0f6; border-radius: 4px; max-height: 8px; min-height: 8px; }
QScrollArea { border: none; background: transparent; }
)");
}

} // namespace theme

Card createCard(const QString& title, const QString& info)
{
    Card card;
    card.frame = new QFrame;
    card.frame->setObjectName(QStringLiteral("card"));
    auto* outer = new QVBoxLayout(card.frame);
    outer->setContentsMargins(18, 14, 18, 14);
    outer->setSpacing(10);
    auto* header = new QHBoxLayout;
    header->setSpacing(6);
    card.title = new QLabel(title);
    card.title->setObjectName(QStringLiteral("cardTitle"));
    header->addWidget(card.title);
    card.info = new QLabel(QStringLiteral("ⓘ"));
    card.info->setObjectName(QStringLiteral("info"));
    card.info->setToolTip(info);
    card.info->setVisible(!info.isEmpty());
    card.info->setCursor(Qt::WhatsThisCursor);
    header->addWidget(card.info);
    header->addStretch();
    outer->addLayout(header);
    card.body = new QVBoxLayout;
    card.body->setSpacing(8);
    outer->addLayout(card.body, 1);
    return card;
}

void setChip(QLabel* chip, const QString& text, const QColor& foreground, const QColor& background)
{
    chip->setText(text);
    chip->setStyleSheet(QStringLiteral("QLabel { color: %1; background: %2; border-radius: 9px; padding: 2px 8px;"
                                       " font-size: 11px; font-weight: 600; }")
                            .arg(foreground.name(), background.name()));
    chip->setVisible(!text.isEmpty());
}

QLabel* createChip(const QString& text, const QColor& foreground, const QColor& background)
{
    auto* chip = new QLabel;
    chip->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    setChip(chip, text, foreground, background);
    return chip;
}

QLabel* createIconBadge(const QString& glyph, const QColor& foreground, const QColor& background)
{
    auto* badge = new QLabel(glyph);
    badge->setAlignment(Qt::AlignCenter);
    badge->setFixedSize(30, 30);
    badge->setStyleSheet(QStringLiteral("QLabel { font-family: '%1'; font-size: 14px; color: %2; background: %3;"
                                        " border-radius: 15px; }")
                             .arg(theme::kIconFont, foreground.name(), background.name()));
    return badge;
}

} // namespace apppulse::ui
