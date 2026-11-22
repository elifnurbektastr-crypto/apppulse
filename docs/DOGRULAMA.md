# AppPulse — Yöntemin Doğrulama Deneyi

> **Neden bu deney?** Demo simülatörü, kaybı sorunlara atayan kuralın varsaydığı mekanizmayla veri üretir. Bu yüzden
> demoda sistem hep "doğru" çıkar; rakamlar kendi kendini doğrular. Gerçekten sınamak için **gerçek kaybı bilinen**
> veri setleri üretildi ve kuralın varsayımları **bilerek** bozuldu.
>
> Program: `build\src\validation\Debug\apppulse_validation.exe [tohum]` (kaynak: `src/validation/`).
> Bulguları sabitleyen testler: `tests/validation/ValidationScenariosTest.cpp`.

## Nasıl çalışıyor?

- Üretici her denemenin **gerçekte** hangi sorundan kaç dakika kaybettiğini kaydeder ("gerçek kayıp"). AppPulse bunu
  bilmez; yalnızca sistemin göreceği veriyi (süreler ve hata olayları) görür.
- Her senaryo bellekteki ayrı bir SQLite veritabanında, **ürünün gerçek hesap zinciriyle** çalışır: depolar, medyan
  beklenen süre, kayıp ölçme ve atama, karşılaştırmalı kontrol. Demo verisine ve panele dokunmaz.
- Dönem: 1 Ekim – 30 Kasım iş günleri; analiz Kasım. Saatlik maliyet 300 TL.
- Karşılaştırma **ağırlıksız** dakika ve TL ile yapılır. Gerçek kaybın bir "güveni" yoktur; güven katsayıları kıyası bozardı.
- Sabit tohum (2026): her çalıştırmada aynı sonuç. Her senaryonun kendi tohumu vardır; biri değişince diğerleri kaymaz.

## Sonuçlar (tohum 2026)

| Senaryo | Neyi sınar? | Gerçek | AppPulse | Hata | Karşılaştırmalı kontrol | Yakaladı mı? |
|---|---|---|---|---|---|---|
| **S0** Temel | Kod doğru mu? | 64.153 / 38.926 TL/yıl | 65.276 / 38.787 TL/yıl | **+%2 / %0** | Tutarlı (1,00 / 1,02) | — (hata yok) |
| **S1** Zor iş yanlılığı | Hata ile işin zorluğu karışıyor mu? | 33.425 TL/yıl | 66.096 TL/yıl | **+%98** | **Tutarlı** (0,88) | **Hayır** |
| **S1b** Aynısı + iş büyüklüğü (düzeltme) | Büyüklük toplanırsa şişme azalır mı? | 36.892 TL/yıl | 49.748 TL/yıl | **+%35** | Tutarlı (1,06) | Kalan yanlılığı görmez |
| **S2** A sorunu — önce | Eşit bölme | 50.639 TL/yıl | 30.953 TL/yıl | **−%39** | Atama düşük olabilir (0,60) | Sorunu sezer |
| **S2** B sorunu (etkisiz) — önce | Eşit bölme | **0 TL** | **20.537 TL/yıl** | hiç olmayan kayıp | Atama düşük olabilir (0,45) | **Yanıltıcı** (yön yanlış) |
| **S2** A sorunu — düzeltme sonrası | Tek başına etkiye göre bölme | 50.639 TL/yıl | 51.489 TL/yıl | **+%2** | Tutarlı (1,01) | — |
| **S2** B sorunu — düzeltme sonrası | Tek başına etkiye göre bölme | **0 TL** | **0 TL** | — | (kaybı yok, raporda yer almaz) | — |
| **S3** Hafif yavaşlatma | Yavaşlık eşiği (1,33) | 33.169 TL/yıl | 6.530 TL/yıl | **−%80** | **Atama düşük olabilir** (0,21) | **Evet** |
| **S4** Mevsimsellik — önce | Bir aydan yıllıklandırma (× 365 / 30) | 61.693 TL/yıl | 115.126 TL/yıl | **+%87** | Tutarlı (1,00) | Hayır (atama hatası değil) |
| **S4** — düzeltme sonrası | Hacme göre, 2 aylık geçmiş | 61.693 TL/yıl | 86.277 TL/yıl | **+%40** | Tutarlı (1,00) | "Dönem tipik olmayabilir" uyarısı (1,97 kat) |
| **S4b** Aynısı + 1 yıllık geçmiş | Hacme göre, son 365 gün | 56.748 TL/yıl | 58.701 TL/yıl | **+%3** | Tutarlı (0,98) | — |
| **S4c** Aynısı + elle yıllık hacim | Hacme göre, elle girilen | 61.693 TL/yıl | 61.506 TL/yıl | **%0** | Tutarlı (1,00) | — |

## Senaryolar ve yorumları

