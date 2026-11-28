# AppPulse — Proje Özeti

> Bu dosya, Claude Code ile geliştirmeye başlamadan önce verilecek tasarım özetidir.
> Tasarım kararları sohbette alındı ve onaylandı. Kod yazarken bunlara uy; değiştirmek gerekirse önce gerekçesini açıkla ve onay iste.
> Veritabanı şeması için `schema.sql` dosyasına bak.

## 1. Amaç ve bağlam

OOP dersinde hoca bir şirketten bahsetti: milyonlarca liralık bir yazılım sistemi sürekli hata verdiği için çalışanlar kullanmak istemiyor, şirket ise yatırımı yüzünden kullanılmasını istiyor.

Bu proje o şirkete özel **değil**. Hocanın anlattığı problemden yola çıkan, farklı şirketlerin ve yazılımların kullanabileceği genel bir ürün prototipidir. Hedef: gerçek bir işletme problemini analiz edebildiğimi, çözüm tasarlayabildiğimi ve çalışan yazılıma dönüştürebildiğimi göstermek.

**Sunum cümlesi:** "Hocanın anlattığı problemden yola çıkıp, farklı şirketlerin kullanabileceği genel bir ürün tasarladım."

## 2. Ürün tanımı

**AppPulse (çalışma adı):** Şirketlerin yazılım yatırımının neden karşılığını vermediğini ölçen, yazılımdan bağımsız bir karar destek platformu. Hata sayan bir araç değil; her sorunun şirkete kaç saat ve kaç TL kaybettirdiğini hesaplar, çalışanların sistemi bırakıp başka araca (Excel vb.) kaçtığını görünür yapar ve hangi düzeltmenin en çok fayda sağlayacağını sıralar.

Dört modül:
1. **Friction Tracking:** Hata, yavaşlık, tekrar deneme, terk edilen iş akışı.
2. **Workaround Tracking:** Çalışanın alternatif yönteme geçmesi.
3. **Cost Analysis:** Sorunların TL etkisi (iş süresi ölçümüne dayalı).
4. **Improvement Prioritization:** Net faydaya göre iyileştirme önceliği.

