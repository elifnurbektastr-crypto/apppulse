#include "ui/Theme.h"

#include "ui/ChartWidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <map>

namespace apppulse::ui {

namespace theme {

namespace {

Appearance g_appearance;

// İki rengi karıştırır (t = 0: a, t = 1: b). Vurgu renginin açık/koyu zemindeki yumuşak tonu için.
QColor mix(const QColor& a, const QColor& b, double t)
{
    return QColor::fromRgbF(static_cast<float>(a.redF() + (b.redF() - a.redF()) * t),
                            static_cast<float>(a.greenF() + (b.greenF() - a.greenF()) * t),
                            static_cast<float>(a.blueF() + (b.blueF() - a.blueF()) * t));
}

} // namespace

void applyAppearance(const Appearance& appearance)
{
    g_appearance = appearance;
    const bool dark = appearance.dark;
    kAccent = appearance.accent;
    if (dark) {
        kBackground = QColor(0x14, 0x17, 0x2a);
        kCard = QColor(0x1e, 0x22, 0x38);
        kBorder = QColor(0x2c, 0x31, 0x50);
        kTrack = QColor(0x2a, 0x2f, 0x4a);
        kNav = QColor(0x0f, 0x12, 0x22);
        kText = QColor(0xe7, 0xe9, 0xf3);
        kMuted = QColor(0x98, 0x9e, 0xb8);
        kGray = QColor(0x5a, 0x60, 0x7d);
        kGood = QColor(0x3c, 0xc4, 0x8d);
        kBad = QColor(0xef, 0x6b, 0x6b);
    } else {
        kBackground = QColor(0xf4, 0xf5, 0xfa);
        kCard = QColor(0xff, 0xff, 0xff);
        kBorder = QColor(0xe8, 0xe9, 0xf1);
        kTrack = QColor(0xee, 0xf0, 0xf6);
        kNav = QColor(0x1f, 0x24, 0x40);
        kText = QColor(0x1c, 0x20, 0x33);
        kMuted = QColor(0x8a, 0x8f, 0xa3);
        kGray = QColor(0xc9, 0xcc, 0xd8);
        kGood = QColor(0x1f, 0x9d, 0x6b);
        kBad = QColor(0xd6, 0x45, 0x45);
    }
    // Yumuşak tonlar: rengin zemine doğru karıştırılması (koyu temada zemin koyu olduğu için otomatik koyulaşır).
    kAccentSoft = mix(kAccent, kCard, dark ? 0.75 : 0.88);
    kGoodSoft = mix(kGood, kCard, dark ? 0.75 : 0.87);
    kBadSoft = mix(kBad, kCard, dark ? 0.75 : 0.90);
    kWarnSoft = mix(kAmber, kCard, dark ? 0.75 : 0.85);
    kTealSoft = mix(kTeal, kCard, dark ? 0.75 : 0.87);
    kResolved = mix(kGood, kCard, dark ? 0.35 : 0.45);

    // Eski grafikler (ChartWidget ailesi) da aynı renkleri kullansın.
    chart_colors::kSurface = kCard;
    chart_colors::kTextPrimary = kText;
    chart_colors::kTextSecondary = mix(kText, kMuted, 0.5);
    chart_colors::kMuted = kMuted;
    chart_colors::kGrid = kTrack;
    chart_colors::kBaseline = mix(kTrack, kMuted, 0.4);
    chart_colors::kSeries = kAccent;
}

const Appearance& currentAppearance()
{
    return g_appearance;
}

QString styleSheet()
{
    QString qss = QStringLiteral(R"(
QMainWindow, QWidget#page, QStackedWidget, QDialog, QMessageBox { background: {bg}; }
QWidget { font-family: 'Segoe UI'; font-size: {fs}px; color: {text}; }
QFrame#card { background: {card}; border: 1px solid {border}; border-radius: 14px; }
QFrame#card QLabel, QFrame#card QCheckBox, QFrame#card QRadioButton { background: transparent; border: none; }
QLabel#cardTitle { font-size: {fsCard}px; font-weight: 600; }
QLabel#info { color: {muted}; font-size: {fs}px; }
QLabel#kpiTitle { color: {muted}; font-size: {fsSmall}px; font-weight: 600; }
QLabel#kpiValue { font-size: {fsKpi}px; font-weight: 700; }
QLabel#muted { color: {muted}; font-size: {fsSmall}px; }
QLabel#pageTitle { font-size: {fsTitle}px; font-weight: 700; }
QLabel#pageSubtitle { color: {muted}; font-size: {fsSmall}px; }
QFrame#nav { background: {nav}; border: none; }
QLabel#logo { background: {accent}; color: #ffffff; border-radius: 12px; font-weight: 700; font-size: 15px; }
QToolButton#navButton { color: #8b90b0; background: transparent; border: none; border-radius: 12px;
                        font-family: 'Segoe MDL2 Assets'; font-size: 18px; }
QToolButton#navButton:hover { background: #2c3256; color: #ffffff; }
QToolButton#navButton:checked { background: {accent}; color: #ffffff; }
QComboBox { background: {card}; border: 1px solid {border}; border-radius: 8px; padding: 5px 10px; min-height: 22px; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView { background: {card}; border: 1px solid {border}; selection-background-color: {accentSoft};
                              selection-color: {text}; }
QTableWidget { background: {card}; border: none; gridline-color: {track}; alternate-background-color: {alt};
               selection-background-color: {accentSoft}; selection-color: {text}; }
QTableWidget QLineEdit { background: {card}; color: {text}; }
QHeaderView::section { background: {card}; color: {muted}; border: none; border-bottom: 1px solid {track};
                       padding: 6px; font-weight: 600; }
QTableCornerButton::section { background: {card}; border: none; }
QTabWidget::pane { border: none; }
QTabBar::tab { background: transparent; color: {muted}; padding: 8px 14px; border: none;
               border-bottom: 2px solid transparent; font-weight: 600; }
QTabBar::tab:selected { color: {accent}; border-bottom: 2px solid {accent}; }
QPushButton { background: {accent}; color: #ffffff; border: none; border-radius: 8px; padding: 7px 14px; font-weight: 600; }
QPushButton:hover { background: {accentHover}; }
QPushButton:disabled { background: {gray}; }
QLineEdit { background: {card}; border: 1px solid {border}; border-radius: 8px; padding: 4px 8px; color: {text}; }
QDoubleSpinBox, QSpinBox, QDateEdit { background: {card}; color: {text}; }
QGroupBox { border: none; font-weight: 600; margin-top: 22px; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; left: 0px; padding: 0px 0px 4px 0px; }
QMenuBar { background: {card}; border-bottom: 1px solid {border}; }
QMenuBar::item:selected { background: {accentSoft}; }
QMenu { background: {card}; border: 1px solid {border}; }
QMenu::item:selected { background: {accentSoft}; color: {text}; }
QStatusBar { background: {card}; color: {muted}; border-top: 1px solid {border}; }
QToolTip { background: #1f2440; color: #ffffff; border: none; padding: 6px; }
QProgressBar { border: none; background: {track}; border-radius: 4px; max-height: 8px; min-height: 8px; }
QScrollArea { border: none; background: transparent; }
QCheckBox, QRadioButton { spacing: 8px; }
QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid {muted}; border-radius: 4px; background: {card}; }
QCheckBox::indicator:checked { background: {accent}; border: 1px solid {accent}; }
QTableWidget::indicator { width: 16px; height: 16px; border: 1px solid {muted}; border-radius: 4px; background: {card}; }
QTableWidget::indicator:checked { background: {accent}; border: 1px solid {accent}; }
)");
    const Appearance& a = g_appearance;
    const std::map<QString, QString> tokens = {
        {QStringLiteral("{bg}"), kBackground.name()},
        {QStringLiteral("{card}"), kCard.name()},
        {QStringLiteral("{border}"), kBorder.name()},
        {QStringLiteral("{track}"), kTrack.name()},
        {QStringLiteral("{alt}"), mix(kCard, kTrack, 0.35).name()},
        {QStringLiteral("{nav}"), kNav.name()},
        {QStringLiteral("{text}"), kText.name()},
        {QStringLiteral("{muted}"), kMuted.name()},
        {QStringLiteral("{gray}"), kGray.name()},
        {QStringLiteral("{accent}"), kAccent.name()},
        {QStringLiteral("{accentSoft}"), kAccentSoft.name()},
        {QStringLiteral("{accentHover}"), kAccent.darker(112).name()},
        {QStringLiteral("{fs}"), QString::number(a.fontPx)},
        {QStringLiteral("{fsSmall}"), QString::number(a.fontPx - 1)},
        {QStringLiteral("{fsCard}"), QString::number(a.fontPx + 1)},
        {QStringLiteral("{fsTitle}"), QString::number(a.fontPx + 9)},
        {QStringLiteral("{fsKpi}"), QString::number(a.fontPx + 13)},
    };
    for (const auto& [token, value] : tokens) {
        qss.replace(token, value);
    }
    return qss;
}

} // namespace theme

QString mutedStyle(int extraPx)
{
    return QStringLiteral("color: %1; font-size: %2px;")
        .arg(theme::kMuted.name())
        .arg(theme::currentAppearance().fontPx + extraPx);
}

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