### S0 — Temel: kod doğru
Hata işi 2–4 tekrar × 4–7 dk uzatır; demo simülatörünün mekanizması budur. AppPulse gerçeği **%2** hata payıyla
buluyor; iki sorunun sırası doğru. **Sonuç:** Hesap zinciri, varsayımları sağlandığında doğru çalışıyor.

### S1 — Zor iş yanlılığı: en tehlikeli zayıflık
İşlerin %30'u gizlice zordur: hatasız da 1,8 kat uzun sürer. Zor işte hata olasılığı %50, kolayda %10. Hata gerçekte
yalnızca 6 dk ekler. AppPulse'un beklenen süresi çoğu kolay işten gelen temiz denemelerden çıkar; hatalı denemelerin
çoğu ise zor işlerdir. Bu yüzden işin zorluğu da hataya yazılır ve kayıp **neredeyse iki kat** çıkar.

Karşılaştırmalı kontrol **"tutarlı"** der, çünkü o da aynı "hatalı ↔ hatasız" karşılaştırmasına dayanır. İki yöntem
aynı yanlılığı taşıyınca birlikte yanılır.

**Sonuç:** "Tutarlı" etiketi **doğruluk garantisi değildir**; yalnızca iki yöntemin aynı şeyi söylediğini gösterir.

**Düzeltme (Tampon 12) ve S1b:** Denemeye isteğe bağlı bir **iş büyüklüğü** alanı (ör. kalem sayısı) eklendi. Büyüklük
varsa beklenen süre ve karşılaştırmalı kontrol büyüklük gruplarının içinde hesaplanır; büyük iş büyük işlerle
karşılaştırılır (`docs/VARSAYIMLAR.md`, Bölüm 2). S1b, S1'in aynısıdır; tek fark sistemin büyüklüğü görmesidir.
Büyüklük zorluğa kusurlu biçimde yansır: kolay işler 1–6, zor işler 5–12 kalem (5–6 örtüşür).

- Şişme **+%98'den +%35'e** indi.
- Sıfırlanmadı, çünkü büyüklük zorluğun yalnızca yaklaşık bir göstergesi. Kontrol de kalan yanlılığı görmüyor.
- Büyüklük bilgisi toplanmazsa (S1) sorun aynen sürer: **bu düzeltme veri gerektirir.**
- Daha iyi bir gösterge (ör. tutar ve kalem sayısı birlikte) yanlılığı daha da azaltır.

### S2 — Aynı işte iki sorun: eşit bölme yanıltıyor
A sorunu 10 dk yavaşlatır. B sorunu (ör. bir uyarı penceresi) A ile birlikte %80 görülür, tek başına %5; B hiç
yavaşlatmaz. Kural kaybı olaylara eşit böldüğü için A'nın kaybının bir kısmı B'ye yazılır: **B'ye yılda 20.537 TL
hiç olmayan kayıp**, A ise %39 eksik.

Karşılaştırmalı kontrol ikisine de "atama düşük olabilir" der. Bir şeylerin yanlış olduğunu sezer, ama B için yön
yanlıştır: B'nin gerçek kaybı 0, atanan değil. Sebep, B'nin hatalı denemelerinin çoğunda A'nın da olması: B'nin
"hatalı grubu" aslında A'nın etkisini ölçer.

**Sonuç:** Birlikte görülen sorunlarda ne eşit bölme ne de basit karşılaştırma tek başına güvenilir. Kontrolün uyarısı
"buraya bak" demektir, "doğrusu şu" değil.
**Ne yapılabilir?** Yalnızca B'nin görüldüğü (A'sız) denemelerle ayrı bir karşılaştırma yapılabilir; ya da kayıp,
olay sayısına göre değil, her sorunun tek başına görüldüğü denemelerdeki etkisine göre bölünebilir (regresyon benzeri).

**Düzeltildi (Tampon 13):** Kayıp artık her sorunun **tek başına** görüldüğü denemelerdeki ortalama kayba göre
paylaştırılıyor (`docs/VARSAYIMLAR.md` Bölüm 5). B tek başına görüldüğü denemelerde (%5) yavaşlatmadığı için pay
almıyor: **A −%39 → +%2, B 20.537 TL → 0 TL**; kayıp sırası gerçekle aynı. Bu, S2 verisinde A ve B'nin bazen **ayrı**
görülmesi sayesinde mümkün. İkisi **hep** birlikte görülseydi (ör. `data/elle_test.sql` B bölümü) hiçbir yöntem
ayıramazdı; o zaman sistem kaybı eşit böler ama satırı **"Kayıp ayrıştırılamadı (birlikte görülüyor)"** diye işaretler,
karşılaştırmalı kontrol de "Belirsiz" der. Yani düzeltme her durumu çözmez, çözemediği durumu **görünür** yapar.

### S3 — Hafif yavaşlatma: kontrolün asıl değeri
Hata işi yalnızca %20 uzatır (20 dk → 24 dk). Yavaşlık eşiği 1,33 olduğu için çoğu hatalı deneme "yavaş değil"
sayılır ve ölçülen kaybı 0 olur. AppPulse kaybın **%80'ini kaçırır**.