Onaylanan dört ek özellik (Bölüm 11'deki yol haritasında birer iş birimi):
- **Kök neden ayrımı:** Sorun teknik hata mı, kullanım zorluğu mu, eğitim eksiği mi, süreç uyumsuzluğu mu?
- **Yatırım sızıntısı:** Yıllık kaybın, yazılıma yapılan yatırıma oranı.
- **Duyarlılık analizi:** Net faydanın kötümser / beklenen / iyimser üç senaryosu.
- **Geri ödeme süresi:** Çözüm maliyetinin kaç ayda çıkacağı.

## 3. Temel senaryo (demonun omurgası)

1. Çalışan ERP'de stok güncellemeye çalışır, 3 kez hata alır → `FrictionEvent`
2. Sonunda Excel'e geçer → `WorkaroundEvent`
3. İşi orada tamamlar → `TaskAttempt.outcome = BASKA_YOLDA_TAMAMLANDI`
4. Deneme, beklenen süreden çok uzun sürmüştür → fazla süre bu sorunun kaybı olarak hesaplanır.

Üç olay aynı `TaskAttempt` altında birleşir. Ürünün farkı, hata ile kaçışı ve zaman kaybını ilişkilendirmesidir.

**Kaçış nasıl tespit edilir (dürüst sınır):** Sistem, çalışanın Excel'e geçtiğini kendiliğinden bilemez; yalnızca işaretlerini yakalar. İlk sürümde simülatör hata, terk ve süre olaylarını otomatik üretir; hata sonrası işi sistemde bitirmeyen veya beklenenden çok uzun süren denemeler "şüpheli kaçış" sayılır ve çalışana "Bu işi başka yolla mı yaptın?" diye sorulur; cevap `WorkaroundEvent` olarak `CALISAN_BILDIRIMI` kaynağıyla kaydedilir. Teyit edilmeyen şüpheler düşük güven katsayısıyla hesaba girer. Çalışanın bilgisayarında hangi uygulamayı açtığını izlemek **bilerek kapsam dışıdır** (KVKK ve çalışan güveni).

> **Sonradan değişen karar (23.11.2026):** Bu kural ölçüm ajanıyla bilinçli olarak değiştirildi. Ajan önde olan pencereye bakar, ama yalnızca kurallarda tanımlı programların hangi ekranında bulunulduğunu kaydeder. Pencere başlığı, kişi adı ve kurallarda olmayan programlar kaydedilmez; çalışan açıkça onay vermezse ajan hiçbir şey kaydetmez, yönetici kişi bazında hiçbir şey görmez. Gerekçe ve korumalar: [`docs/AJAN.md`](docs/AJAN.md).

## 4. Teknoloji

- C++17, CMake
- SQLite, `sqlite3` C API ile; kendi RAII sarmalayıcılarımız (`SqliteDatabase`, `SqliteStatement`)
- Qt 6 **sadece** UI katmanında (Qt Widgets)
- Test: GoogleTest (ya da Catch2)
- Akıllı işaretçiler (`std::unique_ptr`, `std::shared_ptr`), özel istisna sınıfları, STL algoritmaları

## 5. Mimari ve bağımlılık kuralı

```
apppulse/
├─ CMakeLists.txt
├─ data/        (schema.sql, örnek CSV)
├─ docs/        (sınıf diyagramı, şema, varsayımlar)
├─ src/
│  ├─ domain/          (Qt'siz, saf C++: entity, enum, arayüzler)
│  ├─ application/     (AnalyticsService, ImprovementPlanner, ScenarioAnalyzer,
│  │                    ImpactReportService, AlertService)
│  ├─ infrastructure/  (sqlite, adapter'lar, simülatör)
│  ├─ ui/              (Qt paneli)
│  └─ main.cpp
└─ tests/      (domain ve application testleri)
```

**Bağımlılık kuralı:**
- `domain` hiçbir şeye bağımlı değildir.
- `application` yalnızca `domain`'e bağlıdır.
- `infrastructure`, `domain`'deki arayüzleri (`IRepository`, `IEventSourceAdapter`) uygular (Dependency Inversion).
- `ui`, `application`'ı kullanır.

**CMake hedefleri:** `apppulse_domain` (statik kütüphane, Qt yok) · `apppulse_core` (application + infrastructure) · `apppulse_ui` (çalıştırılabilir, Qt) · `apppulse_tests` (sonradan application ve infrastructure, katman kuralı derlemede denetlensin diye ayrı kütüphanelere ayrıldı; bkz. README)

## 6. Sınıf diyagramı

```mermaid
classDiagram
    class Organization
    class Application {
        +investmentCost
    }
    class Module
    class TaskAttempt {
        +taskType
        +TaskOutcome outcome
        +userCode
        +startedAt
        +endedAt
    }
    class TaskBaseline {
        +taskType
        +expectedMinutes
        +BaselineMethod method
    }
    class UsageEvent {
        <<abstract>>
        +DataSource source
        +occurredAt
        +estimatedLostMinutes(Assumptions) double*
    }
    class FrictionEvent {
        +FrictionKind kind
        +severity
        +retryCount
    }
    class WorkaroundEvent {
        +altTool
        +minutesSpent
    }
    class Assumptions {
        +hourlyCost
        +minutesPerRetry
        +slownessThreshold
        +confidenceDelta
        +outlierMaxMinutes
        +confidenceWeight(DataSource)
    }
    class Issue {
        +title
        +category
        +RootCause rootCause
        +solutionCost
        +remediableRatio
        +remediableRatioLow
        +remediableRatioHigh
        +status
    }
    class RootCause {
        <<enumeration>>
        TEKNIK_HATA
        KULLANIM_ZORLUGU
        EGITIM_EKSIGI
        SUREC_UYUMSUZLUGU
    }
    class Intervention {
        +appliedAt
        +note
    }
    class ICostCalculator {
        <<interface>>
    }
    class IPrioritizationStrategy {
        <<interface>>
    }
    class IBaselineCalculator {
        <<interface>>
    }
    class IEventSourceAdapter {
        <<interface>>
    }
    class IRepository {
        <<interface>>
    }
    class AnalyticsService
    class ImprovementPlanner
    class ScenarioAnalyzer
    class ImpactReportService
    class AlertService

    Organization "1" --> "*" Application
    Application "1" --> "*" Module
    Module "1" --> "*" TaskAttempt
    Module "1" --> "*" TaskBaseline
    TaskAttempt "1" --> "*" UsageEvent
    Module "1" --> "*" Issue
    Issue "1" --> "*" Intervention
    Issue "1" o-- "*" UsageEvent
    Issue --> RootCause
    UsageEvent <|-- FrictionEvent
    UsageEvent <|-- WorkaroundEvent
    ICostCalculator <|.. TimeBasedCostCalculator
    IPrioritizationStrategy <|.. NetBenefitStrategy
    IBaselineCalculator <|.. ManualBaselineCalculator
    IBaselineCalculator <|.. MedianBaselineCalculator
    IEventSourceAdapter <|.. SimulatorAdapter
    IEventSourceAdapter <|.. CsvAdapter
    IRepository <|.. SqliteRepository
    AnalyticsService ..> ICostCalculator
    AnalyticsService ..> IBaselineCalculator
    AnalyticsService ..> IRepository
    ImprovementPlanner ..> IPrioritizationStrategy
    ScenarioAnalyzer ..> AnalyticsService
    ImpactReportService ..> IRepository
    AlertService ..> AnalyticsService
```

(`SqliteRepository` yerine pratikte her entity için ayrı repository sınıfı yazılabilir: `SqliteEventRepository`, `SqliteIssueRepository`, ...)

## 7. Hesaplama modeli

Hesaplanan değerler **veritabanında saklanmaz**; `AnalyticsService` hesaplar. Böylece varsayımlar değişince rakamlar tutarlı kalır.

### 7.1 Beklenen süre (baseline) ve yavaşlık
- Beklenen süre `task_baseline` tablosunda, **modül + iş türü** düzeyinde tutulur.
- Yöntem `IBaselineCalculator` (Strategy): `MANUEL` (yönetici girer) veya `MEDYAN` (hatasız ve `SISTEMDE_TAMAMLANDI` denemelerin **medyanı**; ortalama değil, çünkü uç değerler bozar).
- **Aykırı değer kuralı:** `outlier_max_minutes`'tan (varsayılan 480 dk) uzun süren veya zamanları ters olan denemeler hesaba katılmaz (açık unutulmuş ekran, veri hatası).
- Bir deneme, `gerçek süre > beklenen × slowness_threshold` (varsayılan 1,33; yani beklenenden 1/3 daha yavaş) ise **yavaş** sayılır.

### 7.2 Kayıp süre
- Yavaş denemenin **kaybı = gerçek süre − beklenen süre** (ölçülen, otomatik zaman damgalarından).
- Baseline yoksa **yedek tahmin**: `FrictionEvent` için `retry_count × minutes_per_retry`, `WorkaroundEvent` için `minutes_spent`.
- **Çifte sayım yasak:** Toplam kayıp fazla süredir. Friction ve Workaround olayları bu kaybın **nedenini açıklar**, üstüne eklenmez.

### 7.3 Kaybı sorunlara atama
- Bir denemenin kaybı, o denemedeki `issue_id`'li olaylar arasında **olay sayısına göre orantılı** paylaştırılır (basit kural; ayarlanabilir varsayım olarak belgelenir, ileride şiddete göre ağırlıklandırılabilir).
- `issue_id`'siz kayıp "sınıflandırılmamış" olarak ayrı gösterilir.
- **Karşılaştırmalı kontrol:** Aynı iş türünün hatasız ve hatalı denemelerinin medyan süre farkı da raporlanır; atama sonucuyla tutarlılığı doğrulamaya yarar. Korelasyon nedensellik değildir; bu raporda belirtilir.

### 7.4 TL etkisi ve yıllıklandırma
- **Ağırlıklı TL kaybı:** olaya atanan `kayıp_saat × saatlik_maliyet × güven_katsayısı(data_source)`; sonra toplanır.
- **Yıllıklandırma:** `toplam × 365 / gözlem_penceresi_gün_sayısı`. Aylık kayıp ile yıllık çözüm maliyeti doğrudan karşılaştırılmaz.

### 7.5 Net fayda, senaryolar ve geri ödeme
- **Beklenen net fayda** = `YıllıkAğırlıklıKayıp × GiderilebilirOran − ÇözümMaliyeti`
- **Duyarlılık analizi (3 senaryo):** Tek rakam yerine aralık gösterilir.
  - Kötümser: güven katsayısı `− confidence_delta`, oran = `remediable_ratio_low`
  - Beklenen: güven katsayısı ve `remediable_ratio` olduğu gibi
  - İyimser: güven katsayısı `+ confidence_delta`, oran = `remediable_ratio_high`
  - Güven katsayıları 0–1 aralığına sıkıştırılır.
- **Geri ödeme süresi (ay)** = `ÇözümMaliyeti / (YıllıkAğırlıklıKayıp × GiderilebilirOran / 12)`. Fayda ≤ 0 ise "geri ödenmez" gösterilir. Yaklaşık bir değerdir.

### 7.6 Yatırım sızıntısı
- `application.investment_cost` doluysa: **sızıntı oranı = yıllık toplam ağırlıklı kayıp / yatırım tutarı**. "Yatırımın yılda yüzde kaçı boşa gidiyor?" sorusunun cevabıdır. Yatırım tutarı girilmemişse bu gösterge gizlenir.

### 7.7 Kök neden ve öneri
- Her `Issue`'nun `root_cause` alanı vardır: `TEKNIK_HATA`, `KULLANIM_ZORLUGU`, `EGITIM_EKSIGI`, `SUREC_UYUMSUZLUGU`.
- `ImprovementPlanner`, önerilen aksiyonu nedene göre üretir (teknik hata → düzeltme; kullanım zorluğu → arayüz iyileştirme; eğitim eksiği → eğitim; süreç uyumsuzluğu → süreci gözden geçirme). Yani her yavaşlık "kodu düzeltin" demek değildir.

### 7.8 Güven ve tasarruf ayrımı
- **Güven katsayıları** (örn. otomatik 0,9; çalışan bildirimi 0,6), **giderilebilir oran** ve diğer eşikler bilimsel sabit değil, yönetici tarafından değiştirilebilir **varsayımdır**. Raporlarda verinin kaynağı, kullanılan güven katsayısı ve varsayımlar görünür olmalıdır.
- **Tahmini tasarruf ≠ gerçekleşen tasarruf.** İkisi ayrı takip edilir. Önce/sonra karşılaştırması `intervention.applied_at` tarihine göre olayları ayırarak türetilir.

## 8. Tasarım kararları ve gerekçeleri (onaylandı)

1. **`ResolutionEvent` ayrı sınıf değil.** Çözüm bir "olay" değil denemenin sonucudur ve kayıp süre hesaplamaz; `TaskAttempt.outcome` içinde durur. Ayrı sınıf yapmak içi boş bir kalıtım olurdu.
2. **Kalıtım yalnızca `UsageEvent` altında.** İki alt türün kayıp süreyi farklı hesaplaması gerçek bir davranış farkıdır (polimorfik `estimatedLostMinutes()`, baseline yokken yedek tahmin).
3. **Güven katsayısı, saatlik maliyet, giderilebilir oran ve eşikler sabit değil, ayarlanabilir varsayım.** Rakamların kaynağı sorgulanabilir olmalı.
4. **`usage_event` tek tabloda (single-table inheritance).** İki tür arasındaki fark küçük, sorgular basit kalır. Bedeli NULL sütunlardır; `CHECK` kısıtı bunu denetler. Üçüncü bir tür eklenirse ayrı tablolara geçilir.
5. **SQLite'a `sqlite3` C API + RAII sarmalayıcı ile bağlanılır** (Qt SQL değil). Altyapı Qt'den bağımsız kalır, RAII somut biçimde gösterilir.
6. **Observer deseni ilk sürümde yok.** Kritik eşik uyarısı basit bir `AlertService`. Yalnızca gerçekten ihtiyaç doğarsa Observer'a çevrilir; kullanılmayan desen listede durmaz.
7. **KVKK:** `user_code`, kuruma özel tuzla üretilmiş hash'tir; kişi adı hiçbir yerde tutulmaz; raporlar modül düzeyindedir.
8. **Kayıp, ölçülen fazla süredir; olaylar nedeni açıklar.** Tahmin (`retry × dakika`) yalnızca baseline yokken yedektir. Böylece aynı dakika iki kez sayılmaz ve rakamlar ölçüme dayanır.
9. **Beklenen süre için Strategy:** `IBaselineCalculator` (manuel / medyan). Medyan seçildi çünkü uç değerlere dayanıklı.
10. **Duyarlılık analizi:** Güven katsayısı ve giderilebilir oran tahmin olduğu için net fayda tek rakam yerine üç senaryo olarak gösterilir.
11. **Kök neden ayrımı:** Sorun yalnızca teknik görülmez; öneri nedene göre değişir (MIS bakışı).

## 9. Kapsam dışı

Gerçek ERP entegrasyonu (adapter'lar bunun nasıl yapılabileceğini gösterir), kullanıcı hesapları ve yetkilendirme, çoklu kiracı güvenliği, mobil uygulama, yapay zekâ tahmini, çalışanın bilgisayarındaki uygulama kullanımını izleme (KVKK).

**Gelecek sürüm fikirleri (şimdilik eklenmedi):**
- Yeni çalışan ayrımı: Yeni başlayanın yavaşlığı yazılımın suçu olmayabilir; `user_code`'un ilk görülme tarihiyle ayrı değerlendirme.
- Minimum grup büyüklüğü: Bir modülde 5'ten az kullanıcı varsa istatistik gösterilmez (kişi tahmin edilemesin).
- Sürüm takibi: `task_attempt`'e `app_version`, "yeni sürümden sonra durum kötüleşti mi?" sorusu için.

## 10. Demo

Sahte bir ERP simülatörü gerçekçi senaryolar üretir. Panelde: toplam kayıp saat ve TL, "en pahalı 3 sorun", kök nedene göre önerilen iyileştirme listesi (net faydaya göre), net faydanın üç senaryosu, geri ödeme süresi, yatırım sızıntısı yüzdesi, veri güvenilirliği göstergesi ve düzeltme sonrası önce/sonra karşılaştırması. Demo verileri **simüle edilmiş** olarak açıkça etiketlenir.

## 11. Yol haritası

Plan: önce çekirdek sistem, sonra dört özellik sırayla birer iş birimi olarak eklenir. Bir iş birimi "bir gün" olarak planlandı; gerçekte süre limitlere ve öğrenme hızına göre 1-3 gün sürebilir (toplam ~15-25 gün aralığı kabul edildi). Her birim, kendi başına çalışan ve test edilmiş bir dilim olmalı: önce domain + test, sonra altyapı, sonra UI.

1. **İş birimi 1 — Çekirdek sistem:** CMake iskeleti, domain (olaylar, `TaskAttempt`, `Issue`, `Assumptions`), SQLite RAII katmanı, repository'ler, ERP simülatörü, baseline ve kayıp süre hesabı, temel maliyet ve önceliklendirme, basit Qt paneli.
2. **İş birimi 2 — Kök neden ayrımı:** `RootCause`, nedene göre öneri üretimi, panelde gösterim.
3. **İş birimi 3 — Duyarlılık analizi:** `ScenarioAnalyzer`, üç senaryo, panelde aralık gösterimi.
4. **İş birimi 4 — Geri ödeme süresi:** Hesap, panelde sıralama/gösterim.
5. **İş birimi 5 — Yatırım sızıntısı:** `investment_cost`, sızıntı oranı, rapor ve panel.
6. **Tampon:** Cilalama, rapor dışa aktarma (CSV), önce/sonra karşılaştırması, sunum anlatısı ve prova.

## 12. Claude Code için çalışma kuralları

- Geliştirici bir MIS öğrencisidir, C++ bilgisi sınırlıdır ve **öğrenerek ilerlemek** istiyor. Her sınıfın/tasarım kararının yanına kısa bir "bu neden böyle?" notu ekle; alternatifi de belirt. Hoca "neden burada kalıtım kullandın?" diye soracak.
- Küçük adımlarla ilerle; her adımda önce ne yapacağını anlat, sonra yaz.
- `domain` katmanına Qt ya da SQLite bağımlılığı sokma.
- Her yeni sınıf için birim testi yaz; testleri çalıştırmadan adımı bitmiş sayma.
- Rakam üretirken tahmin ile ölçümü karıştırma; varsayımları görünür tut.
- Tasarım kararlarından (Bölüm 8) sapman gerekirse önce sor.
- Gereksiz tasarım deseni ekleme.
