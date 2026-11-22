#pragma once
// -----------------------------------------------------------------------------
// UiWidgets - panel parçalarının ortak küçük yardımcıları (Tampon 16)
// -----------------------------------------------------------------------------
// Eskiden MainWindow.cpp'nin anonim namespace'indeydi. Ekran parçaları ayrı sınıflara
// taşınınca hepsi aynı tablo/kart/metin yardımcılarını kullanabilsin diye burada.
// Yalnızca görünüm: İş kuralı yok (o application katmanında).

#include "application/ScenarioAnalyzer.h"

#include <QColor>
#include <QString>
#include <QStringList>

class QHBoxLayout;
class QLabel;
class QTableWidget;
class QTableWidgetItem;

namespace apppulse::ui {

// Tablo hücresi: düz metin (sola yaslı) ve sayı (sağa yaslı). Sahipliği setItem ile tabloya geçer.
QTableWidgetItem* textItem(const QString& text);
QTableWidgetItem* numberItem(const QString& text);

// Salt okunur, satır seçen, dönüşümlü renkli tablo.
QTableWidget* createTable(const QStringList& headers);

// Tablonun altındaki gri, küçük, satır kaydıran açıklama yazısı.
QLabel* createNote(const QString& text);

// Gösterge kartı: başlık (küçük), değer (büyük), açıklama (küçük, gri). Değer ve açıklama
// etiketlerini döndürür ki sonradan güncellenebilsinler.
struct CardLabels {
    QLabel* value;
    QLabel* note;
};
CardLabels addCard(QHBoxLayout* row, const QString& title, const QString& note);

// Sağlamlık etiketinin rengi: sağlam yeşil, varsayıma bağlı turuncu, diğerleri gri.
QColor robustnessColor(application::Robustness robustness);

// Birden çok parçada aynı açıklama (öncelik listesi ve Sorunlar sekmesi).
QString unseparatedTooltip();   // Tampon 13 (S2): "Kayıp ayrıştırılamadı"
QString adjustedTooltip();      // Tampon 15 (S3): "Karşılaştırmalı tahminle düzeltildi"

} // namespace apppulse::ui
