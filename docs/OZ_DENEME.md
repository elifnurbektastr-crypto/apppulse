# Kendi üzerinde deneme: ölçüm ajanı gerçek bir bilgisayarda

Bu belge, ölçüm ajanının simülasyon dışında, gerçek bir bilgisayarda ve gerçek kullanımda nasıl çalıştığını anlatır.
Bir şirket pilotu değildir: **tek kullanıcı (geliştiricinin kendisi), kısa bir süre ve tek bir bilgisayar.** Amaç
TL rakamı üretmek değil, ajanın gerçek pencerelerde neyi doğru yakaladığını ve nerede yetersiz kaldığını görmektir.

Ölçüm sürüyor; belge veri arttıkça güncellenecek. Ham günlük depoda yoktur (kişisel kullanım verisi); aşağıdaki
rakamlar günlükten çıkarılmış toplamlardır.

## Kurulum

- **Süre:** 23–28 Kasım 2026. Bilgisayarın kapalı ya da uykuda olduğu zamanlar kayıt dışı.
- **Ajan:** Dağıtım paketindeki `apppulse_agent.exe`. İlk açılışta onay verildi; anonim kod üretildi.
- **Kurallar:** 19 kural (`docs/AJAN.md` biçiminde). Program adı ve pencere başlığındaki bir kelimeye göre
  ekran tanımlanır: kod düzenleyici, terminal, tarayıcı, yapay zekâ sohbet uygulaması, Excel ve Word. Kural yazmak
  için pencere başlıkları bir kez, yalnızca ekranda bakılarak incelendi; başlıklar kaydedilmedi.
- **Kurallar bir kez değişti (26 Kasım):** İlk kurallar etkinlik türüne göreydi (terminal, tarayıcı, kod). İş
  projelere göre ayrılsın diye, gerçek pencere başlıklarına bakılarak yeniden yazıldı.

## Ne ölçüldü?

**Dönem 2 (26 Kasım 09:45 – 28 Kasım 19:43, yeni kurallar):** 614 olay, 5,1 saat aktif kullanım, 8,7 saat boşta
kalma (süreden düşüldü). Panel bu günlüğü hatasız içe aktardı: 118 iş.

| Yer (kuralın verdiği ad) | Aktif sürenin payı |
|---|---|
| Terminal: adı projeyi söylemeyen oturumlar | %33,5 |
| Tarayıcı: genel gezinme | %28,1 |
| Kurallarda olmayan programlar (yalnızca "DIGER") | %17,4 |
| Diğer proje (kod yardımcısı, bulut kurulumu, uygulamayı deneme, yönetim sayfası) | %16,4 |
| Yapay zekâ sohbet uygulaması | %4,6 |
| Ofis programları | %0,1 |
| AppPulse | %0,0 |

**Dönem 1 (23–26 Kasım, ilk kurallar):** 2,8 saat aktif, 3,7 saat boşta. En büyük pay terminal (%54) ve tarayıcı
(%14). Bu dönem eski etiketlerle kaldı (aşağıda, "Çalışmayanlar" 4).

## Çalışanlar

1. **Ajan kesintisiz çalıştı.** 26 Kasım'da başlatıldı, uyku ve uyanmalardan sonra da çalışmaya devam etti; çökme
   ya da elle yeniden başlatma olmadı.
2. **Boşta kalma düşülüyor ve fark büyük.** Dönem 2'de boşta geçen süre (8,7 saat) aktif süreden (5,1 saat) fazla.
   Düşülmeseydi ölçülen süreler yaklaşık 2,7 kat fazla çıkardı. Ekranda açık kalan pencere, çalışılan süre sayılmıyor.
3. **Gizlilik korumaları gerçek veride de tuttu.** Günlükte yalnızca zaman, anonim kod, olay türü ve kuralın verdiği
   ad var. Pencere başlığı, belge ya da site adı yok. Kurallarda olmayan programlar yalnızca "DIGER" olarak geçiyor;
   hangi program olduğu bile yazılmıyor (%17,4).
