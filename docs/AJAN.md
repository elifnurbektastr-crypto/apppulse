# AppPulse ölçüm ajanı — kurulum, kurallar ve KVKK

AppPulse, ajanla **herhangi bir yazılıma** bağlanabilir: ERP, web tabanlı bir sistem (tarayıcı penceresi), kendi
yazdığınız bir uygulama. Ajan çalışanın bilgisayarında arka planda çalışır ve o yazılımın **hangi ekranında ne kadar
süre** geçtiğini ölçer. Yönetici panelde kaybın sistemdeki **yerini** görür: "Nerede kaybediliyor?" sekmesi
(modül × ekran).

```
Çalışanın bilgisayarı                          Ortak klasör                    Yönetici
apppulse_agent.exe  ── kurallar.csv ──▶  \\sunucu\AppPulse\olaylar\   ──▶  Panel: Dosya → Ajan günlüklerini yükle
(önde olan pencere,                        K7M2QX.csv, P4TZ9H.csv, …        "Nerede kaybediliyor?"
 boşta kalma)                              sorunlar.csv (isteğe bağlı)
```

## KVKK — ne kaydedilir, ne kaydedilmez

Bu özellik, projenin ilk sürümündeki *"çalışanın bilgisayarındaki uygulamalar izlenmez"* kuralını **bilinçli olarak**
değiştirir (karar: 23.11.2026). Şu korumalarla:

| Kaydedilen | Kaydedilmeyen |
|---|---|
| Kurallarda tanımlı programların hangi **ekranında** (kuralın verdiği adla) ne zaman bulunulduğu | **Adınız, Windows kullanıcı adınız, bilgisayar adınız** |
| Bu programlardaki **hata pencereleri** (kuralın verdiği sorun adıyla) | **Pencere başlıkları** (belge no, müşteri adı, e-posta vb.) |
| İş sırasında **kaçış aracına** (ör. Excel) geçiş ve orada geçen süre | Yazılanlar, ekran görüntüsü, dosya içerikleri, tıklamalar |
| 2 dakikadan uzun **boşta kalma** (süreden düşülür) | **Kurallarda olmayan programlar** — hangisi olduğu bile yazılmaz (yalnızca "DIGER") |

- **Anonim kod:** Ajan ilk açılışta rastgele 6 karakterlik bir kod üretir (ör. `K7M2QX`; I, O, 0, 1 yok). Kod kişi
  adından **türetilmez**; kodun kime ait olduğu yalnızca çalışanın kendi bilgisayarındaki ayar dosyasında bilinir.
  Günlük dosyasının adı da yalnızca koddur.
- **Yönetici kişileri görmez:** Panel kişi bazında hiçbir şey göstermez; rakamlar modül, ekran ve sorun bazındadır.
- **Aydınlatma ve onay:** İlk açılışta ne kaydedildiği / kaydedilmediği gösterilir; **"Kabul ediyorum"** denmezse ajan
  hiçbir şey kaydetmeden kapanır. Onay zamanı ayar dosyasına yazılır.
- **Görünür ve kontrol çalışanda:** Sistem tepsisinde simge; menüden **Duraklat / Devam et**, **Ne kaydediliyor?**, **Çık**.
- Ham başlık yalnızca bilgisayarın belleğinde, kurala uyup uymadığına bakmak için kullanılır ve atılır (kodda:
  `ActivityRecorder`; test: başlıktaki belge no, firma, kişi adı ve e-postanın günlüğe sızmadığı denetlenir).

> Hukuki not: Çalışan izlemede işveren, KVKK kapsamında çalışanı **önceden bilgilendirmeli**, amaçla sınırlı ve
> ölçülü veri toplamalıdır. Bu ajan teknik korumaları sağlar; şirket içi aydınlatma metni ve politika işverenin
> sorumluluğundadır.

## Kurulum (çalışanın bilgisayarı)

1. Dağıtım paketindeki (`AppPulse-…-win64.zip`) klasörü yazılabilir bir yere kopyalayın (ör. `C:\AppPulse`).
   Ajan için gerekenler: `apppulse_agent.exe`, Qt ve VC++ DLL'leri, `platforms\` klasörü, `kurallar.csv`.
2. **Şirket ayar dosyası** hazırlayın (ör. `C:\AppPulse\sirket.ini`) ve ajanı onunla başlatın:
   ```
   apppulse_agent.exe --ayar C:\AppPulse\sirket.ini
   ```
   ```ini
   [General]
   klasor=//sunucu/AppPulse/olaylar
   kurallar=C:/AppPulse/kurallar.csv
   ```
   `kod` ve `onay` alanlarını **yazmayın**: Her çalışanın kodu kendi bilgisayarında üretilir, onayı kendisi verir.
   `--ayar` verilmezse ayarlar `%APPDATA%\AppPulse\ajan.ini` dosyasındadır; `kurallar` boşsa programın yanındaki
   `kurallar.csv` okunur.
3. **Ortak klasör:** Çalışanların **yazma** iznine sahip olduğu bir ağ klasörü. Ajan oraya `<kod>.csv` dosyasını ekleye
   ekleye yazar. Klasöre ulaşılamazsa `Belgeler\AppPulse\olaylar` klasörüne yazar ve tepside uyarır (dosya sonra elle
   ortak klasöre kopyalanır; aynı kodun dosyası birleştirilmeden önce iki dosyanın satırları tek dosyada toplanmalıdır).
4. Her açılışta başlasın diye: `apppulse_agent.exe --ayar …` için bir kısayolu `shell:startup` klasörüne koyun.

## Kural yazma (`kurallar.csv`)

