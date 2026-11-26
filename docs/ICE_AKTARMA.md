# AppPulse — Kendi verini içe aktarma (CSV)

Panelde **Dosya → CSV'den veri yükle…** (Ctrl+O) ile bir klasör seçilir. Klasörde iki dosya olur:

| Dosya | Zorunlu mu? | İçerik |
|---|---|---|
| `denemeler.csv` | Evet | Her satır bir iş denemesi |
| `sorunlar.csv` | Hayır | Her satır bir sorun (kök neden, çözüm maliyeti, giderilebilir oran) |

Denemeleri elle hazırlamak yerine **ölçüm ajanıyla** toplamak için: [`AJAN.md`](AJAN.md) (Dosya → Ajan günlüklerini
yükle…). Sonrası (sorunlar.csv, dönem, ya hepsi ya hiçbiri) aynıdır.

Hazır bir örnek: [`data/import/ornek/`](../data/import/ornek/) (900 deneme, 14 Eylül – 20 Kasım 2026, iki modül).
Kendi klasörünü `data/import/` altına koyabilirsin: Bu klasör depoya **girmez** (`.gitignore`), yalnızca `ornek/` girer.
Klasörde `SIMULE_VERI.txt` dosyası varsa veri **simülasyon** sayılır ve panelde "SİMÜLE VERİ" etiketiyle gösterilir
(depodaki örnek klasörlerin hepsinde var). Gerçek verinin klasörüne bu dosyayı koymayın.

## Biçim

- Ayraç **`;`** (Türkçe Excel'in "CSV (noktalı virgülle ayrılmış)" biçimi), kodlama **UTF-8** (Excel'in "CSV UTF-8" seçeneği; BOM olabilir).
- İlk satır **başlık**. Sütun sırası serbest, büyük/küçük harf fark etmez. Bilinmeyen bir sütun adı **hata** sayılır
  (yazım yanlışı sessizce yok sayılmasın).
- Sayılar Türkçe yazımla: `0,6` · `40.000` · `1.250,5`. Yalnızca nokta varsa ve her noktadan sonra 3 rakam geliyorsa binlik
  sayılır (`1.250` = bin iki yüz elli).
- Tarih-saat: `03.11.2026 09:15` ya da `2026-11-03T09:15` (saniye isteğe bağlı). **Saat zorunlu**: süre ölçülemezse kayıp hesaplanamaz.
- İçinde `;` geçen bir hücre tırnak içine alınır: `"Excel; sonra e-posta"`.

### `denemeler.csv`

| Sütun | Zorunlu | Açıklama |
|---|---|---|
| `modul` | Evet | Modül adı (ör. `Stok`). Aynı ad = aynı modül. |
| `is_turu` | Evet | İş türü (ör. `stok_guncelleme`). Beklenen süre modül + iş türü düzeyinde hesaplanır. |
| `kullanici_kodu` | Evet | **Anonim kod** (ör. `K017`). **Kişi adı yazılmaz** (KVKK). AppPulse adları maskelemez. |
| `baslangic` | Evet | İşin başladığı an. |
| `bitis` | Hayır* | İşin bittiği an. *Yalnızca `TERK` edilen işlerde boş olabilir. |
| `sonuc` | Evet | `SISTEMDE` (yazılımda bitti), `BASKA_YOLDA` (başka araçta bitti), `TERK` (bitirilmedi). |
| `is_buyuklugu` | Hayır | Pozitif tam sayı (ör. kalem sayısı). Varsa beklenen süre büyüklük gruplarına göre hesaplanır (S1 düzeltmesi). |
| `sorunlar` | Hayır | Denemede görülen sorun(lar). Birden çok sorun `|` ile: `Kayıt zaman aşımı|Uyarı penceresi`. |
| `hata_tekrari` | Hayır | Hatanın kaç kez tekrarlandığı (0 ya da pozitif). **İlk** soruna yazılır. |
| `kacis_araci` | Hayır | İş başka araçta yapıldıysa araç (ör. `Excel`). |
| `kacis_dk` | Hayır | Başka araçta geçen dakika. `kacis_araci` ile **birlikte** girilir. |

Örnek:

```
modul;is_turu;kullanici_kodu;baslangic;bitis;sonuc;is_buyuklugu;sorunlar;hata_tekrari;kacis_araci;kacis_dk
Stok;stok_guncelleme;K017;03.11.2026 09:15;03.11.2026 09:41;SISTEMDE;7;Kayıt zaman aşımı;3;;
Stok;stok_guncelleme;K004;03.11.2026 10:02;03.11.2026 10:14;SISTEMDE;;;;;
Fatura;fatura_kesme;K011;03.11.2026 11:20;03.11.2026 11:58;BASKA_YOLDA;;Fatura ekranı karmaşık;1;Excel;20
```