4. **Uyku sırasında oluşan sıra bozukluğu içe aktarmada düzeliyor.** Boşta kalma olayı, son dokunuşun zamanıyla
   yazılır. Bilgisayar uykudan uyanınca bu zaman, kendisinden önce yazılmış olaylardan daha erken olabiliyor
   (günlükte 5 kez). İçe aktarıcı olayları zamana göre sıraladığı için panel doğru hesaplıyor. Günlüğü sıralamadan
   okuyan basit bir betik ise negatif süreler buldu; bu, günlük biçiminin belgelenmesi gereken bir özelliği.

## Çalışmayanlar

1. **İşin projeye ayrılması pencere başlığına bağlı ve başlık her zaman bilgi vermiyor.** Terminal sekmesinin başlığı
   oturumun adıdır. Adı projeyi söylemeyen oturumlar (ör. "önceki oturuma devam") hiçbir projeye ayrılamadı ve en
   büyük pay bu oldu (%33,5). Bu haftanın işinin çoğu AppPulse üzerindeydi, ama ölçümde AppPulse'un payı %0. Ajan bu
   kullanımda projeye ayrılan süreyi **olduğundan az** gösteriyor.
2. **Bazı programlar hiç ayrılamıyor.** Yapay zekâ sohbet uygulamasının başlığı hangi proje için kullanıldığını
   söylemiyor; tarayıcıdaki genel gezinme de öyle (%28,1).
3. **Kayıp rakamları bu tür iş için anlamsız.** Panel, tarayıcı ve terminal için yılda 22.000 – 26.000 TL arası "kayıp"
   gösteriyor. Bu bir hata değil, yöntemin varsayımının dışına çıkılması: AppPulse beklenen süreyi aynı işin önceki
   denemelerinden çıkarır ve bunu aşan süreyi kayıp sayar. Bu, fatura kesme ya da stok kaydı gibi **tekrarlanan ve
   süresi benzer** işlerde anlamlıdır. Kod yazmak ya da araştırmak gibi serbest işlerde sürenin değişmesi doğaldır.
   Ayrıca hiç hata kuralı tanımlanmadığı için kaybın tamamı "sınıflandırılmamış yavaşlık"; panel bunu "yalnızca
   sınıflandırılmamış" diye etiketliyor, ama ayrıca uyarmıyor.
4. **Kurallar değişince eski günlük yeniden etiketlenemiyor.** Pencere başlıkları bilerek kaydedilmediği için 23–26
   Kasım günlüğü yeni kurallarla yeniden yorumlanamıyor. Bu, gizlilik ile sonradan analiz edebilme arasındaki bilinçli
   bir tercih; bir şirkette kurallar ölçüm başlamadan önce, deneme günlükleriyle sınanmalı.

## Ürün için çıkan dersler

- **Tekrarlanmayan iş için uyarı:** Bir yerde süreler çok dağınıksa ya da hiç hata kuralı yoksa, panel kayıp rakamı
  yerine "bu iş türünde beklenen süre güvenilir değil" demeli. (Henüz yapılmadı.)
- **Kural yazarken başlık örnekleri:** Kuralların hangi pencereleri yakaladığını, başlıkları kaydetmeden ekranda
  gösteren bir "kural deneme" modu, kural yazmayı kolaylaştırır ve "ayrılamayan" payı baştan gösterir.
- **Doğru kullanım alanı:** Bu deneme, AppPulse'un bir geliştiricinin serbest çalışmasını değil, bir şirketteki
  tekrarlanan iş süreçlerini ölçmek için uygun olduğunu doğruluyor. Ajanın teknik kısmı (sürekli çalışma, boşta
  kalma, gizlilik, içe aktarma) gerçek kullanımda çalıştı; yöntemin uygulanabileceği alan ise sınırlı.

## Sınırlar

Tek kişi, birkaç günlük ve düzensiz kullanım. Rakamlar bir şirkete ya da başka bir kullanıcıya genellenemez. Ölçen
ve ölçülen aynı kişi olduğu için, ölçüldüğünü bilmenin davranışı değiştirmiş olması da mümkün.
