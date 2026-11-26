"""Sıralı çeviri dizisini (translations/kaynak.json sırasıyla) anahtarlı sözlüğe çevirir ve denetler.

  python tools/ceviri_dizi.py <kod> <dizi.json>   ->  translations/kaynak/<kod>.json

Denetimler (hata varsa hiçbir şey yazılmaz):
  - dizi uzunluğu = kaynak metin sayısı
  - her çeviride %1, %2 ... yer tutucuları kaynaktakiyle aynı küme (eksik ya da fazla yer tutucu,
    ekranda yanlış ya da eksik rakam demektir)
  - kaynak \\n ile başlıyor/bitiyorsa çeviri de (satır düzeni bozulmasın)
"""
import json
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PLACEHOLDER = re.compile(r"%\d")


def main(code, array_path):
    sources = json.load(open(os.path.join(ROOT, "translations", "kaynak.json"), encoding="utf-8"))
    items = json.load(open(array_path, encoding="utf-8"))
    errors = []
    if len(items) != len(sources):
        errors.append(f"uzunluk {len(items)} != {len(sources)}")
    for i, (src, tr) in enumerate(zip(sources, items)):
        if sorted(PLACEHOLDER.findall(src)) != sorted(PLACEHOLDER.findall(tr)):
            errors.append(f"{i}: yer tutucu farklı: {src!r} -> {tr!r}")
        if src.startswith("\n") != tr.startswith("\n") or src.endswith("\n") != tr.endswith("\n"):
            errors.append(f"{i}: satır sonu farklı: {src!r} -> {tr!r}")
    if errors:
        print("\n".join(errors[:30]))
        sys.exit(1)
    out = os.path.join(ROOT, "translations", "kaynak", f"{code}.json")
    json.dump(dict(zip(sources, items)), open(out, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(f"{code}: {len(items)} çeviri -> {os.path.relpath(out, ROOT)}")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
