#pragma once
// -----------------------------------------------------------------------------
// Translate - Panelin çok dilliliği (Tampon 21e-2)
// -----------------------------------------------------------------------------
// Kaynak dil Türkçe: Arayüz metinleri kodda Türkçe yazılır ve T("...") içinden geçer. Seçilen dilin çevirisi
// (translations/apppulse_<kod>.qm, Qt Linguist biçimi) açılışta yüklenir; bir metnin çevirisi yoksa Türkçesi
// görünür (hiçbir metin boş kalmaz).
//
// Neden tek bağlam ("AppPulse")? Aynı Türkçe metin (ör. "Yıllık kayıp") birçok ekranda geçiyor; tek bağlamda bir
// kez çevrilir, her yerde aynı karşılığı alır. Çeviri kaynakları: translations/kaynak/<kod>.json (düzenlenebilir),
// tools/ceviri.py bunlardan .ts üretir, derleme .qm'e çevirir.
//
// Hesap katmanı (Qt'siz) bazı sabit etiketler üretir ("Sağlam", "Hatayı düzelt"...): trApp aynı sözlükten çevirir.
// İçinde sayı geçen hesap metinleri (ör. uyarılar) burada değil, arayüzde T("... %1 ...").arg(n) ile kurulur.

#include <QCoreApplication>
#include <QString>

#include <string>

namespace apppulse::ui {

inline QString T(const char* turkish)
{
    return QCoreApplication::translate("AppPulse", turkish);
}

inline QString trApp(const std::string& turkishUtf8)
{
    return QCoreApplication::translate("AppPulse", turkishUtf8.c_str());
}

} // namespace apppulse::ui
