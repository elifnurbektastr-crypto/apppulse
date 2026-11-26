# AppPulse — Varsayımlar ve Sınırlar

> Bu belge, raporlardaki rakamların **hangi varsayımlara dayandığını** tek yerde toplar.
> Varsayımlar bilimsel sabit değildir (Karar 3); yönetici değiştirebilir veya sunumda tartışılabilir.
> Kodda her varsayımın yanında bu belgeye atıf vardır.

## 1. Ayarlanabilir varsayımlar (`Assumptions`, kurum başına)

| Varsayım | Varsayılan | Anlamı |
|---|---|---|
| Saatlik maliyet | **yok (zorunlu)** | Çalışanın bir saatinin şirkete maliyeti (TL). Uydurulmaz; girilmemişse TL hesaplanmaz. |
| Tekrar başına dakika | 5 | Yalnızca yedek tahminde: her tekrar denemesi kaç dakika kaybettirir. |
| Yavaşlık eşiği | 1,33 | Gerçek süre > beklenen × 1,33 ise deneme "yavaş" sayılır. |
| Aykırı değer sınırı | 480 dk | Daha uzun süren denemeler hesaba katılmaz (açık unutulmuş ekran vb.). |
| Güven payı (delta) | 0,1 | Duyarlılık analizinde güven katsayısına eklenen/çıkarılan pay. |

### Güven katsayıları (veri kaynağına göre)

| Kaynak | Katsayı | Gerekçe |
|---|---|---|
| `DOGRULANMIS` | 1,0 | Teyit edilmiş veri |
| `OTOMATIK` | 0,9 | Zaman damgası ölçümü; ölçüm hatası payı |
| `CALISAN_BILDIRIMI` | 0,6 | "Bu işi başka yolla mı yaptın?" cevabı; hatırlama hatası olabilir |
| `YONETICI_TAHMINI` | 0,5 | Ölçüm değil, tahmin |

İlk ikisi proje özetinden; son ikisi onaylanmış varsayımdır.

## 2. Beklenen süre (baseline)

- **Seçim sırası:** Yönetici `MANUEL` bir değer girmişse o kullanılır; yoksa **medyan**.
- **Medyan saklanmaz**, her seferinde güncel verilerden hesaplanır (hesaplanan değerler veritabanında tutulmaz ilkesi).
  `task_baseline` tablosundaki `MEDYAN` satırları bu sürümde yalnızca "medyan kullan" anlamına gelir; içindeki sayı okunmaz.
- **Medyana giren denemeler:** aynı modül + iş türü, sonucu `SISTEMDE_TAMAMLANDI`, **hiç olayı olmayan**
  (sürtünme de kaçış da yok), bitiş zamanı olan, süresi 0'dan büyük ve aykırı olmayan denemeler.
- **En az 5 uygun deneme** gerekir; azsa baseline "yok" sayılır ve yedek tahmine geçilir.
- **Neden ortalama değil medyan?** Uç değerler ortalamayı bozar; medyan dayanıklıdır (Karar 9).
- **İş büyüklüğüne göre gruplama (Tampon 12, doğrulamadaki S1 düzeltmesi):** Denemede isteğe bağlı bir **iş büyüklüğü**
  (ör. kalem sayısı, `task_attempt.work_units`) varsa, iş türünün temiz denemeleri büyüklüğe göre üç gruba ayrılır:
  küçük / orta / büyük. Sınırlar verinin kendi üçte birlik dilimleridir.
  - Her denemenin beklenen süresi **kendi grubunun medyanıdır**: büyük iş büyük işlerle karşılaştırılır.
  - Grupta 5'ten az temiz deneme varsa, üç gruba yetecek 15 temiz deneme yoksa ya da denemenin büyüklüğü
    bilinmiyorsa iş türünün genel beklenen süresi (manuel ya da medyan) kullanılır.
  - Büyüklüğü bilinen denemelerde grup medyanı, manuel değerin de önüne geçer: veriye dayalı ve daha ince.
  - **Neden "birim başına süre" (dk / kalem) değil?** İşlerin çoğunda sabit bir açılış süresi vardır; oran küçük işleri
    olduğundan yavaş gösterirdi. Gruplama bu varsayımı gerektirmez.
  - **Neden gerekli?** Zorluk hem hatayı hem süreyi artırıyorsa, hatasız (çoğu kolay) işlerin medyanı hatalı (çoğu zor)
    işler için yanlış bir ölçüt olur ve işin zorluğu da hataya yazılır. Doğrulamada bu yanlılık kaybı **+%98** şişirdi;
    büyüklük toplanınca **+%35**'e indi (`docs/DOGRULAMA.md`, S1b). Büyüklük zorluğun yalnızca kusurlu bir göstergesi
    olduğu için yanlılık tamamen kalkmaz.
  - Şüpheli kaçış tespitindeki "beklenenin 2 katı" kuralı da aynı deneme başına beklenen süreyi kullanır.
  - Demo verisinde büyüklük yoktur; demo rakamları bu kuraldan etkilenmez.

## 3. Kayıp süre

- **Ölçüm (asıl yöntem):** Deneme yavaşsa kayıp = gerçek süre − beklenen süre.
  Eşik yalnızca "yavaş mı?" kararını verir; yavaşsa farkın **tamamı** sayılır.
  Yavaş değilse kayıp 0'dır (olayları olsa bile).
- **Tahmin (yedek):** Baseline yoksa **veya** denemenin bitiş zamanı bilinmiyorsa
  kayıp = olayların tahminlerinin toplamı (sürtünme: tekrar × dakika; kaçış: başka araçta geçen süre).
  Raporlarda ölçüm ve tahmin **ayrı** gösterilir.
