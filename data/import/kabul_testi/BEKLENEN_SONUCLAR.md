# Kabul testi — beklenen sonuçlar

Bu klasördeki veri **gürültüsüzdür**: Her iş türünün süresi sabittir ve 1 Eylül – 30 Kasım 2026 arasında **her gün**
(hafta sonu dahil) aynı 21 iş yapılır. Böylece her rakam elle hesaplanabilir. Proje bu testi ancak **hiçbir rakamda
sapma yoksa** geçer. Aynı kontrol otomatik olarak da yapılır: `tests/infrastructure/AcceptanceDataTest.cpp`.

## Ön koşul

Varsayımlar demo varsayılanlarında olmalı: **saatlik maliyet 300 TL, yavaşlık eşiği 1,33, güven payı ±0,10, otomatik
ölçüm 0,90, çalışan bildirimi 0,60**. İçe aktarma, varsayımları o an paneldeki kurumdan kopyalar; demo varsayımlarını
değiştirdiysen önce Dosya → Demo verisini yeniden oluştur (bu, içe aktarılmış verileri de siler).

## Adımlar

1. Panelde Dosya → **CSV'den veri yükle…** (Ctrl+O) → `kabul_testi` klasörünü seç → **Klasör Seç**.
2. Sonuç penceresi ve ekran aşağıdaki tablolarla karşılaştırılır.
3. Modül filtresinden **Depo** ve **Satış** seçilip ayrıca bakılır.
4. Bitince Dosya → **Demo verisine dön**.

Panel TL'leri kuruşsuz gösterir; ",5" ile biten değerler yukarı yuvarlanmış görünebilir (ör. 41.062,5 → 41.063 TL).

## Verinin kurgusu (her gün)

| Modül / iş türü | Adet | Süre | Sorun | Ne sınanıyor? |
|---|---|---|---|---|
| Depo / mal_kabul | 6 | 15 dk | — | Beklenen süre = temizlerin medyanı **15 dk**, eşik 19,95 dk |
| | 2 | 27 dk | Barkod okuma hatası | Ölçülen kayıp: 27 − 15 = **12 dk** |
| | 1 | 27 dk | Barkod okuma hatası + Bildirim penceresi | **S2**: kayıp tamamen Barkod'a (Bildirim'in tek başına etkisi 0) |
| | 2 | 15 dk | Bildirim penceresi | Etkisiz sorun: yavaş değil |
| Satış / teklif_hazirlama | 6 | 20 dk | — | Beklenen süre = **20 dk** (eşik 26,6 dk) |
| | 1 | 40 dk | — (olaysız) | **Sınıflandırılmamış** kayıp: 20 dk |
| | 2 | 24 dk | Fiyat ekranı yavaş | **S3**: eşiğin altında (ölçülen 0); karşılaştırmalı tahminle eklenir |
| | 1 | 50 dk, BAŞKA_YOLDA, Excel 20 dk | Rapor dışa aktarılamıyor | **Kaçış**: 30 dk kayıp, hata ve kaçış olayına eşit (0,9 ve 0,6) |

Kasım (30 gün) toplamları: Barkod 1.080 dk ölçülen · Fiyat 240 dk tahmin · Rapor 900 dk ölçülen · sınıflandırılmamış 600 dk.
Yıl çarpanı: hacim sabit olduğu için tam **365 / 30 = 12,1667**.

## İçe aktarma penceresi

- `1911 deneme, 2 modül, 4 sorun` (varsayılanla oluşturulan yok)
- Kurum: `CSV: kabul_testi` (daha önce yüklendiyse `(2)` eki) · Analiz dönemi: **01.11.2026 – 30.11.2026**
- Başlık şeridi: `CSV: kabul_testi · İçe aktarılan uygulama · Dönem: 01.11.2026 – 30.11.2026 · Kaynak: CSV (kabul_testi)`,
  "SİMÜLE VERİ" yazmaz.

## Gösterge kartları (Tüm modüller)

