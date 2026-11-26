"""AppPulse çeviri hattı (Tampon 21e-2).

Kaynak dil Türkçe. Arayüz metinleri kodda T("...") içinde; hesap katmanının sabit etiketleri (ör. "Sağlam",
"Hatayı düzelt") aşağıdaki APP_LABELS listesinde.

  python tools/ceviri.py kaynak     -> translations/kaynak.json  (çevrilecek bütün metinler, sıralı)
  python tools/ceviri.py derle      -> translations/apppulse_<kod>.ts  (translations/kaynak/<kod>.json'dan)
                                       ve kapsama raporu (her dilde eksik metin sayısı)

.ts dosyalarını derleme (CMake, qt_add_lrelease) .qm'e çevirir; program açılışta seçilen dilinkini yükler.
Çevirisi olmayan metin Türkçe görünür (boş kalmaz). Sözlük: {"Türkçe metin": "çeviri"}.
"""
import glob
import json
import os
import re
import sys
from xml.sax.saxutils import escape

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
UI = os.path.join(ROOT, "src", "ui")
TR_DIR = os.path.join(ROOT, "translations")
CONTEXT = "AppPulse"

# Hesap katmanının (Qt'siz) arayüzde trApp ile gösterilen sabit etiketleri.
APP_LABELS = [
    # ScenarioAnalyzer: robustnessLabel
    "Sağlam", "Varsayıma bağlı", "Yalnızca iyimser senaryoda kârlı", "Kârlı değil",
    # DisplayNames: paybackKindName
    "hemen", "ay", "10 yıldan uzun", "geri ödenmez",
    # DisplayNames: kök neden, veri kaynağı, karşılaştırmalı kontrol
    "Teknik hata", "Kullanım zorluğu", "Eğitim eksiği", "Süreç uyumsuzluğu",
    "Otomatik ölçüm", "Çalışan bildirimi", "Yönetici tahmini", "Doğrulanmış", "Şüpheli kaçış (teyitsiz)",
    "Tutarlı", "Atama yüksek olabilir", "Atama düşük olabilir", "Yetersiz veri", "Belirsiz (birlikte görülüyor)",
    # RootCauseAdvisor: önerilen aksiyonlar
    "Hatayı düzelt", "Yazılım / BT ekibi",
    "Hatanın teknik nedenini bulup düzeltin; düzeltmeden sonra aynı iş türünün süresini izleyin.",
    "Arayüzü iyileştir", "Ürün / UX ekibi",
    "Ekranı ve iş akışını sadeleştirin; kullanıcıların takıldığı adımları gözlemleyin.",
    "Eğitim ver", "İK / eğitim birimi ve ekip yöneticisi",
    "Hedefli kısa bir eğitim ve yardım dokümanı hazırlayın; kodu değiştirmek gerekmeyebilir.",
    "Süreci gözden geçir", "Süreç sahibi (iş birimi)",
    "Yazılımın varsaydığı akış ile gerçek süreç uyuşmuyor. Önce süreci netleştirin, sonra yazılımın mı yoksa "
    "sürecin mi değişeceğine karar verin.",
]

LITERAL = re.compile(r'\bT\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\)')
PART = re.compile(r'"((?:[^"\\]|\\.)*)"')


def c_unescape(text):
    """C++ dizgi kaçışlarını çözer (\\n, \\", \\\\): çalışma zamanındaki metin sözlük anahtarıdır."""
    return re.sub(r'\\(n|t|"|\\)', lambda m: {"n": "\n", "t": "\t", '"': '"', "\\": "\\"}[m.group(1)], text)


def sources():
    found = set(APP_LABELS)
    for path in glob.glob(os.path.join(UI, "*.cpp")):
        text = open(path, encoding="utf-8").read()
        for m in LITERAL.finditer(text):
            found.add(c_unescape("".join(PART.findall(m.group(1)))))
    return sorted(found)


def write_sources():
    items = sources()
    os.makedirs(TR_DIR, exist_ok=True)
    with open(os.path.join(TR_DIR, "kaynak.json"), "w", encoding="utf-8") as f:
        json.dump(items, f, ensure_ascii=False, indent=1)
    print(len(items), "metin ->", os.path.join("translations", "kaynak.json"))


def build():
    items = sources()
    for path in sorted(glob.glob(os.path.join(TR_DIR, "kaynak", "*.json"))):
        code = os.path.splitext(os.path.basename(path))[0]
        table = json.load(open(path, encoding="utf-8"))
        lines = ['<?xml version="1.0" encoding="utf-8"?>', "<!DOCTYPE TS>",
                 f'<TS version="2.1" language="{code}" sourcelanguage="tr">', "<context>",
                 f"    <name>{CONTEXT}</name>"]
        missing = 0
        for source in items:
            translation = table.get(source)
            lines.append("    <message>")
            lines.append(f"        <source>{escape(source)}</source>")
            if translation:
                lines.append(f"        <translation>{escape(translation)}</translation>")
            else:
                missing += 1
                lines.append('        <translation type="unfinished"></translation>')
            lines.append("    </message>")
        lines += ["</context>", "</TS>", ""]
        with open(os.path.join(TR_DIR, f"apppulse_{code}.ts"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(lines))
        unused = [k for k in table if k not in set(items)]
        print(f"{code}: {len(items) - missing}/{len(items)} çevrildi, {missing} eksik, {len(unused)} kullanılmayan")


if __name__ == "__main__":
    {"kaynak": write_sources, "derle": build}.get(sys.argv[1] if len(sys.argv) > 1 else "", lambda: print(__doc__))()