- **Çifte sayım yok (Karar 8):** Ölçüm kullanıldığında olaylar kaybın nedenini açıklar, üstüne eklenmez.
- Tekrar sayısı bilinmeyen sürtünme olayının tahmini 0'dır (uydurma değer eklenmez).

## 4. TL hesabı ve yıllıklandırma

- **Ağırlıksız TL** = kayıp dakika / 60 × saatlik maliyet.
  **Ağırlıklı TL** = ağırlıksız TL × güven katsayısı (payın veri kaynağına göre). Raporun ana rakamı ağırlıklı TL'dir;
  ikisi de gösterilir (fark, verinin ne kadar güvenilir olduğunu anlatır).
- **Rapor dönemi açıkça verilir** (örn. 1–30 Kasım; başlangıç dahil, bitiş hariç). Dönemde **başlayan** denemeler analiz edilir.
  Dönem verideki tarihlerden otomatik çıkarılmaz: tek günlük veri × 365 abartılı bir yıllık rakam üretirdi.
- **Yıllık TL (Tampon 14, S4 düzeltmesi)** = dönem içi ağırlıklı TL × (yıllık beklenen iş sayısı ÷ dönemdeki iş
  sayısı), yani **iş başına kayıp × yılda kaç iş**. Eski kural "× 365 / gün" idi ve "her ay bu ay kadar yoğun"
  varsayıyordu; yoğun bir ay yılı şişiriyordu (S4: +%87). Hacim yıl boyunca sabitse iki kural aynı sonucu verir.
  - **Birim modüldür:** Modüldeki tüm iş türleri birlikte sayılır (bir sorun birden çok iş türünde görülebilir).
  - **Yıllık hacim**, ilk bulunan kaynaktan: (a) elle girilen yıllık iş sayısı (modül başına, ERP raporlarından;
    panelde filtrede tek modül seçiliyken "Yıllık işlem sayısı" alanı, boş = bilinmiyor, varsa > 0; `module.annual_attempt_volume`),
    (b) dönem sonundan geriye en az 365 günlük geçmiş varsa son 365 günün iş sayısı, (c) yoksa eldeki tüm geçmişin
    günlük ortalaması × 365. Geçmiş en geç dönemin başında başlar: dönemin işsiz günleri de gözlenmiştir.
  - **Uyarı:** (c) kullanıldıysa ve dönemin günlük hacmi, dönem dışındaki geçmişin günlük hacminden **%25'ten fazla**
    farklıysa "dönem tipik olmayabilir" denir. İki aylık veri hangi ayın tipik olduğunu söyleyemez (S4: +%87 → +%40).
  - **Önce/sonra:** İki pencere de geçmişi aynı tarihe (veri sonu) kadar sayar, yani aynı yıllık hacimle çevrilir;
    pencerelerin yoğunluk farkı tasarruf ya da kayıp gibi görünmez.
  - **Panel:** Yıllık kayıp kartının notunda hacim ve kaynağı ("Yıllık hacim: 10.806 iş (61 günlük geçmişin
    ortalaması × 365)"), dönem tipik değilse başında "⚠ Dönem tipik olmayabilir" yazar; tüm modüller seçiliyken kaç
    modülde uyarı/elle giriş olduğu. Kaydedince durum çubuğunda "yıllık işlem sayısı (Stok) bilinmiyor → 5.000" gibi
    değişiklik ve yıllık kaybın önce → sonra değeri görünür.
  - **Sınır:** Yoğun ayda iş başına kayıp da artıyorsa (acele → daha çok hata) hacim düzeltmesi bunu göremez.
- **Beklenen süre (medyan) dönemle sınırlı değildir**, modülün tüm geçmişinden hesaplanır (daha çok örnek, daha kararlı).

## 5. Kaybı sorunlara dağıtma

- **Ölçülen kayıp (Tampon 13, S2 düzeltmesi):** Denemenin olaylarının **sorunları** arasında paylaştırılır
  (sorunu belirlenmemiş olaylar "sınıflandırılmamış" grubudur):
  - **Tek sorun varsa** kaybın tamamı ona.
  - **Birden çok sorun varsa** her sorunun **tek başına etkisine** göre orantılı: Sorunun tek başına görüldüğü
    (bölmeye katılan olaylarının hepsi o soruna ait) ölçülmüş denemelerdeki **ortalama** kayıp. Yavaş sayılmayan
    denemeler 0 olarak girer. Etki sorun bazında, aynı analiz döneminden hesaplanır (iş türüne bölünmez: daha çok veri).
    Örnek: A tek başına 15 dk, B 0 dk etkili → birlikte görüldükleri denemenin kaybı tamamen A'ya.
  - Etkilerin **hepsi 0** ise kaybı açıklayan bilinen bir sorun yoktur → "sınıflandırılmamış".
  - Sorunlardan birinin tek başına deneme sayısı **5'ten azsa** etkisi bilinmez → o denemede sorunlar arasında
    **eşit** bölünür ve pay **"ayrıştırılamadı"** diye işaretlenir. Bir sorunun ölçülen kaybının **yarıdan fazlası**
    böyle bulunduysa panelde "Kayıp ayrıştırılamadı (birlikte görülüyor)" uyarısı, durumda "(?)" ve karşılaştırmalı
    kontrolde "Belirsiz" görünür (Bölüm 17).
  - **Bölme birimi sorundur, olay değil:** Aynı hatanın 3 tekrarı 3 pay almaz. Sorunun payı kendi olayları arasında
    eşit bölünür; güven katsayısı olayın kaynağından gelir.
  - **Neden ortalama, medyan değil?** Tek başına denemelerin çoğu "yavaş değil" (0) olabilir; medyan gerçek bir sorunu
    da sıfırlardı. **Alternatif:** regresyon; daha güçlü ama anlatması zor ve iki sorun hiç ayrı görülmüyorsa o da
    ayıramaz.
  - **Sınır:** İki sorun hep birlikte görülüyorsa hiçbir yöntem veriden hangisinin suçlu olduğunu ayıramaz
    (`data/elle_test.sql` B bölümü). Sistem bunu gizlemez, uyarıyla gösterir.
