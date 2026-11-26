"""AppPulse karar doğrulaması (Tampon 20d): 5 şirket senaryosu.

Her senaryo için önce BEKLENEN DOĞRU KARAR yazıldı (aşağıda, veri üretilmeden önce), sonra veri
üretildi. tests/infrastructure/CompanyScenariosTest.cpp her beklentiyi otomatik denetler; sonuçlar
docs/TEST_RAPORU.md'de.

  1 teknik_hata      Depo/Fatura; kayıp çoğunlukla yazılım hatalarından.
                     BEKLENEN: kök neden dağılımında teknik hata baskın (nedeni bilinen kaybın > %80'i);
                     ilk öncelik teknik bir sorun ve aksiyonu "Hatayı düzelt"; üç teknik sorun önerilir.
  2 kullanim_zorlugu Satış/CRM; yazılım çalışıyor ama ekranlar zor.
                     BEKLENEN: teknik olmayan pay > %80; ilk öncelik kullanım zorluğu, aksiyon
                     "Arayüzü iyileştir"; nadir görülen teknik hata ilk sırada DEĞİL.
  3 egitim_eksigi    Muhasebe; hatalar yalnızca 10 çalışanın 3'ünde (yeni personel).
                     BEKLENEN: ilk öncelik eğitim eksiği, aksiyon "Eğitim ver", sağlamlık "Sağlam".
  4 yuksek_maliyet   Üretim; kayıp büyük ama çözümler çok pahalı.
                     BEKLENEN: hiçbir düzeltme önerilmez (net fayda < 0); bütçe planı büyük bütçeyle de
                     hiçbir şey seçmez. Sistem "kayıp büyük" diye pahalı yatırımı önermemeli.
  5 sinirli_butce    6 sorun, bütçe 20.000 TL; tek başına en faydalı düzeltme pahalı (18.000 TL).
                     BEKLENEN: bütçe planı bütçeyi aşmaz ve net faydaya göre sırayla almaktan (açgözlü)
                     daha iyi sonuç verir; pahalı tek düzeltme yerine birden fazla ucuz düzeltme.
                     REVİZYON (ilk çalıştırma, docs/TEST_RAPORU.md): Olasılık 0,30 iken pahalı düzeltme
                     (+60.672) ucuz kombinasyonlardan (en iyisi +53.445) GERÇEKTEN daha iyiydi; sistem
                     doğru seçti ama veri, senaryonun kurmak istediği durumu oluşturmadı. Beklenti
                     değiştirilmedi; veri düzeltildi (0,30 -> 0,22).
Ortak (her senaryoda): içe aktarma hatasız; dönem Kasım 2026; aynı veri iki kez yüklenince aynı
rakamlar; dönem kaybı, dönemde harcanan toplam iş süresini aşmaz; yerlerin ve kök neden
parçalarının toplamı yıllık kayba eşit.

Kullanım: python tools/senaryo_uret.py   (data/import/senaryolar/ altını baştan üretir)
"""
import datetime as dt
import os
import random
import shutil

ROOT = os.path.join(os.path.dirname(__file__), "..", "data", "import", "senaryolar")
START, END = dt.date(2026, 10, 1), dt.date(2026, 11, 30)


def fmt(t):
    return t.strftime("%d.%m.%Y %H:%M")


def generate(name, seed, tasks, issues, users=10, user_filter=None):
    """tasks: (modül, iş türü, temel dk, günlük adet)
    issues: (modül, iş türü, sorun, kök neden, olasılık, ek dk, maliyet, oran)
    user_filter: sorun adı -> o sorunun görülebildiği kullanıcı kodları (yoksa herkes)."""
    rng = random.Random(seed)
    folder = os.path.join(ROOT, name)
    os.makedirs(folder)
    codes = [f"U{i:02d}" for i in range(1, users + 1)]
    rows = ["modul;is_turu;kullanici_kodu;baslangic;bitis;sonuc;is_buyuklugu;sorunlar;hata_tekrari;kacis_araci;kacis_dk"]
    day = START
    while day <= END:
        if day.weekday() < 5:
            for module, task, base, per_day in tasks:
                t = dt.datetime.combine(day, dt.time(9, 0)) + dt.timedelta(minutes=rng.randint(0, 30))
                for _ in range(per_day):
                    user = rng.choice(codes)
                    minutes = base * rng.uniform(0.9, 1.1)
                    seen, repeat = [], ""
                    for (im, it, title, _cause, p, extra, _cost, _ratio) in issues:
                        allowed = user_filter.get(title) if user_filter else None
                        if im == module and it == task and (allowed is None or user in allowed) and rng.random() < p:
                            seen.append(title)
                            minutes += extra * rng.uniform(0.8, 1.2)
                    if seen:
                        repeat = str(rng.randint(1, 3))
                    end = t + dt.timedelta(minutes=minutes)
                    rows.append(f"{module};{task};{user};{fmt(t)};{fmt(end)};SISTEMDE;;{'|'.join(seen)};{repeat};;")
                    t = end + dt.timedelta(minutes=rng.randint(2, 8))
        day += dt.timedelta(days=1)
    with open(os.path.join(folder, "denemeler.csv"), "w", encoding="utf-8-sig", newline="") as f:
        f.write("\r\n".join(rows) + "\r\n")
    issue_rows = ["modul;sorun;kok_neden;cozum_maliyeti;giderilebilir_oran"]
    for (im, _it, title, cause, _p, _e, cost, ratio) in issues:
        issue_rows.append(f"{im};{title};{cause};{cost:.0f};{str(ratio).replace('.', ',')}")
    with open(os.path.join(folder, "sorunlar.csv"), "w", encoding="utf-8-sig", newline="") as f:
        f.write("\r\n".join(issue_rows) + "\r\n")
    with open(os.path.join(folder, "SIMULE_VERI.txt"), "w", encoding="utf-8") as f:
        f.write("Bu klasördeki veri SİMÜLASYONDUR (tools/senaryo_uret.py, karar doğrulaması 20d).\n")
    print(name, len(rows) - 1, "deneme")


