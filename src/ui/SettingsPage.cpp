#include "ui/SettingsPage.h"

#include "ui/Translate.h"

#include "ui/Languages.h"
#include "ui/OverviewPage.h"
#include "ui/Theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

namespace apppulse::ui {

namespace {

QIcon swatch(const QColor& color)
{
    QPixmap pixmap(14, 14);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(QRectF(0, 0, 14, 14), 4, 4);
    return QIcon(pixmap);
}

void selectData(QComboBox* box, const QVariant& value)
{
    const int index = box->findData(value);
    box->setCurrentIndex(index >= 0 ? index : 0);
}

} // namespace

SettingsPage::SettingsPage(AppSettings current, QWidget* parent)
    : QWidget(parent)
    , current_(std::move(current))
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);
    auto* row = new QHBoxLayout;
    row->setSpacing(16);

    // --- Dil ve görünüm --------------------------------------------------------
    Card look = createCard(T("Dil ve görünüm"));
    auto* form = new QFormLayout;
    form->setVerticalSpacing(12);
    language_ = new QComboBox;
    for (const LanguageInfo& lang : availableLanguages()) {
        language_->addItem(lang.nativeName, lang.code);
    }
    selectData(language_, current_.language);
    form->addRow(T("Dil:"), language_);

    theme_ = new QComboBox;
    theme_->addItem(T("Açık"), false);
    theme_->addItem(T("Koyu"), true);
    selectData(theme_, current_.dark);
    form->addRow(T("Tema:"), theme_);

    accent_ = new QComboBox;
    const std::pair<QString, QColor> accents[] = {
        {T("Mor"), QColor(0x6c, 0x5c, 0xe7)},     {T("Mavi"), QColor(0x2f, 0x80, 0xed)},
        {T("Yeşil"), QColor(0x1f, 0x9d, 0x6b)},   {T("Turuncu"), QColor(0xe8, 0x83, 0x3a)},
        {T("Pembe"), QColor(0xd6, 0x45, 0x7f)},   {T("Lacivert"), QColor(0x3b, 0x4a, 0x8f)},
    };
    for (const auto& [name, color] : accents) {
        accent_->addItem(swatch(color), name, color.name());
    }
    selectData(accent_, current_.accent.name());
    form->addRow(T("Vurgu rengi:"), accent_);

    fontSize_ = new QComboBox;
    fontSize_->addItem(T("Küçük"), 12);
    fontSize_->addItem(T("Normal"), 13);
    fontSize_->addItem(T("Büyük"), 15);
    fontSize_->addItem(T("Çok büyük"), 17);
    selectData(fontSize_, current_.fontPx);
    form->addRow(T("Yazı boyutu:"), fontSize_);

    currency_ = new QComboBox;
    for (const QString& symbol : {QStringLiteral("TL"), QStringLiteral("$"), QStringLiteral("€"), QStringLiteral("£")}) {
        currency_->addItem(symbol, symbol);
    }
    selectData(currency_, current_.currency);
    currency_->setToolTip(T("Yalnızca simge değişir: hesaplar, saatlik maliyeti hangi para biriminde girdiyseniz "
                             "o para birimindedir. Kur çevrimi yapılmaz."));
    form->addRow(T("Para birimi:"), currency_);
    look.body->addLayout(form);
    auto* currencyNote = new QLabel(T("Para birimi yalnızca simgeyi değiştirir; kur çevrimi yapılmaz."));
    currencyNote->setWordWrap(true);
    currencyNote->setStyleSheet(mutedStyle());
    look.body->addWidget(currencyNote);
    look.body->addStretch(1);
    row->addWidget(look.frame, 1);

    // --- Genel bakış kartları -----------------------------------------------------
    Card cards = createCard(T("Genel bakışta görünen kartlar"),
                            T("İşareti kaldırılan kart Genel bakış sayfasında gösterilmez. Rakamlar değişmez; "
                               "ilgili ayrıntı diğer sayfalarda durur."));
    auto* grid = new QGridLayout;
    grid->setVerticalSpacing(10);
    int i = 0;
    for (const auto& [id, title] : OverviewPage::cardTitles()) {
        auto* box = new QCheckBox(title);
        box->setChecked(!current_.hiddenCards.contains(id));
        cards_[id] = box;
        grid->addWidget(box, i / 2, i % 2);
        ++i;
    }
    cards.body->addLayout(grid);
    cards.body->addStretch(1);   // başlık üstte kalsın
    row->addWidget(cards.frame, 1);
    root->addLayout(row);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    auto* save = new QPushButton(T("Kaydet ve yeniden başlat"));
    buttons->addWidget(save);
    root->addLayout(buttons);
    root->addStretch(1);

    connect(save, &QPushButton::clicked, this, [this] {
        AppSettings settings = collect();
        settings.save();
        if (onRestart_) {
            onRestart_();
        }
    });
}

AppSettings SettingsPage::collect() const
{
    AppSettings s = current_;
    s.language = language_->currentData().toString();
    s.dark = theme_->currentData().toBool();
    s.accent = QColor(accent_->currentData().toString());
    s.fontPx = fontSize_->currentData().toInt();
    s.currency = currency_->currentData().toString();
    s.hiddenCards.clear();
    for (const auto& [id, box] : cards_) {
        if (!box->isChecked()) {
            s.hiddenCards << id;
        }
    }
    return s;
}

} // namespace apppulse::ui