### `sorunlar.csv`

| Sütun | Zorunlu | Varsayılan | Açıklama |
|---|---|---|---|
| `modul` | Evet | — | Sorunun modülü. |
| `sorun` | Evet | — | `denemeler.csv`'deki adla **aynı** yazılmalı. |
| `kok_neden` | Hayır | `TEKNIK_HATA` | `TEKNIK_HATA`, `KULLANIM_ZORLUGU`, `EGITIM_EKSIGI`, `SUREC_UYUMSUZLUGU`. |
| `cozum_maliyeti` | Hayır | 0 | TL. 0 ise panel "Maliyet girilmemiş olabilir" uyarısı gösterir. |
| `giderilebilir_oran` | Hayır | 0,5 | 0–1. Senaryo aralığı: beklenen ± 0,2. |

`denemeler.csv`'de geçip burada olmayan sorunlar **varsayılanlarla** oluşturulur; kök neden ve maliyet sonra panelden
değiştirilebilir (kök neden: öncelik listesindeki kutu).

## Yükleyince ne olur?

1. **Denetim.** İki dosya baştan sona denetlenir. **Tek bir hata bile varsa hiçbir şey eklenmez** ve ilk 20 hata satır
   numarasıyla gösterilir (ör. `denemeler.csv, satır 14: bitiş başlangıçtan önce`).
2. **Kayıt.** Veri, aynı veritabanına **yeni bir kurum** olarak tek işlemde yazılır: `CSV: <klasör adı>` (aynı klasör
   tekrar yüklenirse `(2)` eklenir). **Demo verisine dokunulmaz.**
3. **Varsayımlar** (saatlik maliyet, yavaşlık eşiği, güven katsayıları) o an paneldeki kurumdan **kopyalanır**; yatırım
   tutarı boş başlar (sızıntı kartı "girilmemiş" der). Hepsi Varsayımlar bölümünden değiştirilebilir.
4. **Analiz dönemi** verideki **son tam takvim ayı** olur (ör. veri 15 Eylül – 20 Kasım → Ekim). Ay kenarlarında 3 günlük
   boşluk kabul edilir (hafta sonları). Tam ay yoksa verinin tamamı kullanılır ve başlık şeridi uyarır. Dönem dışındaki
   veri yine kullanılır: beklenen süre ve yıllık iş hacmi tüm geçmişten hesaplanır (Tampon 14).
5. Panel yeni veriye geçer: başlıkta `Kaynak: CSV (<klasör>)`, "SİMÜLE VERİ" etiketi yok.

**Demo verisine dön:** Dosya → Demo verisine dön. İçe aktarılan veri veritabanında kalır. Panel yeniden açılınca demo
gösterilir; içe aktarılan veriyi tekrar görmek için klasör yeniden yüklenir (yeni bir kurum olarak).
**Dikkat:** "Demo verisini yeniden oluştur" veritabanındaki **tüm** verileri (içe aktarılanlar dahil) siler.

## Olaylar nasıl oluşturulur?

| CSV'de | AppPulse'ta |
|---|---|
| `sorunlar` dolu | Her sorun için bir **hata** sürtünme olayı (kaynak `OTOMATIK`, şiddet 2), sorununa bağlı. |
| `hata_tekrari` dolu | İlk sorunun olayına tekrar sayısı (yedek tahmin: tekrar × 5 dk). Diğer sorunlarda "bilinmiyor". |
| `hata_tekrari` dolu, `sorunlar` boş | Sorunu belirsiz bir hata → **sınıflandırılmamış** kayıp. |
| `kacis_araci` + `kacis_dk` | Çalışan bildirimi (`CALISAN_BILDIRIMI`, güven 0,6) kaynaklı **kaçış** olayı, ilk soruna bağlı. |

CSV'de olayın kendi saati yoktur; olay zamanı denemenin başlangıcı kabul edilir (hesaplar olay saatini kullanmaz).

## Sınırlar

- **KVKK:** `kullanici_kodu` anonim olmalı. Projede bir şifreleme kütüphanesi olmadığı için adlar otomatik maskelenmez.
- **Yalnızca yeni kurum:** Var olan bir kuruma ekleme ya da güncelleme yoktur; her yükleme yeni bir kurumdur.
- **Kurum listesi yok:** Panel aynı anda bir kurumu gösterir; daha önce yüklenmiş bir kuruma menüden dönülemez (yeniden yükleme gerekir).
- **Dönem otomatik:** Analiz dönemi elle seçilemez (karar 4).
- Hesap yöntemleri ve sınırları demo verisiyle aynıdır: [`VARSAYIMLAR.md`](VARSAYIMLAR.md), [`DOGRULAMA.md`](DOGRULAMA.md).
