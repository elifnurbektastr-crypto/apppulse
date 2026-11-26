#pragma once
// -----------------------------------------------------------------------------
// RankedBarChart - büyükten küçüğe yatay çubuklar, tek renk (Tampon 6b)
// -----------------------------------------------------------------------------
// İlk kullanım: kök nedene göre yıllık kayıp. Soru: "Kayıp en çok nereden geliyor?"
// Neden pasta değil? Dilimlerin açısını karşılaştırmak zordur; aynı tabandan başlayan
// çubukların uzunlukları ise doğrudan karşılaştırılır.
// Neden tek renk? Kök nedenler ayrı "seriler" değil, aynı ölçünün (TL) parçaları;
// renk bir şey anlatmıyorsa farklı renk kullanmak gürültüdür.
//
// Çubuk sayısı az olduğu için HER çubuğun ucunda değeri yazar; bu yüzden ayrıca eksen
// çizgileri yok (aynı bilgiyi iki kez göstermek gereksiz). Kesin değerler yandaki
// tabloda ve ipucunda.
//
// Adı neden "RootCauseChart" değil? Çizim kök nedene özgü değil; ileride başka sıralı
// listeler (modüle göre kayıp gibi) aynı sınıfla çizilebilir.

#include "ui/ChartWidget.h"

#include <algorithm>
#include <vector>

namespace apppulse::ui {

class RankedBarChart : public ChartWidget {
public:
    struct Bar {
        QString label;       // çubuğun solunda: "Teknik hata"
        double value = 0.0;  // çubuk uzunluğu (negatif değer 0 sayılır)
        QString valueText;   // çubuğun ucunda: "87.777 TL · %39"
        QString tooltip;     // fareyle üzerine gelince
    };

    explicit RankedBarChart(QWidget* parent = nullptr);

    // Çubukları değere göre büyükten küçüğe sıralayıp çizer.
    void setBars(std::vector<Bar> bars);
    int preferredHeight() const override { return 60 + 38 * static_cast<int>(std::max<std::size_t>(bars_.size(), 2)); }

protected:
    bool hasData() const override;
    void paintChart(QPainter& painter, const QRectF& area) override;
    QString tooltipAt(const QPointF& position) const override;

private:
    std::vector<Bar> bars_;
    std::vector<QRectF> hitAreas_;   // her çubuğun satırı (ipucu için; çubuktan geniş)
};

} // namespace apppulse::ui