| Kart | Beklenen | Hesap |
|---|---|---|
| Yıllık kayıp | **146.182,5 TL** | (4.860 + 1.080 + 3.375 + 2.700) × 12,1667 |
| Senaryo aralığı | **129.027,5 – 163.337,5 TL** | katsayılar −/+ 0,10 |
| Not satırı | `Yıllık hacim modül başına` | (uyarı yok: hacim sabit) |
| Dönem kaybı | **47,0 saat** | 2.820 dk |
| Veri güvenilirliği | **Ölçüm %91 · Ağırlık %85** | 2.580 / 2.820 · 12.015 / 14.100 |
| Sınıflandırılmamış (yıllık) | **32.850 TL** | 600 dk × 5 TL × 0,9 × 12,1667 |
| Yatırım sızıntısı | **—** | yatırım tutarı boş |

## Öncelik listesi (Net fayda sırası)

| # | Durum | Sorun | Yıllık kayıp | Oran | Maliyet | Net fayda | Senaryo aralığı | Sağlamlık | Geri ödeme | Uyarı |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | ÖNERİLİR | Rapor dışa aktarılamıyor | 41.062,5 | 0,70 | 10.000 | **18.743,75** | 7.793,75 … 31.883,75 | Sağlam | **4,2 ay** | — |
| 2 | ÖNERİLİR | Barkod okuma hatası | 59.130 | 0,60 | 20.000 | **15.478** | 1.024 … 32.560 | Sağlam | **6,8 ay** | — |
| 3 | ÖNERİLİR | Fiyat ekranı yavaş | 13.140 | 0,50 | 6.000 | **570** | −2.496 … 4.220 | Varsayıma bağlı | **11,0 ay** | Karşılaştırmalı tahminle düzeltildi (+13.140 TL/yıl) |
| 4 | önerilmez | Bildirim penceresi | **0** | 0,50 | 2.000 | **−2.000** | −2.000 … −2.000 | Kârlı değil | geri ödenmez | — |

"Geri ödeme süresi" sıralamasında sıra: Rapor (4,2) → Barkod (6,8) → Fiyat (11,0) → Bildirim.

## Sekmeler

**Sorunlar (yıllık kayba göre):** Barkod 59.130 (öncelikte 2.) · Rapor 41.062,5 (1.) · Fiyat 13.140 (3.) · Bildirim 0 (4.).
Karşılaştırmalı kontrol: Barkod **Tutarlı 1,00** · Rapor **Tutarlı 1,00** · Fiyat **Atama düşük olabilir 0,00**
(düzeltme öncesi sonuç; ipucunda "Eklenen: 13.140 TL/yıl") · Bildirim kayıp almadığı için kontrol yapılmaz.

**Kök nedene göre kayıp:** Teknik hata **72.270 TL** (%64, 2 sorun) · Süreç uyumsuzluğu **41.062,5 TL** (%36, 1 sorun) ·
Kullanım zorluğu 0 (%0, 1 sorun) · Eğitim eksiği 0. Alt satır: "teknik olmayan pay: **%36**".

**Önce / sonra:** iyileştirme yok. **Kaçış teyitleri:** cevap bekleyen soru yok (sekme adında sayı yok).

## Modül filtresi

| Filtre | Yıllık kayıp | Kart notu |
|---|---|---|
| Depo | **59.130 TL** (2 sorun) | `Yıllık hacim: 4.015 iş (91 günlük geçmişin ortalaması × 365)` |
| Satış | **87.052,5 TL** (2 sorun) | `Yıllık hacim: 3.650 iş (91 günlük geçmişin ortalaması × 365)` |

## Bir rakam tutmazsa

Önce ön koşulu (varsayımlar) kontrol et. Tutuyorsa farkı not et: Otomatik test (`AcceptanceDataTest`) aynı rakamları
denetler; ikisi ayrışırsa sorun paneldedir, ikisi de tutmazsa hesap kodundadır.
