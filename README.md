# AppPulse

**Kurumsal yazılımlardaki verimlilik kaybını TL cinsinden ölçen ve düzeltmeleri net faydaya göre sıralayan karar destek sistemi.**

[![CI](https://github.com/elifnurbektastr-crypto/apppulse/actions/workflows/ci.yml/badge.svg)](https://github.com/elifnurbektastr-crypto/apppulse/actions/workflows/ci.yml) [![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

C++17 · Qt 6 · SQLite · CMake · 491 otomatik test · Windows

**İndir:** [Windows için kurulumsuz paket (zip)](https://github.com/elifnurbektastr-crypto/apppulse/releases/latest): aç, `apppulse_ui.exe` dosyasını çalıştır.

[English README](README.en.md)

## Problem

Bir şirket ERP ya da CRM gibi bir yazılıma büyük para yatırır, ama yazılım karşılığını vermez. Çalışanlar sistemi
yavaş ve hatalı bulup işi Excel'de yapmaya döner; yönetim ise "bu kadar para verdik, kullanılacak" der. İki taraf da
haklı olabilir, ama ortada rakam yoktur: Hangi ekran ne kadar zaman kaybettiriyor, bunun yıllık maliyeti ne, hangi
düzeltme kendini en hızlı öder?

AppPulse bu soruları rakamla cevaplar:

- Her sorunun şirkete yılda **kaç saat ve kaç TL** kaybettirdiğini hesaplar.
- Çalışanların sistemi bırakıp başka araca **kaçtığı** işleri görünür yapar.
- Düzeltmeleri maliyetine, etkisine ve belirsizliğine göre sıralar; bütçe verilince **en iyi düzeltme kombinasyonunu** seçer.
- Belirli bir yazılıma bağlı değildir: veriyi küçük bir ölçüm ajanından, CSV dosyasından ya da simülatörden alır.

> **Demo verileri simüle edilmiştir** ve gerçek bir şirkete ait değildir. Panelde, raporda ve konsol çıktısında
> açıkça etiketlenir.

## Ekran görüntüleri

![Genel bakış](docs/gorseller/genel_bakis.png)

| Kararlar: öncelik listesi | Bütçe planı |
|---|---|
| ![Kararlar](docs/gorseller/kararlar.png) | ![Bütçe planı](docs/gorseller/butce_plani.png) |

| "Nasıl hesaplandı?" hesap dökümü | Koyu tema |
|---|---|
| ![Hesap dökümü](docs/gorseller/hesap_dokumu.png) | ![Koyu tema](docs/gorseller/genel_bakis_koyu.png) |

## Özellikler

| Alan | Ne yapar? |
|---|---|
| Kayıp hesabı | Her iş için beklenen süre (iş büyüklüğüne göre), kayıp süre ve TL karşılığı. Aynı denemede birden çok sorun varsa kayıp, her sorunun tek başına etkisine göre paylaştırılır. Yıllık tahmin iş hacmine göre yapılır. |
| Kök neden | Teknik hata, arayüz, eğitim eksiği, süreç. Önerilen aksiyon ve sorumlu kök nedene göre değişir. |
| Belirsizlik | Kötümser, beklenen ve iyimser senaryo; her karar için sağlamlık etiketi; geri ödeme süresi; kararın kaç ölçüme dayandığı. |
| Karar desteği | Öncelik listesi, bütçe planlayıcı (bütçeye sığan en iyi düzeltme kombinasyonu), "Nasıl hesaplandı?" hesap dökümü, düzeltme kaydı ve gerçekleşen tasarrufun tahminle karşılaştırılması. |
| Yatırım sızıntısı | Yıllık kaybın yazılım yatırımına oranı ve hangi modülün ne kadar katkı yaptığı. |
| Kaçış tespiti | Hata sonrası terk edilen işler "şüpheli kaçış" olarak işaretlenir ve çalışana sorulur. Teyit edilmemiş şüphe düşük güvenle hesaba girer. Yönetici kimlik görmez. |
| Veri kaynakları | Ölçüm ajanı (KVKK korumalı, anonim), CSV içe aktarma, simülatör. Veri kaynağı ve dönem panelden seçilir. |
| Raporlama | Yönetici raporu (PDF), öncelik listesini Excel uyumlu CSV olarak dışa aktarma. |
| Arayüz | Sol menü, genel bakış kartları, grafikler. Açık ve koyu tema, vurgu rengi, yazı boyutu, para birimi. Çözüm maliyeti ve giderilebilir oran tablodan düzenlenir. |
| Dil | Türkçe (kaynak dil) ve İngilizce. Ayrıca deneysel olarak Almanca, Fransızca, İspanyolca, İtalyanca, Portekizce, Rusça, Arapça (sağdan sola), Çince ve Japonca. Sayı ve tarih biçimleri dile göre değişir. |
| Doğrulama | Gerçek kaybı bilinen 5 senaryoyla yöntemin sınanması ([`docs/DOGRULAMA.md`](docs/DOGRULAMA.md)); 5 şirket senaryosunda doğru kararın veri üretilmeden önce yazılıp otomatik testle denetlenmesi ([`docs/TEST_RAPORU.md`](docs/TEST_RAPORU.md)); kuruşu kuruşuna kabul testi. |

491 birim ve entegrasyon testi, tümü geçiyor. Derleme `/W4` seviyesinde uyarısız. Hesapların hepsi Qt'siz ve
veritabanısız, sahte depolarla test edilir.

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
├─ data/import/             Örnek, kabul testi, ajan ve senaryo verileri (kendi verin buraya, depoya girmez)
├─ docs/                    Varsayımlar, doğrulama, test raporu, ajan, içe aktarma, sınıf diyagramı
├─ packaging/               Dağıtım paketine giren BENIOKU.txt ve örnek ajan kuralları
├─ src/
│  ├─ domain/               Saf C++: varlıklar, olaylar, enum'lar, repository ARAYÜZLERİ
│  ├─ application/          Hesaplar: beklenen süre, kayıp, TL, öncelik, senaryolar, bütçe planı, panel verisi
│  ├─ infrastructure/       SQLite (RAII), repository uygulamaları, CSV ve ajan içe aktarma, simülatör
│  ├─ ui/                   Qt Widgets paneli: MainWindow + sayfalar (IDashboardView), grafikler, PDF raporu
│  ├─ agent/                Ölçüm ajanı (Windows): tepsi uygulaması + pencere okuma
│  ├─ demo/                 Konsol demo programı
│  └─ validation/           Gerçek kaybı bilinen senaryolarla doğrulama deneyi
├─ tests/                   domain, application, infrastructure testleri (GoogleTest)
├─ tools/                   Çeviri araçları (ceviri.py) ve şirket senaryosu üretici
└─ translations/            Çeviri kaynakları (kaynak/<dil>.json) ve Qt .ts dosyaları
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
  bölümü kendi sınıfıdır (`OverviewPage`, `PriorityTable`, `BudgetPage`, analiz sekmeleri, `AssumptionsPanel`). Veri gösteren parçalar
  `IDashboardView::showData` arayüzünü uygular; `refresh()` listeyi dolaşıp hepsine aynı veriyi verir
  (çok biçimlilik). Parçalar MainWindow'a Qt sinyalleriyle haber verir (Observer): kök neden değişti, varsayımlar
  kaydedildi, bekleyen kaçış sayısı.
- **Kural derleme sırasında denetlenir:** `application` ayrı bir kütüphanedir ve SQLite ile Qt'nin include yolları ona
  ulaşmaz; orada `<sqlite3.h>` ya da `<QString>` içermek derleme hatasıdır. İç katmanın `infrastructure/` ya da `ui/`
  başlığı içermesini ise `tests/KatmanKurali.cmake` yakalar (yapılandırmada ve her `ctest` çalıştırmasında).
- `ui`'daki pencere yalnızca `application` ve domain arayüzlerini görür. Somut sınıflar yalnızca
  `main.cpp` dosyalarında (kompozisyon kökü) oluşturulup birbirine bağlanır.

**CMake hedefleri:** `apppulse_domain` · `apppulse_application` · `apppulse_infrastructure` (statik kütüphaneler) ·
`apppulse_ui` (Qt paneli) · `apppulse_agent` (ölçüm ajanı) · `apppulse_demo` (konsol) · `apppulse_validation` · `apppulse_tests`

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
| **Template Method** | `ChartWidget` ← `RankedBarChart`, `DivergingRangeChart`, `WeeklyTrendChart`, `AreaTrendChart`, `DonutChart` | Zemin, başlık, boş durum ve ipucu akışı tabanda bir kez yazılır; her grafik yalnızca kendi çizimini yazar. |
| **Kompozisyon kökü** | `src/ui/main.cpp`, `src/demo/main.cpp` | Somut sınıflar tek yerde bağlanır. |
| **Tablo ile eşleme (bilinçli olarak kalıtım YOK)** | `RootCauseAdvisor` (kök neden → aksiyon), `Enums.cpp` | Davranış farkı yok, yalnızca farklı metin/sorumlu var; gereksiz desen eklenmedi. |

Her sınıfın başında "bu neden böyle? / alternatif" notları vardır.

---

## Belgeler

- [`PROJE_OZETI.md`](PROJE_OZETI.md) — amaç, ürün tanımı, hesaplama modeli, onaylanan tasarım kararları
- [`docs/VARSAYIMLAR.md`](docs/VARSAYIMLAR.md) — rakamların dayandığı tüm varsayımlar ve bilinen sınırlar
- [`docs/DOGRULAMA.md`](docs/DOGRULAMA.md) — yöntemin gerçek kaybı bilinen senaryolarla sınanması: nerede doğru,
  nerede yanılıyor, karşılaştırmalı kontrol neyi yakalıyor
- **Çeviriler:** `translations/kaynak/<dil>.json` (Türkçe metin -> çeviri). `python tools/ceviri.py kaynak` çevrilecek metinleri, `derle` Qt `.ts` dosyalarını ve kapsama raporunu üretir; derleme `.qm` dosyalarına çevirir. Kurum, modül ve sorun adları veridir, çevrilmez.
- [`docs/TEST_RAPORU.md`](docs/TEST_RAPORU.md) — karar doğrulaması: 5 şirket senaryosu, beklenen ↔ gerçekleşen kararlar
- [`docs/OZ_DENEME.md`](docs/OZ_DENEME.md) — ölçüm ajanının gerçek bir bilgisayarda kendi üzerinde denenmesi: neyi yakaladı, nerede yetersiz kaldı
- [`docs/AJAN.md`](docs/AJAN.md) — ölçüm ajanı: KVKK (ne kaydedilir / kaydedilmez), kurulum, kural yazma, sınırlar
- [`docs/ICE_AKTARMA.md`](docs/ICE_AKTARMA.md) — kendi verini CSV ile yükleme: dosya biçimi, denetim, dönem, sınırlar
- [`docs/SINIF_DIYAGRAMI.md`](docs/SINIF_DIYAGRAMI.md) — koddaki güncel sınıf diyagramı ve özetteki diyagramdan farklar
- [`data/schema.sql`](data/schema.sql) — veritabanı şeması

---

## Proje nasıl başladı?

Proje, nesne yönelimli programlama dersinde anlatılan bir problemden yola çıktı: Milyonlarca liralık bir yazılım
sürekli hata verdiği için çalışanlar onu kullanmak istemiyor, şirket ise yatırım yüzünden kullanılmasını istiyor.
AppPulse o şirkete özel değil; farklı şirketlerin ve yazılımların kullanabileceği genel bir ürün olarak tasarlandı.
Ayrıntılı tasarım: [`PROJE_OZETI.md`](PROJE_OZETI.md).

**Geliştirme süreci:** Geliştirmede yapay zekâ destekli bir kodlama aracı (Claude Code) kullanıldı. `CLAUDE.md`, bu
aracın kod haritasını nasıl kullanacağını anlatan ayar dosyasıdır. Tasarım kararları, varsayımlar, bilinen sınırlar
ve doğrulama sonuçları gerekçeleriyle belgelerde yazılıdır; her sınıfın başında "bu neden böyle, alternatifi ne?"
notları vardır.

**Çeviriler hakkında:** Arayüzdeki 406 metnin hepsi 11 dilde çevrili ve yer tutucular otomatik denetleniyor. Türkçe
dışındaki çeviriler yapay zekâ desteğiyle hazırlandı; İngilizce dışındakiler deneyseldir ve anadili olan biri
tarafından gözden geçirilmemiştir.

## Lisans

MIT. Ayrıntı: [`LICENSE`](LICENSE).