`;` ayraçlı, UTF-8, ilk satır başlık. **İlk uyan kural** geçerlidir: özel kuralları genel olanlardan önce yazın.

```
tur;uygulama;baslik_icerir;modul;is_turu;ad
HATA;erp.exe;Barkod okunamad;;;Barkod okuma hatası
HATA;erp.exe;Hata;;;
EKRAN;erp.exe;Mal Kabul;Depo;mal_kabul;
EKRAN;erp.exe;Teklif;Satış;teklif_hazirlama;
KACIS;excel.exe;;;;Excel
```

| `tur` | Anlamı | Doldurulacaklar |
|---|---|---|
| `EKRAN` | Hedef sistemin bir ekranı = bir iş türü | `uygulama`, `baslik_icerir`, `modul`, `is_turu` |
| `HATA` | Hata penceresi (bir sürtünme olayı) | `uygulama`, `baslik_icerir`; `ad` = sorun adı (boşsa sorunu belirsiz) |
| `KACIS` | Kaçış aracı (iş sırasında başka yolla yapma) | `uygulama`; `ad` = araç adı |

- **`uygulama`:** Programın dosya adı (`erp.exe`, `chrome.exe`, `excel.exe`). Görev Yöneticisi → Ayrıntılar
  sekmesinde görünür. Web tabanlı sistemler için tarayıcı (`chrome.exe`, `msedge.exe`) yazılır ve ekran **başlıktan**
  ayırt edilir (sayfa başlığı pencere başlığındadır).
- **`baslik_icerir`:** Ekran açıkken pencere başlığında geçen bir parça (ör. `Mal Kabul`). Büyük/küçük harf ve
  Türkçe İ/I/ı/i farkı gözetilmez. Boşsa yalnızca programa bakılır.
- **`ad`** (HATA): Sorun adı, panelde ve `sorunlar.csv`'de aynı yazılmalıdır.
- Kurala uymayan her pencere **DIGER**dir: o sırada iş sayılmaz, adı yazılmaz.

## Yönetici: günlükleri yükleme

Panelde **Dosya → Ajan günlüklerini yükle…** (Ctrl+L) → ortak klasör. Klasördeki her `<kod>.csv` okunur (`kurallar.csv`
atlanır). İsteğe bağlı `sorunlar.csv` (biçimi: [`ICE_AKTARMA.md`](ICE_AKTARMA.md)) sorunların kök neden, maliyet ve
oranını verir; yoksa varsayılanlar kullanılır. Veri **"Ajan: <klasör>"** adlı yeni bir kurum olarak eklenir; dönem
verideki son tam aydır. Tek bir satır hatalıysa hiçbir şey eklenmez ve hata **dosya adı ve satırıyla** gösterilir.

Denemek için: `data/import/ajan_ornek` (3 anonim çalışan, Ekim–Kasım 2026, 1.437 iş → dönem Kasım).
Klasörde `SIMULE_VERI.txt` varsa veri "SİMÜLE VERİ" etiketiyle gösterilir (örnek klasörlerde var; gerçek ortak klasöre konmaz).
Sunum için panel bir klasörle açılabilir: `apppulse_ui.exe --ajan-yukle <klasör>`.

## Olaylardan işe: dönüştürme kuralları

| Durum | Sonuç |
|---|---|
| Bir ekranda geçen kesintisiz süre | Bir **iş denemesi** (başka ekrana geçmek işi bitirir) |
| Ekrandan ayrılıp **5 dakika** içinde dönmek | Aynı iş sürer; aradaki süre sayılmaz |
| 5 dakikadan uzun ayrılmak | İş **ayrıldığı anda** biter |
| **2 dakikadan uzun** boşta kalma | Süreden düşülür |
| İş sırasında kaçış aracı, sonra ekrana dönüş | Kaçış süresi işe eklenir (Excel 20 dk); iş sistemde biter |
| Kaçış aracından dönmeden ayrılmak | İş **başka yolda** bitmiş sayılır |
| Kaçış aracında **60 dakikadan uzun** | Bu işle ilgisiz sayılır; iş kaçışa geçtiği anda biter |
| Hata penceresi | İşin sorunu; aynı sorunun her penceresi bir tekrar. Pencerede geçen süre işin içindedir |
| **30 saniyeden kısa** iş | Gürültü (hızlı pencere geçişi), atılır |

Sabitler: `infrastructure/ActivityLog.h`. İşin bitiş saati hesaplanmış bir değerdir: başlangıç + (etkin ekran süresi +
kaçış süresi).

## Sınırlar

- **Yalnızca Windows** (ilk sürüm). Pencere okuma tek bir dosyada (`agent/WindowsProbe`); diğer sistemler için yalnızca
  onun karşılığı yazılır.
- **Ekran ayrımı başlığa bağlıdır:** Hedef yazılımın pencere başlığı ekranı söylemiyorsa (her ekranda aynı başlık)
  ekranlar ayrılamaz; o zaman yalnızca program düzeyinde ölçülür.
- **Neden yavaş olduğunu bilemez:** Hata penceresi çıkmadan uzun süren işlerin kaybı **sınıflandırılmamış** olarak
  yerine yazılır (örnek veride kaybın yaklaşık üçte biri). "Nerede kaybediliyor?" yeri gösterir; nedeni o yerde
  incelemek gerekir.
- **Terk edilen işi ayırt edemez:** Her iş bitmiş sayılır.
- İşin başı ve sonu **tahmindir** (ekran açıldı → ekrandan çıkıldı); sistemin kendi kayıtlarından daha az kesindir.
- Her çalışanın bilgisayarına kurulum ve onay gerekir.