- **Karşılaştırmalı düzeltme (Tampon 15, S3):** Karşılaştırmalı kontrol (Bölüm 17) yeterli veriyle **"atama düşük
  olabilir"** diyorsa, hatalı denemelerin çoğu yavaşlık eşiğinin altında kalmış demektir. Fark (karşılaştırmalı tahmin −
  atanan ölçülmüş dk) soruna **tahmin** olarak eklenir; ölçülen kayıp silinmez. Güven katsayısı otomatik ölçümünküdür
  (zaman damgalarından hesaplanır). Panelde ve CSV'de "Uyarı": "Karşılaştırmalı tahminle düzeltildi (+X TL/yıl)".
  - Hatası dönemde görülen ama hiç pay almamış (bütün hatalı denemeleri eşiğin altında kalmış) sorunlar da kontrol
    edilir; düzeltme olursa rapora girer.
  - **Yapılmaz:** "Belirsiz (birlikte görülüyor)" sorunlarda ve hatasının görüldüğü denemelerin **yarıdan fazlasında
    başka bir sorun** da olan sorunlarda (o zaman fark öteki sorunun etkisini ölçer; S2'nin B'si 749 dk alıyordu).
  - **Neden eşik düşürülmedi?** Eşik normal dalgalanmayı süzer; düzeltme yalnızca bağımsız bir işaret kayıp
    kaçtığını söylediğinde devreye girer. **Sınır:** Düzeltilen sorun için kontrol artık bağımsız bir doğrulama değildir.
- **Olayı olmayan yavaş deneme:** Kaybın tamamı "sınıflandırılmamış"; kaynak `OTOMATIK` (zaman damgası ölçümü).
- **Tahmini kayıp:** Her olay **kendi tahminini** kendi sorununa götürür (eşit bölünmez).
- **Neden temkinli?** Belirsiz kaybı bilinen sorunlara yüklemek onları olduğundan pahalı gösterir ve yanlış önceliklendirmeye yol açar.
- **İstisna (Tampon 8, onaylı):**
  - **Şüpheli kaçış olayları eşit bölmeye katılmaz.** Bunlar bir varsayımdır; ölçülen süre gözlenen olaylara ait kalır.
    (Katılsalardı düşük katsayıları yüzünden şüphe eklemek kaybı **azaltırdı**: 30 dk × 0,9 = 27 yerine
    15 × 0,9 + 15 × 0,3 = 18.)
  - **Terk edilen denemedeki kaçış süresi kaybın üstüne eklenir** (şüpheli ya da teyitli), kendi dakikası ve kendi
    kaynağının katsayısıyla. Bu süre sistem dışında geçtiği için ölçülen sürenin içinde değildir; ölçüm değil
    bildirim/tahmin olduğu için **tahmin** sütununda sayılır. "Olaylar kaybı açıklar, üstüne eklenmez" kuralının
    tek, bilinçli istisnasıdır.
  - "Başka yolda tamamlandı" denemelerinde Excel süresi ölçülen sürenin içindedir; oradaki kaçışlar eskisi gibi
    eşit bölmeye katılır.

## 6. Önceliklendirme (net fayda)

- **Beklenen yıllık tasarruf** = yıllık ağırlıklı kayıp × giderilebilir oran.
  **Net fayda** = beklenen yıllık tasarruf − çözüm maliyeti. Bu, **ilk yıl** net faydasıdır:
  bir yıllık tasarruf tek seferlik maliyetle karşılaştırılır (çok yıllı bakış: geri ödeme süresi).
- **Sınıflandırılmamış kayıp** plana girmez; "önce sınıflandırılması gereken kayıp" olarak ayrıca gösterilir.
- **Çözülmüş (`COZULDU`) sorunlar** plana girmez; `ACIK` ve `INCELENIYOR` girer.
- **Net faydası ≤ 0 olanlar** listede kalır, en alta düşer ve **"önerilmez"** olarak işaretlenir.
- Dönemde **kaybı ölçülmemiş** açık sorunlar da listededir (kayıp 0 → net fayda = −maliyet → önerilmez).
- **Çözüm maliyeti 0** olan sorunlar **"maliyet girilmemiş olabilir"** uyarısı taşır: Şemada varsayılan 0 olduğu için
  "ücretsiz çözüm" ile "henüz girilmedi" ayırt edilemez ve böyle bir sorun yapay olarak üst sıralara çıkar.
- **Sıralama:** net fayda (büyükten küçüğe), eşitse yıllık kayıp (büyükten), eşitse sorun numarası. Sıra her çalıştırmada aynıdır.

## 7. Kök neden ve önerilen aksiyon (İş birimi 2)

| Kök neden | Önerilen aksiyon | Sorumlu |
|---|---|---|
| Teknik hata | Hatayı düzelt | Yazılım / BT ekibi |
| Kullanım zorluğu | Arayüzü iyileştir | Ürün / UX ekibi |
| Eğitim eksiği | Eğitim ver | İK / eğitim birimi ve ekip yöneticisi |
| Süreç uyumsuzluğu | Süreci gözden geçir | Süreç sahibi (iş birimi) |

