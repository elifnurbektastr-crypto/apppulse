#pragma once
// -----------------------------------------------------------------------------
// ProjectInfo - iskelet doğrulama dosyası
// -----------------------------------------------------------------------------
// Bu dosyanın amacı: CMake + derleyici + GoogleTest zincirinin uçtan uca
// çalıştığını kanıtlamak. Gerçek domain sınıfları (TaskAttempt, UsageEvent...)
// sonraki adımda eklenecek. O zaman bu dosya ya kalır (panelde sürüm göstermek
// için) ya da silinir.
//
// #pragma once: Bu başlık bir derlemede iki kez eklenirse ikincisini yok say.
// Alternatif: #ifndef/#define "include guard". Aynı işi yapar; #pragma once
// standart değildir ama tüm büyük derleyiciler destekler ve daha kısadır.

#include <string>

// Neden namespace? Proje büyüdükçe "Module", "Application" gibi genel isimler
// başka kütüphanelerle (örn. Qt) çakışabilir. apppulse::domain altına koyarak
// hem çakışmayı önleriz hem de kodun hangi katmana ait olduğu belli olur.
namespace apppulse::domain {

// Neden sınıf değil de serbest fonksiyon?
// Saklanacak bir durum (veri) yok; sadece bilgi döndürüyoruz. C++'ta her şeyin
// sınıf olması gerekmez (Java'dan farklı olarak). Gereksiz sınıf = gereksiz karmaşa.
std::string projectName();
std::string projectVersion();

} // namespace apppulse::domain
