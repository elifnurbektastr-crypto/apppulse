#pragma once
// -----------------------------------------------------------------------------
// UiWidgets - panel parçalarının ortak küçük yardımcıları (Tampon 16)
// -----------------------------------------------------------------------------
// Eskiden MainWindow.cpp'nin anonim namespace'indeydi. Ekran parçaları ayrı sınıflara
// taşınınca hepsi aynı tablo/kart/metin yardımcılarını kullanabilsin diye burada.
// Yalnızca görünüm: İş kuralı yok (o application katmanında).

#include "application/DashboardService.h"
#include "application/ScenarioAnalyzer.h"

#include "ui/Translate.h"

#include <QColor>
#include <QString>
#include <QStringList>

class QLabel;
class QTableWidget;
class QTableWidgetItem;

namespace apppulse::ui {

// Tablo hücresi: düz metin (sola yaslı) ve sayı (sağa yaslı). Sahipliği setItem ile tabloya geçer.
QTableWidgetItem* textItem(const QString& text);
QTableWidgetItem* numberItem(const QString& text);

// Salt okunur, satır seçen, dönüşümlü renkli tablo.
QTableWidget* createTable(const QStringList& headers);

// Tampon 21b: Tablo, satırları kadar yüksek olsun (4 satırlık tablo bütün sayfayı kaplamasın).
// En az minRows satırlık yer bırakılır (boş tablo da okunur kalsın). Doldurduktan sonra çağrılır.
void fitTableHeight(QTableWidget* table, int minRows = 3);

// Tablonun altındaki gri, küçük, satır kaydıran açıklama yazısı.
// Tampon 19b: "ⓘ Nasıl okunur?" etiketi; text ipucunda.
QLabel* createNote(const QString& text);

// Gösterge kartı: başlık (küçük), değer (büyük), açıklama (küçük, gri). Değer ve açıklama
// etiketlerini döndürür ki sonradan güncellenebilsinler.
// Sağlamlık etiketinin rengi: sağlam yeşil, varsayıma bağlı turuncu, diğerleri gri.
QColor robustnessColor(application::Robustness robustness);

// Birden çok parçada aynı açıklama (öncelik listesi ve Sorunlar sekmesi).
// Tampon 21e-2: Satır uyarıları ve yıllık hacim kaynağı arayüzde, çevrilebilir kurulur (içlerinde sayı geçtiği
// için hesap katmanının Türkçe metni doğrudan çevrilemez). Mantık application::rowWarnings ile aynıdır.
QString rowWarningTextUi(const application::DashboardRow& row);
QString volumeSourceUi(const application::AnnualVolume& volume);

QString unseparatedTooltip();   // Tampon 13 (S2): "Kayıp ayrıştırılamadı"
QString adjustedTooltip();      // Tampon 15 (S3): "Karşılaştırmalı tahminle düzeltildi"

} // namespace apppulse::ui
