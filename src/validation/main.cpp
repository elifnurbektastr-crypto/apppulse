// -----------------------------------------------------------------------------
// apppulse_validation - doğrulama deneyi (Tampon 11)
// -----------------------------------------------------------------------------
// Gerçek kaybı bilinen beş senaryoyu üretir, AppPulse'un gerçek hesap zinciriyle çalıştırır
// ve gerçek ↔ AppPulse karşılaştırmasını yazdırır. Sonuçlar ve yorumları: docs/DOGRULAMA.md.
//
// Kullanım:  apppulse_validation [tohum]     (varsayılan 2026)
// Türkçe karakterler için konsolda önce: chcp 65001

#include "application/AssumptionChanges.h"
#include "application/DisplayNames.h"
#include "validation/ValidationScenarios.h"

#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

using namespace apppulse;
using namespace apppulse::application;

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    try {
        const unsigned seed = argc > 1 ? static_cast<unsigned>(std::strtoul(argv[1], nullptr, 10)) : 2026u;
        std::cout << "AppPulse doğrulama deneyi (tohum " << seed << "): gerçek kaybı bilinen senaryolar\n"
                  << "Karşılaştırma ağırlıksız; dönem Kasım. AppPulse yıllık = dönem × (yıllık iş ÷ dönemdeki iş).\n";
        for (const validation::ScenarioResult& s : validation::runValidation(APPPULSE_SCHEMA_PATH, seed)) {
            std::cout << "\n=== " << s.code << " · " << s.name << " ===\n  Soru: " << s.question << "\n"
                      << "  Yıllık hacim: " << turkishNumber(s.volume.annualAttempts, 0) << " iş ("
                      << volumeSourceText(s.volume) << "), çarpan " << turkishNumber(s.volume.factor(), 2)
                      << (s.volume.seasonalityWarning
                              ? "  UYARI: dönem tipik olmayabilir (yoğunluk "
                                    + turkishNumber(*s.volume.intensityRatio, 2) + " kat)"
                              : std::string())
                      << "\n";
            for (const validation::IssueComparison& c : s.issues) {
                std::cout << "  " << c.issueTitle << "\n"
                          << "     gerçek:   " << turkishNumber(c.trueMinutes, 0) << " dk/dönem, "
                          << turkishNumber(c.trueAnnualTl, 0) << " TL/yıl\n"
                          << "     AppPulse: " << turkishNumber(c.measuredMinutes, 0) << " dk/dönem, "
                          << turkishNumber(c.appAnnualTl, 0) << " TL/yıl   hata: "
                          << (c.trueAnnualTl > 0.0 ? (c.relativeError >= 0 ? "+" : "") +
                                                         turkishNumber(c.relativeError * 100.0, 0) + "%"
                                                   : std::string("(gerçek kayıp 0)"))
                          << "\n     karşılaştırmalı kontrol: " << consistencyName(c.consistency)
                          << (c.comparativeRatio ? " (oran " + turkishNumber(*c.comparativeRatio, 2) + ")"
                                                 : std::string())
                          << ", karşılaştırmalı tahmin " << turkishNumber(c.comparativeMinutes, 0) << " dk\n";
            }
            if (s.issues.size() > 1) {
                std::cout << "  Öncelik (kayıp) sırası gerçekle " << (s.rankingPreserved ? "AYNI" : "FARKLI") << "\n";
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "HATA: " << e.what() << "\n";
        return 1;
    }
}