- Kök neden **önceliği değiştirmez**, yalnızca **ne yapılacağını ve kimin yapacağını** belirler.
  Net fayda her sorunun kendi giderilebilir oranı ve çözüm maliyetinden hesaplanır.
- **Teknik olmayan pay** = teknik hata dışındaki kök nedenlerin yıllık kaybı / **sınıflandırılmış** (sorunlara atanmış) yıllık kayıp.
  Sorunu belirsiz kaybın nedeni bilinmediği için bu paya katılmaz.
- Kök neden yönetici tarafından değiştirilebilir (panelde); öneri ve dağılım bir sonraki hesapta güncellenir.
- **Bilinen sınır — varsayılan kök neden:** Şemada `root_cause` alanının varsayılanı `TEKNIK_HATA`'dır. Kök nedeni henüz
  incelenmemiş bir sorun bu yüzden "teknik hata" görünür ve teknik payı olduğundan yüksek gösterebilir — tam da ürünün
  uyardığı "her şey kod sorunudur" yanılgısı. Daha doğru model `BELIRSIZ` gibi bir değer olurdu; onaylanmış şemayı
  değiştirmemek için bu sürümde eklenmedi.

## 8. Duyarlılık analizi — üç senaryo (İş birimi 3)

| Senaryo | Güven katsayıları | Giderilebilir oran |
|---|---|---|
| Kötümser | her kaynak − delta (varsayılan 0,1) | `remediable_ratio_low` |
| Beklenen | olduğu gibi | `remediable_ratio` |
| İyimser | her kaynak + delta | `remediable_ratio_high` |

- Katsayılar **0–1 aralığına sıkıştırılır** (örn. doğrulanmış 1,0 + 0,1 → 1,0).
- Yalnızca güven katsayıları ve giderilebilir oran değişir; saatlik maliyet, yavaşlık eşiği ve beklenen süre senaryolarda **sabittir**.
- Her senaryoda: net fayda = yıllık ağırlıklı kayıp × oran − çözüm maliyeti.
- **Sıralama beklenen senaryoya göredir**; senaryolar her satıra bilgi olarak eklenir.
- **Sağlamlık etiketi:** Sağlam (kötümser > 0) · Varsayıma bağlı (kötümser ≤ 0 < beklenen) ·
  Yalnızca iyimser senaryoda kârlı (beklenen ≤ 0 < iyimser) · Kârlı değil (iyimser ≤ 0).
- **Yorum sınırı:** Kötümser senaryo düşük katsayıları ve düşük oranları **aynı anda** varsayar. Bu bir
  **kötü durum sınırıdır, olasılık değildir**; senaryoların gerçekleşme olasılığı hesaplanmaz
  (bunun için örn. Monte Carlo benzetimi gerekirdi).

## 9. Geri ödeme süresi (İş birimi 4)

- **Aylık tasarruf** = yıllık ağırlıklı kayıp × giderilebilir oran / 12.
  **Geri ödeme (ay)** = çözüm maliyeti / aylık tasarruf.
- "Fayda ≤ 0 ise geri ödenmez" kuralındaki fayda **aylık tasarruftur**, net fayda değil. İlk yıl net faydası negatif olan
  bir sorun "geri ödenmez" değil, 12 aydan uzun sürede geri öder (demo: Onay akışı ≈ 34 ay).
- Gösterim: tasarruf ≤ 0 → **geri ödenmez** (maliyet 0 olsa bile: fayda yok) · maliyet 0 ve tasarruf > 0 → **hemen** ·
  120 aydan uzun → **10 yıldan uzun** · diğer durumlarda ay (tek ondalık).
- Üç senaryolu hesaplanır (tasarruf senaryonun kaybı × oranı); kötümser senaryoda süre uzar.
- Panelde sıralama seçilebilir: **net fayda** (varsayılan) veya **geri ödeme süresi** (kısa önce, geri ödenmeyenler en sonda).
  **"Önerilir"** etiketinin anlamı sıralamadan bağımsızdır: her zaman ilk yıl net fayda > 0.
- **Yaklaşık bir değerdir:** Paranın zaman değeri (iskonto, net bugünkü değer) hesaba katılmaz; tasarrufun çözüm uygulandığı
  anda başladığı ve her ay sabit olduğu varsayılır. Gerçekte uygulama ve öğrenme süresi geri ödemeyi uzatır.

## 10. Yatırım sızıntısı (İş birimi 5)

- **Sızıntı oranı** = yıllık güven ağırlıklı **toplam** kayıp / yatırım tutarı (`application.investment_cost`).
  "Yatırımın yılda yüzde kaçı boşa gidiyor?" sorusunun cevabıdır. Demo: 273.932 / 2.500.000 ≈ **%11,0 / yıl**.
- Paya **sınıflandırılmamış kayıp dahildir**: Sızıntı, sorunu belli olsun olmasın yazılımın kaybettirdiği her şeyi ölçer.
- Yatırım tutarı **girilmemişse (ya da 0 ise) gösterge gizlenir**; uydurma bir tutar kullanılmaz. Tutar panelden
  girilebilir ve silinebilir (boş = bilinmiyor).
- Senaryo aralığı, kayıp aralığından türetilir (kötümser / beklenen / iyimser kayıp ÷ yatırım).
- **Modül filtresi** seçiliyken gösterilen oran, o modülün kaybı / uygulama yatırımıdır: modülün sızıntıya **katkısı**.
  Modüllerin katkıları toplandığında uygulama geneli oran çıkar.
- **Yorum sınırları:** Yatırım tek seferlik, kayıp yıllıktır; oran amortismanı hesaba katmaz. Oran %100'ü geçebilir
  (yıllık kayıp yatırımdan büyük).

