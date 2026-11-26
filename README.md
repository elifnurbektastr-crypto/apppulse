# AppPulse

**Şirketlerin yazılım yatırımının neden karşılığını vermediğini ölçen, yazılımdan bağımsız bir karar destek platformu (prototip).**

AppPulse hata saymaz; her sorunun şirkete **kaç saat ve kaç TL** kaybettirdiğini hesaplar, çalışanların sistemi
bırakıp başka araca (Excel vb.) kaçtığını görünür yapar ve **hangi düzeltmenin en çok fayda sağlayacağını** sıralar.

> Proje, OOP dersinde anlatılan bir problemden yola çıkar: milyonlarca liralık bir yazılım sürekli hata verdiği için
> çalışanlar kullanmak istemiyor, şirket ise yatırımı yüzünden kullanılmasını istiyor. AppPulse o şirkete özel değil;
> farklı şirketlerin ve yazılımların kullanabileceği genel bir ürün olarak tasarlandı.
> Ayrıntılı tasarım: [`PROJE_OZETI.md`](PROJE_OZETI.md)

⚠ **Demo verileri simüle edilmiştir** ve gerçek bir şirkete ait değildir. Panelde ve konsol çıktısında açıkça etiketlenir.

---

## Durum

| İş birimi | İçerik | Durum |
|---|---|---|
| 1 — Çekirdek sistem | Domain, SQLite RAII katmanı, repository'ler, ERP simülatörü, beklenen süre ve kayıp süre, TL ve önceliklendirme, Qt paneli | ✅ Tamam |
| 2 — Kök neden ayrımı | Nedene göre önerilen aksiyon ve sorumlu, kök nedene göre kayıp dağılımı, panelde değiştirilebilir kök neden | ✅ Tamam |
| 3 — Duyarlılık analizi | Kötümser / beklenen / iyimser senaryolar, sağlamlık etiketi, kayıp ve net fayda aralıkları | ✅ Tamam |
| 4 — Geri ödeme süresi | Üç senaryolu geri ödeme süresi, panelde geri ödemeye göre sıralama | ✅ Tamam |
| 5 — Yatırım sızıntısı | Yıllık kayıp / yatırım tutarı (senaryo aralığıyla), modül katkısı, panelden girilebilen yatırım | ✅ Tamam |
| Tampon — önce/sonra | Uygulanan iyileştirmelerin gerçekleşen ve tahmini tasarrufu, gerçekleşme oranı | ✅ Tamam |
| Tampon — grafikler | Kök neden çubukları, net fayda (aralıklı), haftalık önce/sonra çizgisi; fareyle ipucu | ✅ Tamam |
| Tampon — CSV | Öncelik listesini Türkçe Excel uyumlu CSV'ye aktarma (bilgi bloğu, formül koruması) | ✅ Tamam |
| Tampon — kaçış teyidi | Şüpheli kaçış tespiti, "Bu işi başka yolla mı yaptın?" cevabı, düşük güvenle hesaba katma | ✅ Tamam |
| Tampon — karşılaştırmalı kontrol | Atanan kaybın hatalı/hatasız medyan farkıyla bağımsız kontrolü (Bölüm 7.3) | ✅ Tamam |
| Tampon — geri bildirim | Kaydetmede "önce → sonra" mesajı, kaydedilmemiş değişiklik uyarısı, sıralama oku, eylem mesajları | ✅ Tamam |
| Tampon — doğrulama | Gerçek kaybı bilinen 5 senaryoyla yöntemin sınanması (`docs/DOGRULAMA.md`) | ✅ Tamam |
| Düzeltme — S1 | Beklenen süre iş büyüklüğüne göre; karşılaştırmalı kontrol büyüklük gruplarında | ✅ Tamam (kısmi) |
| Düzeltme — S2 | Birlikte görülen sorunlarda kayıp tek başına etkiye göre; ayrılamayanlar "ayrıştırılamadı" uyarısıyla | ✅ Tamam |
| Düzeltme — S4 | Yıllıklandırma iş hacmine göre (elle yıllık işlem sayısı > son 365 gün > geçmiş ortalaması), "dönem tipik olmayabilir" uyarısı | ✅ Tamam |
| Yeniden düzenleme — MainWindow | 1.284 satırlık pencere, ekran bölümü başına bir sınıfa bölündü (IDashboardView, Qt sinyalleri); görünüm piksel piksel aynı | ✅ Tamam |
| Düzeltme — S3 | Eşiğin altında kalan hafif yavaşlama, kontrol "atama düşük" dediğinde karşılaştırmalı tahminle eklenir | ✅ Tamam |
| CSV içe aktarma | Kendi verini `denemeler.csv` (+ isteğe bağlı `sorunlar.csv`) ile yükle; yeni kurum, son tam ay, ya hepsi ya hiçbiri (`docs/ICE_AKTARMA.md`) | ✅ Tamam |
| Dağıtım paketi | Kurulumsuz zip (Release, Qt ve VC++ DLL'leri, şema, örnekler); Türkçe karakterli klasörlerde de çalışır | ✅ Tamam |
| Ölçüm ajanı | Herhangi bir sisteme bağlanır: kurallarla ekranları tanır, süreyi ölçer, ortak klasöre anonim günlük yazar; KVKK korumaları (`docs/AJAN.md`) | ✅ Tamam |
| Nerede kaybediliyor? | Kayıp modül × ekran / iş türü başına; yerlerin toplamı = yıllık kayıp; kişi bazında bilgi yok | ✅ Tamam |
| Karar desteği | Hesap dökümü, bütçe planlayıcı (en iyi düzeltme kombinasyonu), düzeltme kaydı (önce/sonra); 5 şirket senaryosuyla doğrulandı (`docs/TEST_RAPORU.md`) | ✅ Tamam |
| Çok dillilik | 11 dil (Türkçe, English, Deutsch, Français, Español, Italiano, Português, Русский, العربية, 简体中文, 日本語); Arapçada sağdan sola; sayı/tarih biçimi dile göre (`tools/ceviri.py`) | ✅ Tamam |
| Özelleştirme | Açık/koyu tema, vurgu rengi, yazı boyutu, para birimi simgesi, Genel bakış kartları; maliyet ve oran panelden düzenlenir; veri kaynağı ve dönem seçimi | ✅ Tamam |
| Yönetici arayüzü | Sol menü, "Genel bakış" (kartlar, haftalık eğilim, nedenler, yerler, ilk 3 karar); açıklamalar ⓘ ipuçlarında | ✅ Tamam |

484 birim ve entegrasyon testi, tümü geçiyor. Derleme `/W4` seviyesinde uyarısız.

**Demonun ana mesajları:**
1. **En pahalı sorun en öncelikli olan değildir.** Demo verisinde "Stok kaydında zaman aşımı" yıllık kaybı en yüksek
   sorundur (≈ 88.400 TL) ama çözümü pahalı olduğu için 3. sıradadır; ucuz ve etkili çözümlü "Fatura ekranı karmaşık" 1. sıradadır.
2. **Her yavaşlık "kodu düzeltin" demek değildir.** Sınıflandırılmış kaybın %56'sı teknik değildir: arayüz, eğitim ve
   süreç kaynaklıdır; öneri ve sorumlu kök nedene göre değişir.
3. **En pahalı sorunun çözümü en riskli yatırımdır.** Ucuz çözümlü iki sorun her senaryoda kârlıdır ("Sağlam");
   en pahalı sorunun 40.000 TL'lik çözümü kötümser senaryoda zarar ettirir ("Varsayıma bağlı": −8.990 … 39.409 TL).
4. **İlk yıl kârlı olmamak, hiç geri ödememek değildir.** Ucuz çözümler 1,5–1,8 ayda kendini öder; "kârlı değil"
   görünen onay akışı düzeltmesi ise ≈ 34 ayda (kötümser 64,5 ay) geri öder.
5. **Yatırımın yılda yaklaşık %13,6'sı boşa gidiyor.** 2.500.000 TL'lik ERP yatırımına karşı yıllık 339.338 TL kayıp
   (senaryo aralığı %11,9 – %15,2).
6. **Tahmini tasarruf ≠ gerçekleşen tasarruf.** 9 Kasım'da düzeltilen barkod hatasında yıllık kayıp 75.255 TL'den
   37.797 TL'ye indi: gerçekleşen tasarruf 37.458 TL, tahmin edilenin (52.679 TL) yaklaşık %71'i.
7. **Sistem kaçışı göremez, sorar.** Hata sonrası terk edilen işler "şüpheli kaçış" olarak işaretlenir ve
   çalışana "Bu işi başka yolla mı yaptın?" diye sorulur. Teyit edilmemiş şüphe düşük güvenle (0,30) hesaba girer;
   "evet" denince çalışan bildirimi (0,60) olur, "hayır" denince kalkar. Demoda 3 şüphe cevap bekliyor.

---

## Kurulum

### Gereksinimler

| Araç | Not |
|---|---|
| Visual Studio 2022 | "C++ ile masaüstü geliştirme" iş yükü (MSVC derleyicisi) |
| CMake ≥ 3.20 | `winget install Kitware.CMake` |
| Git | |
| Qt 6 (isteğe bağlı) | Yalnızca panel için. Yoksa panel atlanır; çekirdek, testler ve konsol demosu yine derlenir. |

GoogleTest ve SQLite **ayrıca kurulmaz**: CMake ilk yapılandırmada belirli sürümleri indirir (SQLite indirmesi SHA256 ile doğrulanır).

**Qt kurulumu** (hesap gerektirmez, Python gerekir):

```
python -m pip install aqtinstall
python -m aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O C:\Qt
```

Qt'yi Türkçe karakter içermeyen bir yola kurun (örn. `C:\Qt`). Farklı bir yere kurduysanız yapılandırırken
`-DAPPPULSE_QT_DIR=<yol>/6.8.3/msvc2022_64` verin.

### Derleme ve test

Proje klasöründe (`C:\dev\apppulse`):

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## Başka bilgisayara taşıma (dağıtım paketi)

Kurulum gerektirmeyen bir zip üretilir; Visual Studio ya da Qt kurulu olmayan bir Windows bilgisayarda çalışır:

```
cmake --build build --config Release --target apppulse_ui
cpack --config build/CPackConfig.cmake -C Release      -> build/AppPulse-0.1.0-win64.zip
```

Zip'te: Release program, Qt DLL'leri, Visual C++ çalışma zamanı DLL'leri (programın yanında), `data/schema.sql`,
`data/import/ornek`, `data/import/kabul_testi` ve `BENIOKU.txt`. Zip **yazılabilir** bir klasöre açılır (Belgeler,
Masaüstü; "Program Files" değil): veritabanı programın yanında oluşur. Program şemayı önce kendi yanındaki `data/`
klasöründe arar; Türkçe karakterli klasörlerde de çalışır. **Doğrulama:** Paketteki `kabul_testi` yüklenir, rakamlar
`BEKLENEN_SONUCLAR.md` ile aynı olmalı.

## Çalıştırma

| Program | Komut | Ne yapar? |
|---|---|---|
| **Panel** | `build\src\ui\Debug\apppulse_ui.exe` | İlk açılışta demo verisini oluşturur (birkaç saniye), sonra mevcut veriyi kullanır. |
| **Konsol demosu** | `build\src\demo\Debug\apppulse_demo.exe [veritabani] [tohum]` | Demo verisini baştan kurar, modül raporlarını ve şirket geneli öncelik listesini yazdırır. Türkçe karakterler için önce `chcp 65001`. |
| **Doğrulama deneyi** | `build\src\validation\Debug\apppulse_validation.exe [tohum]` | Gerçek kaybı bilinen 5 senaryoyu üretip AppPulse'un bulduğuyla karşılaştırır. Sonuçlar ve yorumlar: [`docs/DOGRULAMA.md`](docs/DOGRULAMA.md). |

Panelde denenebilecekler:
- **Kendi verini yükle:** Dosya → CSV'den veri yükle… (Ctrl+O) → `data/import/ornek` klasörünü seç. 900 deneme
  "CSV: ornek" adlı yeni bir kurum olarak eklenir, dönem otomatik Ekim 2026 olur; demo verisine dokunulmaz. Dosya →
  Demo verisine dön ile geri dönülür. Biçim ve kurallar: [`docs/ICE_AKTARMA.md`](docs/ICE_AKTARMA.md).
- **Ajan verisini yükle:** Dosya → Ajan günlüklerini yükle… (Ctrl+L) → `data/import/ajan_ornek` (3 anonim çalışanın
  günlükleri, 1.437 iş). "Nerede kaybediliyor?" sekmesi kaybın yerini gösterir (Satış · teklif_hazırlama %65).
  Ajanın kurulumu, kuralları ve KVKK: [`docs/AJAN.md`](docs/AJAN.md).
- **Kabul testi:** Aynı yolla `data/import/kabul_testi` yüklenir. Veri gürültüsüzdür; panelde görünen her rakam
  [`BEKLENEN_SONUCLAR.md`](data/import/kabul_testi/BEKLENEN_SONUCLAR.md) ile kuruşu kuruşuna karşılaştırılır (aynı
  kontrol otomatik: `AcceptanceDataTest`).
- **Varsayımları değiştir:** Saatlik maliyeti 300'den 450'ye çıkar → kaydetmeden önce turuncu "Kaydedilmemiş
  değişiklik var" uyarısı çıkar → "Kaydet ve yeniden hesapla" → tüm TL'ler 1,5 katına çıkar ve durum çubuğu ne
  değiştiğini yazar ("saatlik maliyet 300 → 450 TL/saat. Yıllık kayıp … → …"). Değişiklik yoksa "Değişiklik yok" der.
- **Senaryo aralığını genişlet:** "Güven payı (senaryo)" 0,10 → 0,20 → kaydet. Kayıp ve net fayda aralıkları genişler,
  beklenen değerler değişmez; bazı sorunların sağlamlık etiketi değişebilir.
- **Kök nedeni değiştir:** "Stok kaydında zaman aşımı" satırında Teknik hata → Eğitim eksiği. Önerilen aksiyon
  "Eğitim ver" olur, net fayda (öncelik) değişmez, kök neden dağılımı güncellenir.
- **Sorunlar sekmesi:** Tüm açık sorunlar yıllık kayba göre sıralı; "Öncelik listesinde" sütunu öncelik listesindeki
  yerini gösterir (en pahalı sorun 3. sırada). "Karşılaştırmalı kontrol" sütunu atamanın bağımsız kontrolüdür: hatalı ve
  hatasız denemelerin medyan farkı atanan kayıpla tutarlı mı? Üzerine gelince medyanlar ve deneme sayıları görünür.
  Demoda dördü de "tutarlı" (oran 0,98 – 1,09). Kurallar: `docs/VARSAYIMLAR.md` Bölüm 17.
- **Birlikte görülen sorunlar (S2 düzeltmesi):** Bir denemede iki sorun varsa kayıp, her sorunun tek başına görüldüğü
  denemelerdeki etkisine göre paylaştırılır. Yeterli tek başına deneme yoksa satır "Uyarı" sütununda **"Kayıp
  ayrıştırılamadı (birlikte görülüyor)"**, durumda **"(?)"** taşır. Demoda bu durum yok; görmek için
  `data/elle_test.sql` B bölümünü çalıştır. Kurallar: `docs/VARSAYIMLAR.md` Bölüm 5.
- **Grafikler:** "Net fayda" sekmesinde hangi düzeltmenin her senaryoda kârlı olduğunu, "Önce / sonra" sekmesinde
  barkod hatasının haftalık kaybının 9 Kasım'dan sonra düştüğünü gör. Çubuk ya da noktanın üzerine gelince kesin
  değerler çıkar. Grafik kuralları: [`docs/VARSAYIMLAR.md`](docs/VARSAYIMLAR.md) Bölüm 14.
- **Modül filtresi:** Tek bir modülün göstergeleri ve önceliği (sızıntı kartı o modülün katkısını gösterir).
- **Yatırım tutarını sil:** "Yatırım tutarı" alanını boşalt → kaydet. Sızıntı kartı "girilmemiş" der; tutar uydurulmaz.
- **Yıllık işlem sayısını gir (S4 düzeltmesi):** Modül filtresinden "Stok"u seç → "Yıllık işlem sayısı"na 5.000 yaz →
  kaydet. Yıllık kayıp 171.531 TL'den 79.366 TL'ye iner ve "Stok kaydında zaman aşımı" önerilmez olur: Yıllık hacim
  varsayımı kararı değiştirebilir. Boşaltıp kaydedince veriden tahmine döner (kart notu hacmin kaynağını söyler).
  Kurallar: `docs/VARSAYIMLAR.md` Bölüm 4.
- **Sırala: Geri ödeme süresi:** En hızlı geri ödenen üstte; "ÖNERİLİR" etiketleri değişmez. Geri ödeme hücresinin
  üzerine gelince kötümser / iyimser süre görünür.
- **Kaçış teyitleri:** Yönetici sekmesi kimlik göstermez; iş türü başına bekleyen / evet / hayır sayısı, kullanılan
  araçlar ve ortalama süre (3'ten az "evet" varsa araç ve süre gizlenir). Soruyu çalışan cevaplar:
  **Dosya → Çalışan ekranı (simülasyon)** → anonim kodu seç (ör. `sim-u03`) → kendi sorunu "Evet" (araç, dakika) ya da
  "Hayır" ile cevapla → kapatınca panel yeniden hesaplar (teyit güveni 0,30'dan 0,60'a çıkarır).
  Kurallar: `docs/VARSAYIMLAR.md` Bölüm 16.
- **Dosya → Öncelik listesini CSV olarak dışa aktar… (Ctrl+E):** Ekrandaki liste (filtre ve sıralamayla), başında
  simüle veri etiketi ve varsayımlar. Excel'de çift tıklayınca sütunlar ayrılır, sayılar hesaplanabilir.
  Konsol demosu da aynı dosyayı `build\` klasörüne yazar. Kurallar: [`docs/VARSAYIMLAR.md`](docs/VARSAYIMLAR.md) Bölüm 15.
- **Dosya → Demo verisini yeniden oluştur.**

---

## Mimari

```
apppulse/
├─ CMakeLists.txt
├─ data/schema.sql          SQLite şeması (tek kaynak)
├─ data/import/ornek/       Örnek içe aktarma verisi (kendi verin data/import/ altında, depoya girmez)
├─ docs/                    VARSAYIMLAR.md, DOGRULAMA.md, ICE_AKTARMA.md, SINIF_DIYAGRAMI.md
├─ src/
│  ├─ domain/               Saf C++: varlıklar, olaylar, enum'lar, repository ARAYÜZLERİ
│  ├─ application/          Hesaplar: beklenen süre, kayıp, TL, öncelik, panel verisi
│  ├─ infrastructure/       SQLite (RAII), repository uygulamaları, simülatör, demo senaryosu
│  ├─ ui/                   Qt Widgets paneli: MainWindow + ekran parçaları (IDashboardView)
│  ├─ agent/                Ölçüm ajanı (Windows): tepsi uygulaması + pencere okuma
│  └─ demo/                 Konsol demo programı
└─ tests/                   domain, application, infrastructure testleri (GoogleTest)
```

**Bağımlılık kuralı** (yalnızca içe doğru):

```
ui ──▶ application ──▶ domain ◀── infrastructure
                                  (domain'deki arayüzleri uygular)
```

- `domain` hiçbir şeye bağımlı değildir (Qt yok, SQLite yok).
- `application` yalnızca `domain`'i görür; veriye repository **arayüzleri** üzerinden ulaşır.
  Bu yüzden tüm hesaplar veritabanı olmadan, sahte depolarla test edilir.
- `infrastructure` domain arayüzlerini uygular (Dependency Inversion).
- `ui` iş kuralı içermez. `MainWindow` yalnızca parçaları yerleştirir, veriyi dağıtır ve olayları yönetir; her ekran
  bölümü kendi sınıfıdır (`SummaryCards`, `PriorityTable`, beş sekme, `AssumptionsPanel`). Veri gösteren parçalar
  `IDashboardView::showData` arayüzünü uygular; `refresh()` listeyi dolaşıp hepsine aynı veriyi verir
  (çok biçimlilik). Parçalar MainWindow'a Qt sinyalleriyle haber verir (Observer): kök neden değişti, varsayımlar
  kaydedildi, bekleyen kaçış sayısı.
- `ui`'daki pencere yalnızca `application` ve domain arayüzlerini görür. Somut sınıflar yalnızca
  `main.cpp` dosyalarında (kompozisyon kökü) oluşturulup birbirine bağlanır.

**CMake hedefleri:** `apppulse_domain` (statik) · `apppulse_core` (application + infrastructure, statik) ·
`apppulse_ui` (Qt paneli) · `apppulse_demo` (konsol) · `apppulse_tests`

### Tasarım desenleri ve OOP kavramları — nerede, neden?

| Kavram | Nerede | Neden |
|---|---|---|
| **Kalıtım + polimorfizm** | `UsageEvent` ← `FrictionEvent`, `WorkaroundEvent` | İki olay türü kayıp süreyi **farklı** tahmin eder (`estimatedLostMinutes`). Kalıtım yalnızca burada. |
| **Strategy** | `IBaselineCalculator` (Manuel / Medyan / Fallback), `ICostCalculator`, `IPrioritizationStrategy` | Yöntem değişebilir; kullanan kod değişmeden yeni yöntem eklenir. |
| **Repository + Dependency Inversion** | `domain/I*Repository.h` ← `infrastructure/Sqlite*Repository` | İş mantığı veritabanından bağımsız; testler sahte depolarla çalışır. |
| **Adapter** | `IEventSourceAdapter` ← `SimulatorAdapter` | Her veri kaynağı (simülatör, ileride CSV / gerçek ERP) aynı arayüze çevrilir. |
| **RAII** | `SqliteDatabase` (elle, Rule of Five), `SqliteStatement` (`unique_ptr` + özel silici, Rule of Zero), `SqliteTransaction` (commit edilmezse ROLLBACK) | Kaynaklar her durumda, istisna fırlasa bile, otomatik bırakılır. |
| **Akıllı işaretçi / tek sahiplik** | `TaskAttempt` olaylarını `unique_ptr` ile sahiplenir; kopyalanamaz, taşınabilir | "Kim siler?" sorusu tasarımla cevaplanır. |
| **Özel istisna sınıfları** | `DomainError` (iş kuralı), `DatabaseError` (altyapı) | Üst katman hata türlerini ayırabilir. |
| **Template Method** | `ChartWidget` ← `RankedBarChart`, `DivergingRangeChart`, `WeeklyTrendChart` | Zemin, başlık, boş durum ve ipucu akışı tabanda bir kez yazılır; her grafik yalnızca kendi çizimini yazar. |
| **Kompozisyon kökü** | `src/ui/main.cpp`, `src/demo/main.cpp` | Somut sınıflar tek yerde bağlanır. |
| **Tablo ile eşleme (bilinçli olarak kalıtım YOK)** | `RootCauseAdvisor` (kök neden → aksiyon), `Enums.cpp` | Davranış farkı yok, yalnızca farklı metin/sorumlu var; gereksiz desen eklenmedi. |

Her sınıfın başında "bu neden böyle? / alternatif" notları vardır.

---

## Belgeler

- [`PROJE_OZETI.md`](PROJE_OZETI.md) — amaç, ürün tanımı, hesaplama modeli, onaylanan tasarım kararları
- [`docs/VARSAYIMLAR.md`](docs/VARSAYIMLAR.md) — rakamların dayandığı tüm varsayımlar ve bilinen sınırlar
- [`docs/DOGRULAMA.md`](docs/DOGRULAMA.md) — yöntemin gerçek kaybı bilinen senaryolarla sınanması: nerede doğru,
  nerede yanılıyor, karşılaştırmalı kontrol neyi yakalıyor
- **Çeviriler:** `translations/kaynak/<dil>.json` (Türkçe metin → çeviri). `python tools/ceviri.py kaynak` çevrilecek metinleri, `derle` Qt `.ts` dosyalarını ve kapsama raporunu üretir; derleme `.qm`'e çevirir. Çeviriler yazar tarafından hazırlandı ve yer tutucuları otomatik denetlendi; özellikle Arapça, Çince ve Japonca anadili olan biri tarafından gözden geçirilmelidir. Kurum, modül ve sorun adları veridir, çevrilmez.
- [`docs/TEST_RAPORU.md`](docs/TEST_RAPORU.md) — karar doğrulaması: 5 şirket senaryosu, beklenen ↔ gerçekleşen kararlar
- [`docs/AJAN.md`](docs/AJAN.md) — ölçüm ajanı: KVKK (ne kaydedilir / kaydedilmez), kurulum, kural yazma, sınırlar
- [`docs/ICE_AKTARMA.md`](docs/ICE_AKTARMA.md) — kendi verini CSV ile yükleme: dosya biçimi, denetim, dönem, sınırlar
- [`docs/SINIF_DIYAGRAMI.md`](docs/SINIF_DIYAGRAMI.md) — koddaki güncel sınıf diyagramı ve özetteki diyagramdan farklar
- [`data/schema.sql`](data/schema.sql) — veritabanı şeması