if os.path.isdir(ROOT):
    shutil.rmtree(ROOT)

generate("1_teknik_hata", 101,
         [("Depo", "mal_kabul", 12, 30), ("Fatura", "fatura_kesme", 15, 20)],
         [("Depo", "mal_kabul", "Kayıt zaman aşımı", "TEKNIK_HATA", 0.25, 10, 8000, 0.8),
          ("Depo", "mal_kabul", "Barkod okuyucu donması", "TEKNIK_HATA", 0.15, 8, 5000, 0.7),
          ("Fatura", "fatura_kesme", "Yazdırma hatası", "TEKNIK_HATA", 0.10, 6, 3000, 0.6),
          ("Fatura", "fatura_kesme", "Menü karmaşası", "KULLANIM_ZORLUGU", 0.03, 4, 6000, 0.5)])

generate("2_kullanim_zorlugu", 202,
         [("Satış", "teklif_hazirlama", 20, 15), ("CRM", "musteri_kaydi", 10, 25)],
         [("Satış", "teklif_hazirlama", "Teklif ekranı karmaşık", "KULLANIM_ZORLUGU", 0.35, 8, 12000, 0.6),
          ("CRM", "musteri_kaydi", "Müşteri arama zor", "KULLANIM_ZORLUGU", 0.30, 4, 4000, 0.5),
          ("CRM", "musteri_kaydi", "PDF oluşturma hatası", "TEKNIK_HATA", 0.02, 5, 2000, 0.8)])

generate("3_egitim_eksigi", 303,
         [("Muhasebe", "yevmiye_kaydi", 15, 30)],
         [("Muhasebe", "yevmiye_kaydi", "Yeni personel hatalı kayıt", "EGITIM_EKSIGI", 0.5, 12, 2500, 0.7),
          ("Muhasebe", "yevmiye_kaydi", "Döviz kuru gecikmesi", "TEKNIK_HATA", 0.03, 5, 6000, 0.5)],
         user_filter={"Yeni personel hatalı kayıt": {"U08", "U09", "U10"}})

generate("4_yuksek_maliyet", 404,
         [("Üretim", "is_emri", 25, 25)],
         [("Üretim", "is_emri", "Planlama modülü yavaş", "TEKNIK_HATA", 0.40, 6, 400000, 0.5),
          ("Üretim", "is_emri", "Rapor onay gecikmesi", "SUREC_UYUMSUZLUGU", 0.20, 7, 150000, 0.4)])

generate("5_sinirli_butce", 505,
         [("Satın Alma", "siparis", 18, 25), ("Stok", "sayim", 10, 30)],
         [("Satın Alma", "siparis", "Tedarikçi ekranı yavaş", "TEKNIK_HATA", 0.22, 12, 18000, 0.7),
          ("Satın Alma", "siparis", "Onay bildirimi gelmiyor", "TEKNIK_HATA", 0.15, 9, 8000, 0.6),
          ("Satın Alma", "siparis", "Sipariş formu uzun", "KULLANIM_ZORLUGU", 0.20, 6, 10000, 0.5),
          ("Stok", "sayim", "Sayım ekranı bilinmiyor", "EGITIM_EKSIGI", 0.20, 6, 3000, 0.7),
          ("Stok", "sayim", "El terminali kopuyor", "TEKNIK_HATA", 0.10, 7, 6000, 0.6),
          ("Stok", "sayim", "Lokasyon kodu karışıklığı", "SUREC_UYUMSUZLUGU", 0.05, 5, 9000, 0.3)])
