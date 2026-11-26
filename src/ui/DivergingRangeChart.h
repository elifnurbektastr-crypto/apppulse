#pragma once
// -----------------------------------------------------------------------------
// DivergingRangeChart - sıfırın iki yanına çubuk + belirsizlik aralığı (Tampon 6c)
// -----------------------------------------------------------------------------
// İlk kullanım: sorun başına ilk yıl net fayda. Soru: "Hangi düzeltme kârlı, hangisi
// zararlı ve bundan ne kadar eminiz?"
//
//   - Çubuk: beklenen değer, ortak SIFIR çizgisinden başlar. Artı = mavi, eksi = kırmızı.
//     Bu "yön" (polarite) kodlamasıdır; iki karşıt renk, sıfır nötr gri çizgi.
//     (Renk çifti doğrulama aracıyla ölçüldü: renk körlüğünde de ayırt edilir.)
//   - Çizgi: kötümser … iyimser aralık. Çubuğun üstünden geçer; altında 2 px beyaz
//     "halka" vardır ki mavi/kırmızı üzerinde de görünsün.
//   - Renk tek başına anlam taşımaz: lejant, eksen, sağdaki değer sütunu ve ipucu var.
//
// Satırlar VERİLDİĞİ sırada çizilir (yeniden sıralanmaz): öncelik listesiyle aynı sıra,
// iki görünüm karşılaştırılabilsin.
// Eksen ChartScale ile "yuvarlak" değerlere açılır ve sıfırı her zaman içerir.

#include "ui/ChartWidget.h"

#include <algorithm>
#include <vector>

namespace apppulse::ui {

class DivergingRangeChart : public ChartWidget {
public:
    struct Row {
        QString label;       // solda: "Fatura · Fatura ekranı karmaşık"
        double value = 0.0;  // beklenen (çubuk)
        double low = 0.0;    // kötümser (aralık çizgisinin bir ucu)
        double high = 0.0;   // iyimser (diğer ucu)
        QString valueText;   // sağdaki değer sütunu: "28.106 TL"
        QString tooltip;
    };

    explicit DivergingRangeChart(QWidget* parent = nullptr);

    void setRows(std::vector<Row> rows);
    // Lejant metinleri (artı çubuk, eksi çubuk, aralık çizgisi).
    void setLegend(const QString& positive, const QString& negative, const QString& range);

protected:
    bool hasData() const override;
    void paintChart(QPainter& painter, const QRectF& area) override;
    QString tooltipAt(const QPointF& position) const override;

private:
    double drawLegend(QPainter& painter, const QRectF& area) const;   // kullandığı yüksekliği döndürür

    std::vector<Row> rows_;

public:
    int preferredHeight() const override { return 90 + 40 * static_cast<int>(std::max<std::size_t>(rows_.size(), 2)); }

private:
    std::vector<QRectF> hitAreas_;
    QString positiveLegend_;
    QString negativeLegend_;
    QString rangeLegend_;
};

} // namespace apppulse::ui