Karşılaştırmalı kontrol bunu açıkça yakalar: **"atama düşük olabilir"**, oran 0,21. Hatalı denemelerin medyanı
hatasızlardan belirgin biçimde uzun, ama atanan kayıp çok az.

**Sonuç:** Kontrol, eşiğin gizlediği yaygın ve hafif kaybı ortaya çıkarıyor; tasarlandığı işi yapıyor.
**Ne yapılabilir?** "Atama düşük" çıkan iş türlerinde yavaşlık eşiği düşürülebilir ya da o iş türü için karşılaştırmalı
tahmin raporlanabilir.

### S4 — Mevsimsellik: yıllıklandırma şişiriyor
Kasım yoğun aydır: Ekim'de günde 10, Kasım'da günde 20 deneme; yılın diğer 11 ayı Ekim gibi. Gerçek yıllık kayıp
Kasım kaybının 6,5 katıdır (1 + 11 × 0,5). AppPulse ise Kasım'ı × 365 / 30 ≈ 12,2 ile yıllıklandırır: **%87 fazla**.

Atama doğru olduğu için karşılaştırmalı kontrol "tutarlı" der; bu bir atama hatası değil.

**Sonuç:** Bir aylık veriden yıllık rakam, o ay tipik değilse yanıltır.
**Ne yapılabilir?** En az bir yıllık gözlem, ya da yıllıklandırmayı iş hacmine göre yapmak (deneme başına kayıp × yıllık
beklenen deneme sayısı).

**Düzeltildi (Tampon 14):** Yıllık kayıp artık **iş başına kayıp × yılda kaç iş** (`docs/VARSAYIMLAR.md` Bölüm 4).
Yıllık iş sayısı elle girilmişse o, en az bir yıllık geçmiş varsa son 365 gün, yoksa eldeki geçmişin ortalaması kullanılır.
- **S4 (2 aylık veri):** +%87 → **+%40**. Tamamen düzelmez: Ekim ve Kasım'dan hangisinin tipik olduğunu veri söyleyemez.
  Sistem bunu gizlemez: "dönem tipik olmayabilir (günlük hacim geçmişin 1,97 katı)" uyarısı verir.
- **S4b (1 yıllık geçmiş):** **+%3**. Kalan fark, senaryonun "gerçek" çarpanının (6,5) yaklaşık olmasından: aylar farklı
  sayıda iş günü içerir (gerçek oran 6,71). S4b'nin Kasım verisi S4'ünkinden biraz farklıdır: aynı tohum, ama önce bir
  yıllık geçmiş üretildiği için rastgele sayı dizisi kayar.
- **S4c (2 aylık veri + elle yıllık hacim):** **%0**. Şirket yıllık iş sayısını (ERP raporu) biliyorsa kısa veriyle de
  doğru sonuç bulunur.
- **Sınır:** Yoğun ayda iş başına kayıp da artıyorsa (acele → daha çok hata) hacim düzeltmesi bunu göremez.

## Genel sonuç

| | |
|---|---|
| **Doğru çalışıyor** | Hesap zinciri, varsayımları sağlandığında gerçeği buluyor (S0). |
| **Kontrolün yakaladığı** | Eşiğin altında kalan hafif, yaygın yavaşlama (S3). |
| **Kontrolün sezdiği ama yanlış yorumladığı** | Birlikte görülen sorunlar (S2, düzeltmeden önce). |
| **Kontrolün göremediği** | Gizli zorluk / seçim yanlılığı (S1); mevsimsellik (S4; artık hacim kontrolü uyarır). |
| **Düzeltilen** | S1: iş büyüklüğü toplanınca şişme +%98 → +%35 (S1b; kısmi, veri gerektirir). S2: tek başına etkiye göre bölme, A −%39 → +%2, B 20.537 TL → 0 (hep birlikte görülenler ayrılamaz, uyarıyla gösterilir). S4: hacme göre yıllıklandırma, +%87 → +%40 (2 ay, uyarılı), +%3 (1 yıl), %0 (elle hacim). |

Bu deney değerlendirmedeki eleştirilerin üçünü (seçim yanlılığı, eşik, yıllıklandırma) **ölçerek** doğruluyor ve
karşılaştırmalı kontrolün neyi yapıp neyi yapamadığını gösteriyor. AppPulse'un rakamları bir **karar destek
tahminidir**, kesin muhasebe değildir. En büyük risk, işin zorluğuyla karışan hatalar (S1).

## Sınırlar

- Senaryolar da birer modeldir. Gerçek dünyadaki karışıklıkların hepsini (örneğin birden çok gizli neden, kişiden kişiye
  hız farkı, öğrenme etkisi) kapsamaz. Deney yöntemin **hangi koşullarda** yanıldığını gösterir, gerçek bir şirkette ne
  kadar yanılacağını değil.
- Kaçış (sistem dışı süre) ve güven katsayıları bu deneyde sınanmadı; karşılaştırma ağırlıksız yapıldı.
