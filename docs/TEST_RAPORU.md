# AppPulse — Karar doğrulama raporu (5 şirket senaryosu)

**Soru:** AppPulse yalnızca çalışıyor mu, yoksa **doğru kararı** da veriyor mu?

**Yöntem:**

1. Beş farklı şirket için bir senaryo tanımlandı ve her senaryo için **beklenen doğru karar veri üretilmeden önce**
   yazıldı ([`tools/senaryo_uret.py`](../tools/senaryo_uret.py) dosyasının başında).
2. Veri, sabit tohumla üretildi: 1 Ekim – 30 Kasım 2026 iş günleri, şirket başına 1.075–2.365 iş denemesi
   ([`data/import/senaryolar/`](../data/import/senaryolar/)). Veri CSV içe aktarmayla, yani gerçek bir şirketin
   kullanacağı yolla yüklendi.
3. Her beklenti otomatik bir testle denetlendi
   ([`tests/infrastructure/CompanyScenariosTest.cpp`](../tests/infrastructure/CompanyScenariosTest.cpp)).
   Bu rapordaki rakamlar o testin çıktısıdır.

Varsayımlar: saatlik maliyet 300 TL, yavaşlık eşiği ×1,33, güven katsayıları varsayılan değerlerde.

## Sonuç özeti

| # | Senaryo | Beklenen doğru karar | Sonuç |
|---|---|---|---|
| 1 | Teknik hata yoğun | Teknik hata baskın; ilk öncelik "Hatayı düzelt"; üç teknik sorun önerilir | ✅ |
| 2 | Kullanım zorluğu | Teknik olmayan pay > %80; ilk öncelik "Arayüzü iyileştir"; nadir teknik hata ilk sırada değil | ✅ |
| 3 | Eğitim eksikliği | Yeni personelin hatası ilk öncelik, aksiyon "Eğitim ver", sağlam | ✅ |
| 4 | Çok yüksek çözüm maliyeti | Kayıp büyük olsa da hiçbir düzeltme önerilmez; bütçe planı hiçbir şey seçmez | ✅ |
| 5 | Çok sorun, sınırlı bütçe | Bütçe planı bütçeyi aşmaz, en faydalıdan başlayan seçimden (açgözlü) daha iyidir | ✅ (ilk çalıştırmada ❌; aşağıda) |
| — | Tekrarlanabilirlik | Aynı veri iki kez yüklenince aynı rakamlar ve aynı sıra | ✅ |

Her senaryoda ayrıca şunlar denetlendi:
- dönem Kasım 2026;
- kök neden parçaları (+ belirsiz + çözülmüş) ve yerlerin toplamı yıllık kayba eşit;
- **dönemde kaybedilen süre, dönemde işlere harcanan toplam süreyi aşmıyor** (gerçek dışı sonuç yok).

## Senaryolar ayrıntılı

### 1 — Teknik hata yoğun (Depo / Fatura)
Yıllık kayıp **136.817 TL**. Dönemde 41,4 saat kayıp, 272 saat çalışma; teknik olmayan pay %2.

| Sorun | Kök neden | Yıllık kayıp | Maliyet | Net fayda | Karar |
|---|---|---|---|---|---|
| Kayıt zaman aşımı | Teknik | 83.419 | 8.000 | +58.735 | Önerilir · Sağlam |
| Barkod okuyucu donması | Teknik | 37.435 | 5.000 | +21.204 | Önerilir · Sağlam |
| Yazdırma hatası | Teknik | 13.094 | 3.000 | +4.856 | Önerilir · Sağlam |
| Menü karmaşası | Kullanım | 2.867 | 6.000 | −4.566 | Önerilmez |

Sistem teknik sorunu doğru buldu. Nadir görülen kullanım sorunu için 6.000 TL harcamayı önermedi.

### 2 — Kullanım zorluğu (Satış / CRM)
Yıllık kayıp **81.599 TL**; teknik olmayan pay **%96**.

| Sorun | Kök neden | Yıllık kayıp | Maliyet | Net fayda | Karar |
|---|---|---|---|---|---|
| Teklif ekranı karmaşık | Kullanım | 49.290 | 12.000 | +17.574 | Önerilir · Sağlam |
| Müşteri arama zor | Kullanım | 28.641 | 4.000 | +10.320 | Önerilir · Sağlam |
| PDF oluşturma hatası | Teknik | 3.667 | 2.000 | +933 | Önerilir · Varsayıma bağlı |

Yazılım "çalışıyor" görünse de kaybın neredeyse tamamı arayüzden geliyor; önerilen aksiyon "Arayüzü iyileştir".
Ucuz teknik düzeltme de kârlı, ama sağlamlığı "varsayıma bağlı" (kötümser senaryoda zarar).

### 3 — Eğitim eksikliği (Muhasebe)
Hatalar yalnızca 10 çalışandan 3'ünde görülüyor. Yıllık kayıp **73.770 TL**.

| Sorun | Kök neden | Yıllık kayıp | Maliyet | Net fayda | Karar |
|---|---|---|---|---|---|
| Yeni personel hatalı kayıt | Eğitim | 68.558 | 2.500 | +45.491 | Önerilir · Sağlam · "Eğitim ver" |
| Döviz kuru gecikmesi | Teknik | 5.211 | 6.000 | −3.394 | Önerilmez |