## 11. Önce / sonra karşılaştırması (Tampon)

- **Tahmini tasarruf ≠ gerçekleşen tasarruf.** Uygulanan her iyileştirme (`intervention.applied_at` = T) için:
  önce = [T − 30 gün, T), sonra = [T, T + 30 gün); her pencerede sorunun yıllık güven ağırlıklı kaybı hesaplanır.
  **Gerçekleşen tasarruf** = önce − sonra; **tahmini tasarruf** = önce × giderilebilir oran;
  **gerçekleşme oranı** = gerçekleşen / tahmini.
- Pencereler eşit uzunluktadır; veri yetmiyorsa veri sınırında kesilir (ör. veri 30 Kasım'da bitiyorsa "sonra" kısalır).
  Kayıplar yıllıklandırıldığı için farklı uzunluklar TL/yıl cinsinden karşılaştırılır.
- **Yetersiz veri:** Pencerelerden birinde 14 günden az veri ya da 20'den az deneme varsa gerçekleşme oranı gösterilmez.
  Deneme sayısı modül düzeyindedir (veri hacmine dair kaba bir göstergedir).
- Gerçekleşen tasarruf negatif olabilir (iyileştirmeden sonra durum kötüleşmiş).
- **Haftalık kayıp serisi (grafik):** Verinin tamamı boyunca, Pazartesi 00:00'dan başlayan **yalnızca tam haftalar**;
  yarım hafta kaybı olduğundan düşük gösterirdi. Değerler o haftanın güven ağırlıklı TL kaybıdır,
  **yıllıklandırılmaz**. Demo: 5 Ekim – 23 Kasım arası 8 hafta (5 önce, 3 sonra).
- **Yorum sınırı:** Önce/sonra farkı **korelasyondur, kesin neden değildir.** Aynı dönemde başka değişiklikler de
  (yeni personel, iş hacmi, mevsim) etkili olmuş olabilir.

## 12. Demo verisi (simülatör)

- Tüm demo verisi **simüle edilmiştir**: kurum adı "(simüle veri)" içerir, kullanıcı kodları `sim-u..` biçimindedir,
  kaynak "ERP Simülatörü" olarak gösterilir.
- Simülatör sabit bir **tohumla** (varsayılan 42) çalışır: aynı tohum aynı derleyicide aynı veriyi üretir.
  C++ standardı dağılım algoritmalarını sabitlemediği için farklı derleyicide sayılar değişebilir.
- **Demo varsayımı:** Gerçekte bir olayı bir soruna insan bağlar. Simülatör nedeni bildiği için sürtünmelerin
  **%80'ini** soruna bağlı üretir (%20 sınıflandırılmamış kalır); Excel'e kaçış, onu tetikleyen sürtünmeyle **aynı soruna** bağlanır.
- Tüm kaçışlar teyit edilmiş çalışan bildirimi (`CALISAN_BILDIRIMI`) olarak üretilir. Teyit edilmemiş "şüpheli kaçış"
  akışı bu sürümde yoktur (Tampon aşamasına bırakıldı).
- Dönem: 1 Ekim – 30 Kasım (yalnızca iş günleri, 08:30–17:30). Ekim medyan için geçmiştir; analiz dönemi Kasım'dır.
- **Önce/sonra demosu (Sevkiyat modülü):** "Barkod okuyucu hatası" 9 Kasım'da düzeltilmiş (iyileştirme kaydı var,
  durum "çözüldü"). Simülasyonda hata sıklığı o tarihte 0,30'dan 0,15'e düşer; tahmini giderilebilir oran ise 0,7'dir,
  bu yüzden gerçekleşen tasarruf tahminin altında kalır (≈ %71; hacme göre yıllıklandırmadan önce ≈ %63). Bu modül **ayrı bir tohumla** üretilir; böylece diğer
  üç modülün rastgele sayı akışı ve rakamları değişmez.
- **Şüpheli kaçış demosu (Tampon 8):** Ana modüllerde tespit edilen şüpheler (simülatörün terk edilmiş ya da çok uzun
  süren hatalı denemeleri) gerçekte kaçış değildir; demo kurulumu bunları "çalışan ertesi gün Hayır dedi" olarak
  cevaplar (geçmişte verilmiş simüle cevaplar). Sevkiyat modülüne elle yazılmış **sabit** bir "teslimat_kaydi" listesi
  eklenir: 10 temiz deneme ve hatası hiçbir soruna bağlı olmayan 8 terk edilmiş deneme. Bunlardan 3'üne "evet"
  (Excel 25 ve 30 dk, kâğıt form 20 dk), 2'sine "hayır" denmiş; 25–27 Kasım'daki 3 deneme cevap bekler (varsayılan
  süre: teyitlilerin medyanı 25 dk). Hikâye sorunlarının ve barkod önce/sonra rakamlarının değişmemesi için kayıp
  yalnızca "sınıflandırılmamış"a gider (toplam ≈ +4.106 TL/yıl).
- **Bilinen tutarsızlık:** Demo verisi 30 Kasım'a kadar uzanır; panelden verilen cevap ise bilgisayarın o anki saatiyle
  kaydedilir. Bu yüzden bir cevabın zamanı, sorulan denemeden önce görünebilir.

## 13. Bilinen sınırlar

