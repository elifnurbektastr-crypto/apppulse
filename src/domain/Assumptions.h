#pragma once
// -----------------------------------------------------------------------------
// Assumptions - hesaplamalarda kullanılan, yöneticinin değiştirebileceği varsayımlar
// -----------------------------------------------------------------------------
// Karar 3: Saatlik maliyet, güven katsayıları ve eşikler bilimsel sabit DEĞİL,
// ayarlanabilir varsayımdır. Bu yüzden kodun içine gömülü sayılar yerine tek bir
// nesnede toplanır; her hesap bu nesneyi parametre olarak alır. Böylece:
//   - Bir rapordaki rakamın hangi varsayımla üretildiği gösterilebilir (Bölüm 7.8),
//   - Varsayım değişince tüm rakamlar tutarlı biçimde yeniden hesaplanır (Bölüm 7).
//
// Veritabanı karşılığı: 'assumption' ve 'confidence_weight' tabloları.
// Doğrulama kuralları şemadaki CHECK kısıtlarıyla birebir aynıdır. Neden iki
// yerde? Veri yalnızca veritabanından gelmiyor (simülatör, UI, testler); geçersiz
// bir Assumptions nesnesi hiçbir yoldan oluşamamalı.
//
// Neden kurucu yerine doğrulamalı setter'lar?
//   Altı alanın hepsi double. Altı parametreli bir kurucuda sırayı karıştırmak
//   (Assumptions(300, 1.33, 5, ...)) derleyicinin yakalayamayacağı bir hatadır.
//   setSlownessThreshold(1.5) ise ne yaptığını kendisi söyler.
//
// Neden "struct + public alan" değil?
//   O zaman herkes slownessThreshold = 0.2 yazabilirdi; kural denetlenemezdi.
//   Alanlar private, değişiklik yalnızca kuralı denetleyen setter'dan geçer.

#include "domain/Enums.h"

#include <map>

namespace apppulse::domain {

class Assumptions {
public:
    // --- Varsayılan değerler (data/schema.sql ile aynı) ---------------------------
    // static constexpr: Sınıfa ait, derleme zamanında bilinen sabitler.
    // Testler ve ileride "varsayılana dön" düğmesi buradan okuyabilir.
    static constexpr double kDefaultMinutesPerRetry   = 5.0;
    static constexpr double kDefaultSlownessThreshold = 1.33;   // beklenenden ~1/3 yavaş
    static constexpr double kDefaultConfidenceDelta   = 0.1;
    static constexpr double kDefaultOutlierMaxMinutes = 480.0;  // 8 saat (bir iş günü)

    // Varsayılan güven katsayıları. Otomatik ve çalışan bildirimi PROJE_OZETI'nden;
    // diğer ikisi onaylanmış varsayım (yönetici tahmini en düşük, doğrulanmış tam güven).
    static constexpr double kDefaultWeightOtomatik         = 0.9;
    static constexpr double kDefaultWeightCalisanBildirimi = 0.6;
    static constexpr double kDefaultWeightYoneticiTahmini  = 0.5;
    static constexpr double kDefaultWeightDogrulanmis      = 1.0;
    // Tampon 8 (onaylı): Teyitsiz şüpheli kaçış en düşük güvenle girer; çalışan bildiriminin
    // (0,6) ve yönetici tahmininin (0,5) altında.
    static constexpr double kDefaultWeightSupheliKacis     = 0.3;

    // Saatlik maliyet için varsayılan YOK: şirkete göre değişir ve uydurma bir
    // rakam bütün TL hesaplarını yanıltır. Bu yüzden oluştururken zorunlu.
    // "explicit": Assumptions a = 300.0; gibi örtük dönüşümü engeller.
    // Bir sayının sessizce "varsayımlar nesnesine" dönüşmesi kafa karıştırırdı.
    explicit Assumptions(double hourlyCost);

    // --- Okuma (getter) ------------------------------------------------------------
    // const: Bu fonksiyonlar nesneyi değiştirmez; const Assumptions& üzerinden
    // çağrılabilirler. Hesap servisleri varsayımları hep const referansla alacak.
    double hourlyCost() const { return hourlyCost_; }                 // TL / saat
    double minutesPerRetry() const { return minutesPerRetry_; }       // yedek tahmin
    double slownessThreshold() const { return slownessThreshold_; }   // çarpan, >= 1
    double confidenceDelta() const { return confidenceDelta_; }       // senaryo payı
    double outlierMaxMinutes() const { return outlierMaxMinutes_; }   // dk
    double confidenceWeight(DataSource source) const;                 // 0-1

    // --- Değiştirme (setter) ----------------------------------------------------------
    // Her biri kuralı denetler; uymayan değerde DomainError fırlatır ve eski
    // değer AYNEN korunur (önce doğrula, sonra ata).
    void setHourlyCost(double value);          // >= 0
    void setMinutesPerRetry(double value);     // >= 0
    void setSlownessThreshold(double value);   // >= 1 (beklenenden hızlı "yavaş" olamaz)
    void setConfidenceDelta(double value);     // 0 - 0,5
    void setOutlierMaxMinutes(double value);   // > 0
    void setConfidenceWeight(DataSource source, double weight);   // 0 - 1

private:
    double hourlyCost_;
    double minutesPerRetry_   = kDefaultMinutesPerRetry;
    double slownessThreshold_ = kDefaultSlownessThreshold;
    double confidenceDelta_   = kDefaultConfidenceDelta;
    double outlierMaxMinutes_ = kDefaultOutlierMaxMinutes;

    // Neden std::map? Kaynağa göre arama yapıyoruz ve okunuşu açık:
    // weights_[DataSource::Otomatik]. Dört elemanlık bir haritada hız farkı önemsiz.
    // Alternatif: std::array<double, 4> ve enum'u indekse çevirmek. Daha hızlı ama
    // enum sırasına bağımlı ve kırılgan.
    std::map<DataSource, double> confidenceWeights_;
};

} // namespace apppulse::domain