### 4 — Çok yüksek çözüm maliyeti (Üretim)
Yıllık kayıp **133.260 TL**, yani kayıp büyük.

| Sorun | Kök neden | Yıllık kayıp | Maliyet | Net fayda | Karar |
|---|---|---|---|---|---|
| Planlama modülü yavaş | Teknik | 77.188 | 400.000 | −361.405 | Önerilmez |
| Rapor onay gecikmesi | Süreç | 56.071 | 150.000 | −127.571 | Önerilmez |

Sistem "kayıp büyük" diye pahalı yatırımı önermedi. Bütçe planı 1.000.000 TL bütçeyle de hiçbir şey seçmedi.
Öncelik sırası da en pahalı sorunu değil, en az zarar ettireni üste koydu.

### 5 — Çok sorun, sınırlı bütçe (Satın Alma / Stok; bütçe 20.000 TL)
Yıllık kayıp **239.166 TL**, altı sorunun beşi tek başına kârlı.

| Sorun | Maliyet | Net fayda |
|---|---|---|
| Tedarikçi ekranı yavaş | 18.000 | +36.907 |
| Sayım ekranı bilinmiyor | 3.000 | +29.311 |
| Onay bildirimi gelmiyor | 8.000 | +16.386 |
| Sipariş formu uzun | 10.000 | +11.805 |
| El terminali kopuyor | 6.000 | +8.056 |
| Lokasyon kodu karışıklığı | 9.000 | −6.934 |

| Yöntem | Seçilen | Maliyet | Net fayda |
|---|---|---|---|
| En faydalıdan başla (açgözlü) | Tedarikçi ekranı | 18.000 | +36.907 |
| **AppPulse bütçe planı** | Sayım + Onay bildirimi + El terminali | 17.000 | **+53.754** |

Bütçe planı, açgözlü seçimden **16.847 TL daha fazla** net fayda buldu ve daha az harcadı. Sonucun gerçekten en
iyisi olduğu, planlayıcının kodundan bağımsız bir kaba kuvvet denetimiyle (bütün alt kümeler) doğrulandı.

**İlk çalıştırma başarısız oldu ve bu kayıt altında:** Tedarikçi sorununun görülme olasılığı ilk veride 0,30'du.
O durumda pahalı düzeltme (+60.672) bütçeye sığan en iyi ucuz kombinasyondan (+53.445) **gerçekten** daha
iyiydi. Sistem doğru seçti; açgözlü yöntem de aynı sonucu bulduğu için "plan açgözlüden iyi" beklentisi
tutmadı. Hata sistemde değil, senaryonun **verisindeydi**: Veri, senaryonun kurmak istediği durumu
(pahalı tek düzeltme < ucuz kombinasyon) oluşturmamıştı. **Beklenti değiştirilmedi**; veri senaryonun tanımına
uyacak şekilde düzeltildi (0,30 → 0,22) ve bağımsız en iyilik denetimi eklendi.

## Yanlış ve eksik veri

"Yanlış veri olduğunda sistem bunu fark ediyor mu?" sorusu, içe aktarma testleriyle denetleniyor:

| Durum | Davranış | Test |
|---|---|---|
| Bitiş başlangıçtan önce, saat yok, bilinmeyen sonuç vb. | Satır numarasıyla hata; **hiçbir şey eklenmez** | `RowErrorsCarryLineNumbersAndRowsAreNotKept`, `InvalidDataWritesNothing` |
| Bilinmeyen / eksik sütun | Dosya okunmaz, sütun adıyla hata | `HeaderProblemsStopTheFile` |
| Boş dosya, eksik dosya | Hata | `EmptyAttemptsFileIsAnError`, `ReadsFolderAndReportsMissingFile` |
| Yazma yarıda kalırsa | Hepsi geri alınır | `FailureHalfwayRollsEverythingBack` |
| sorunlar.csv'de olmayan sorun | Varsayılanlarla eklenir, panelde uyarı | `IssueDefaultsWhenColumnsAreEmpty` |
| Çözüm maliyeti 0 | "Maliyet girilmemiş olabilir" uyarısı | (öncelik listesi, Uyarı sütunu) |
| Ajan günlüğünde hatalı olay | Gerçek dosya adı ve satırla hata | `ReadsEveryLogSkipsRulesAndMergesIssues` |
| Tam ay olmayan veri | Verinin tamamı kullanılır, başlıkta uyarı | `NoFullMonthUsesTheWholeRange` |

## Sınırlar (dürüst değerlendirme)

- Senaryolar **simüle** veridir. Gerçek bir şirketin verisi daha dağınık olur. Bu rapor, sistemin **kurallarının**
  doğru karar ürettiğini gösterir; gerçek bir şirkette doğru sonuç üreteceğini kanıtlamaz.
- Giderilebilir oran ve çözüm maliyeti senaryo girdisidir. Sistem bunları **doğrulamaz**, ama belirsizliklerini
  senaryo aralığı ve sağlamlık etiketiyle gösterir.
- Senaryolarda tek bir dönem (Kasım) incelendi. Mevsimsellik ayrıca denetlendi (`docs/DOGRULAMA.md`, S4).

Yeniden üretmek için: `python tools/senaryo_uret.py`, ardından `apppulse_tests --gtest_filter=CompanyScenarios*`.