- **Saat dilimi yok:** Tüm zamanlar aynı yerel saat kabul edilir. Yaz saati geçişine denk gelen bir
  denemede 1 saatlik hata olabilir (Türkiye 2016'dan beri yaz saati uygulamıyor).
- **Ters zamanlı kayıtlar** (bitiş < başlangıç) veri hatasıdır ve hiç kabul edilmez.
- **Terk edilen işler (`TERK`):** Bitiş zamanı varsa diğer denemelerle aynı kural uygulanır
  (süre − beklenen). Aslında iş yapılmadığı için harcanan sürenin tamamı kayıp sayılabilir;
  bu sürümde muhafazakâr kural seçildi.
- **Kaçış tespiti:** Ajan kullanılmıyorsa sistem çalışanın başka araca geçtiğini kendiliğinden göremez;
  yalnızca işaretlerini yakalar ve çalışana sorar (Bölüm 16). Ajan kullanılıyorsa kurallarda tanımlı kaçış
  araçlarına geçiş ölçülür (Bölüm 19); kurallarda olmayan uygulamalar yine kaydedilmez.
- **Korelasyon nedensellik değildir:** Hatalı denemelerin daha uzun sürmesi, sürenin tamamen
  o hatadan kaynaklandığını kanıtlamaz.
- **Demo verileri simüle edilmiştir** ve öyle etiketlenir.

## 14. Grafikler (gösterim kuralları)

Grafikler yeni bir hesap yapmaz; tablolardaki rakamları gösterir. Her grafiğin sayısal karşılığı yanındaki tabloda
ve fareyle üzerine gelince çıkan ipucunda vardır.

| Grafik | Sekme | Biçim | Neden bu biçim? |
|---|---|---|---|
| Kök nedene göre kayıp | Kök nedene göre kayıp | Büyükten küçüğe yatay çubuklar, tek renk | Parçaları karşılaştırmak için aynı tabandan başlayan çubuklar pastadan doğru okunur. |
| İlk yıl net fayda | Net fayda | Sıfırın iki yanına çubuklar + kötümser–iyimser aralık çizgisi | Artı/eksi (kârlı/zararlı) bir yön bilgisidir; aralık, sonucun ne kadar kesin olduğunu gösterir. |
| Haftalık kayıp | Önce / sonra | Çizgi + iyileştirme tarihinde dikey işaret | Zaman içindeki eğilim; işaretten sonraki kısım vurgulu, öncesi gri. |

- **Eksenler sıfırdan başlar** ve "yuvarlak" değerlere genişletilir (`ChartScale`). Kesik eksen, farkları
  olduğundan büyük gösterirdi.
- **Renkler ölçülerek seçildi** (renk körlüğü simülasyonu ve zemine karşıtlık; doğrulama aracıyla):
  mavi `#2a78d6` (tek seri / kârlı / iyileştirme sonrası), kırmızı `#e34948` (zararlı), gri `#898781` (bağlam).
  Renk hiçbir zaman tek başına anlam taşımaz: lejant, değer yazıları, ipucu ve tablo aynı bilgiyi verir.
- Metinler seri renginde yazılmaz; yalnızca çubuk, çizgi ve noktalar renklidir.
- Panel açık temada çalışır; grafikler de yalnızca açık tema için ayarlanmıştır.

## 15. CSV dışa aktarma

- **Ne:** Öncelik listesi, **ekranda görüldüğü gibi**: seçili modül filtresi, seçili sıralama, kayıtlı varsayımlar.
- **Bilgi bloğu:** Dosyanın başında simüle veri etiketi, kurum, uygulama, kaynak, dönem, filtre, sıralama ve
  varsayımlar; bir boş satırdan sonra tablo. Dosya panelden ayrılınca da rakamların bağlamı yanında kalır.
  (Tabloyu başka bir programa aktaracak kişi ilk satırları atlamalıdır.)
- **Biçim (Türkçe Excel):** ayraç `;`, UTF-8 BOM (Türkçe karakterler bozulmasın), satır sonu CRLF.
  Sayılar hesaplanabilir: binlik ayraç yok, ondalık virgül (`28106,04`), 2 ondalık; birim sütun başlığında.
  Ekrandaki yuvarlanmış değerler değil, kesin değerler yazılır.
- **Geri ödeme:** "Geri ödeme (ay)" sayıdır (hemen = 0; hiç geri ödemiyorsa boş), "Geri ödeme durumu" metindir.
- **Güvenlik (CSV injection):** `=`, `+`, `-`, `@` (ve sekme / satır başı) ile başlayan metin hücrelerinin önüne
  `'` eklenir; Excel bunları formül olarak çalıştırmaz. Sayı hücrelerine dokunulmaz.
- Sayı biçimi bilgisayarın dil ayarından bağımsızdır: aynı veri her makinede aynı dosyayı üretir.

## 16. Şüpheli kaçış teyidi

- **Dürüst sınır:** Ajan yoksa sistem çalışanın başka araca geçtiğini **göremez**; yalnızca işaretlerini yakalar ve
  sorar. (Ajanla ölçüm ayrı bir veri kaynağıdır ve kendi korumalarıyla gelir: Bölüm 19.) Listede kişi adı değil anonim
  kod görünür.
- **Şüpheli deneme:** Denemede bir hata (sürtünme) olayı var **ve** iş terk edilmiş ya da süre beklenenin **2 katından**
  uzun **ve** kaçış kaydı yok **ve** daha önce sorulmamış. (Neden 2 kat, yavaşlık eşiği 1,33 değil? Soru yalnızca güçlü
  işarette sorulmalı; aksi hâlde çalışan soruya boğulur. Değiştirilebilir bir sabittir.)
- **Teyit edilmemiş şüphe:** Denemeye "şüpheli kaçış" kaynaklı bir kaçış olayı eklenir; güven katsayısı **0,30**
  (çalışan bildirimi 0,60 ve yönetici tahmini 0,50'nin altında; panelden değiştirilebilir). Süresi aynı iş türündeki
  teyit edilmiş kaçışların **medyanı**, hiç yoksa **15 dk**. Sorunu, denemedeki hatanın sorunudur (yoksa sınıflandırılmamış).
- **Cevap:** "Evet" → olay çalışan bildirimi olur, araç ve süre çalışanın verdiği değerlerdir. "Hayır" → şüpheli olay
  silinir; hatanın ölçülen kaybı kalır. Cevap ayrı bir tabloda (`escape_check`) saklanır: aynı deneme tekrar sorulmaz,
  kimin (anonim kod) ne zaman cevapladığının izi kalır. Cevap ve olay değişikliği tek işlemde yapılır.
- Hesaba etkisi için Bölüm 5'teki istisnaya bakın.
- **Kim neyi görür (onaylı tasarım):**
  - **Çalışan:** Soruyu kendi ekranında görür ve kendisi cevaplar (gerçek üründe ör. ERP bildirimi). Yalnızca
    **kendi** sorularını görür. Prototipte bu ekran Dosya → "Çalışan ekranı (simülasyon)" ile taklit edilir; "giriş"
    anonim kodun seçilmesidir.
  - **Yönetici:** Cevapları kişi bazında **görmez** ve cevap veremez. "Kaçış teyitleri" sekmesi iş türü başına
    **toplu** parametreleri gösterir: bekleyen / evet / hayır sayısı, kullanılan araçlar, sistem dışında ortalama süre.
    Kullanıcı kodu, tarih-saat ya da tek tek deneme yoktur; sorunu çözmek için bunlar gerekmez.
  - **Küçük grup koruması:** Bir iş türünde **3'ten az "evet"** varsa araç dağılımı ve ortalama süre gizlenir
    ("az teyit"); tek kişinin cevabı toplu rakamdan geri çıkarılamasın. Sayılar her zaman görünür. Eşik değiştirilebilir
    bir sabittir (`kMinimumGroupForDetails`).
- **Demodan bir gözlem:** Ana modüllerde yüzlerce şüpheye "hayır" denmiş görünür (simülatörde terk edilen işler gerçekte
  kaçış değil). Gerçek kullanımda "hayır" oranı yüksek bir iş türü, 2 kat kuralının orada fazla soru sorduğunu gösterir;
  eşik iş türüne göre ayarlanabilir (bilinen sınır, ileride).

## 17. Karşılaştırmalı kontrol (Bölüm 7.3)

- **Amaç:** Kaybın sorunlara atanması dolaylı bir kurala dayanır (Bölüm 5: fazla süre olaylara eşit bölünür). Kontrol bu
  atamayı ikinci, **bağımsız** bir yoldan sınar:
  **karşılaştırmalı tahmin = (hatalı medyan − hatasız medyan) × hatalı deneme sayısı**;
  **oran = atanan ölçülmüş dakika ÷ karşılaştırmalı tahmin.**
- **Gruplar:** Analiz dönemi ve aynı iş türü. Hatasız grup, beklenen süre için kullanılan "temiz deneme" tanımıdır
  (olaysız, sistemde tamamlanmış, aykırı değil). Hatalı grup, o soruna bağlı hata olayı olan, **tamamlanmış** (terk
  edilmemiş) ve aykırı olmayan denemelerdir. Terk edilenler dışarıda kalır: iş bitmediği için süreleri kısadır.
- **Atanan taraf:** Soruna atanan **ölçülmüş, ağırlıksız** dakika. Güven katsayısı ve tahmini kaçış süresi karışmasın diye.
- **Etiket:** Oran 1/1,5 – 1,5 arasında **"tutarlı"**; üstünde **"atama yüksek olabilir"** (kaybın bir kısmı başka
  nedenden olabilir); altında **"atama düşük olabilir"** (hafif yavaşlamalar yavaşlık eşiğinin altında kalıyor olabilir).
  Hatalı denemeler hatasızlardan yavaş değilse oran tanımsızdır; atanan kayıp varsa "atama yüksek olabilir".
  Gruplardan birinde **5'ten az** deneme varsa **"yetersiz veri"**. Eşikler değiştirilebilir sabitlerdir.
- **"Belirsiz (birlikte görülüyor)" (Tampon 13):** Sorunun ölçülen kaybının yarıdan fazlası başka bir sorundan
  ayrıştırılamadıysa (Bölüm 5) hatalı grup öteki sorunun etkisini de taşır; kontrol yorumlanamaz, oran gösterilmez.
- **"Atama düşük" artık yalnızca gösterge değil (Tampon 15):** Fark tahmin olarak kayba eklenir (Bölüm 5,
  "Karşılaştırmalı düzeltme"). Diğer etiketler önceliği ve TL'yi değiştirmez. Etiket ve oran düzeltme öncesi gösterilir.
- Sorun birden çok iş türünde görülüyorsa her iş türü kendi hatasızlarıyla ayrı karşılaştırılıp toplanır.
- **Kontrol, "atama düşük" dışında önceliği ve TL rakamlarını değiştirmez**; o durumda fark tahmin olarak eklenir (aşağıda).
- **Yorum sınırı:** Fark bir **korelasyondur, kesin neden değildir**: hatalı denemeler başka bir nedenle de (ör. zor bir
  kayıt) yavaş olabilir.
- **Büyüklük grupları (Tampon 12b):** Hatalı denemelerin hepsinin büyüklüğü biliniyorsa ve hatalı deneme olan her
  büyüklük grubunda en az 5 hatasız ve 5 hatalı deneme varsa, karşılaştırma grupların **içinde** yapılıp toplanır
  (beklenen süreyle aynı gruplar). Aksi hâlde iş türü genelinde yapılır.
- **Demo:** Dört sorunun dördü de "tutarlı" (oran 0,98 – 1,09). Simüle veri atama kuralının varsaydığı mekanizmayla
  üretildiği için bu, kodun doğru çalıştığını gösterir, kuralın gerçek dünyada geçerli olduğunu değil. Gerçek veride
  kontrolün değeri, tutarsız çıkan sorunları yakalamaktır.

## 18. CSV içe aktarma (Tampon 17)

Ayrıntılı biçim ve örnekler: [`ICE_AKTARMA.md`](ICE_AKTARMA.md). Hesaplara etkisi olan kurallar:

- **Yeni kurum, aynı veritabanı:** İçe aktarılan veri ayrı bir kurumdur; demo verisiyle karışmaz. Varsayımlar o an
  paneldeki kurumdan kopyalanır, yatırım tutarı boştur.
- **Eksik sorun bilgisi:** `sorunlar.csv`'de olmayan sorun → kök neden Teknik hata, maliyet 0 ("maliyet girilmemiş
  olabilir" uyarısı), giderilebilir oran 0,5 (senaryo 0,3–0,7). Listede oran verilmişse senaryo aralığı oran ± 0,2.
- **Olaylar:** Her sorun bir hata olayı (OTOMATIK, şiddet 2); hata tekrarı ve kaçış ilk soruna bağlanır. Kaçış kaynağı
  çalışan bildirimidir (güven 0,6). Sorunsuz ama tekrarlı hata → sınıflandırılmamış.
- **Analiz dönemi:** Verideki son tam takvim ayı (ay kenarlarında 3 gün hoşgörü); tam ay yoksa verinin tamamı (uyarılı).
  Önceki veri beklenen süre ve yıllık hacim için geçmiş olarak kullanılır.
- **Ya hepsi ya hiçbiri:** Tek satır hatalıysa hiçbir şey eklenmez; yazma tek işlemdedir (iç içe işlemler SAVEPOINT).
- **KVKK:** Kullanıcı kodu anonim olmalıdır; AppPulse kişi adlarını maskelemez.

## 19. Ajanla ölçüm ve "Nerede kaybediliyor?" (Tampon 18)

Ayrıntılı rehber: [`AJAN.md`](AJAN.md).

- **Karar değişikliği (23.11.2026):** İlk sürümdeki "çalışanın bilgisayarındaki uygulamalar izlenmez" kuralı, AppPulse'un
  herhangi bir sisteme bağlanıp orada geçen süreyi ölçebilmesi için değiştirildi. Korumalar: yalnızca kurallardaki
  programlar; ham pencere başlığı saklanmaz (ekran adına çevrilir); kurala uymayan pencere "DIGER" (adı yazılmaz);
  rastgele anonim kod (kişi adından türetilmez; **yönetici kişilerin isimlerini görmez**); ilk açılışta aydınlatma ve
  onay; görünür tepsi simgesi, duraklatma.
- **Ölçümden işe:** Bir ekranda geçen süre bir iştir; başka ekrana geçmek işi bitirir; 5 dk'dan uzun ayrılmak işi
  ayrıldığı anda bitirir; 2 dk'dan uzun boşta kalma düşülür; kaçış aracındaki süre (≤ 60 dk) eklenir, dönülmezse iş
  başka yolda bitmiş sayılır; 30 sn'den kısa iş gürültüdür. Sonrası CSV içe aktarmayla **aynıdır** (Bölüm 18):
  beklenen süre, kayıp, dağıtma, düzeltmeler, yıllıklandırma değişmez.
- **Güven:** Ajanın ölçtüğü süreler ve hata pencereleri OTOMATİK (0,90) kaynaklıdır; kaçışlar çalışan bildirimi (0,60)
  sayılır (kuralla tanınan araç geçişi, çalışanın teyidi değil; temkinli seçim).
- **Nerede kaybediliyor?** Kayıp modül × iş türü (ekran / süreç) başına da toplanır. Sınıflandırılmamış kayıp da yerine
  yazılır; karşılaştırmalı düzeltme (Bölüm 5) sorunun hatalı denemelerinin iş türlerine hatalı deneme sayısıyla orantılı
  dağıtılır. Bu yüzden **yerlerin toplamı = yıllık kayıp**. Kişi bazında hiçbir şey gösterilmez.
- **Sınırlar:** Yalnızca Windows; ekran ayrımı pencere başlığına bağlı; hata penceresi olmadan yavaşlayan işin nedeni
  bilinmez (sınıflandırılmamış); terk ayırt edilemez; işin başı ve sonu tahmindir.

## 20. Kararın dayandığı veri miktarı (Tampon 21d)

- **Gözlem:** Dönemde sorunun görüldüğü (tamamlanmış) deneme sayısı.
- **Eşikler:** 10'dan az **yetersiz** (öncelik listesinde "Az veri (n gözlem): karar kesin değil" uyarısı), 10–29
  **sınırlı**, 30 ve üstü **yeterli**. Neden 30? Medyan karşılaştırmaları grup başına en az 5 denemeyle yapılıyor
  (Bölüm 7); bir sorunun birkaç iş türüne yayılıp her birinde bu eşiği aşması için kabaca 30 gözlem gerekir. Kesin bir
  istatistik sınırı değil, temkinli bir kuraldır.
- **Karar değişmez:** Az veri bir öneriyi iptal etmez; yöneticiye "bu rakam az kayda dayanıyor, önce veri biriktir ya da
  incele" der. Sağlamlık (senaryolar) ile karıştırılmamalı: sağlamlık varsayımlara, bu ise veri miktarına bakar.
