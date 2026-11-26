#pragma once
// -----------------------------------------------------------------------------
// FixRecording - "Bu düzeltme uygulandı" kaydı (Tampon 20c)
// -----------------------------------------------------------------------------
// Önerinin gerçekleşmesi ölçülebilsin diye: Yönetici bir sorunu "uygulandı" diye işaretler; bir
// iyileştirme kaydı (Intervention) eklenir ve sorun ÇÖZÜLDÜ olur (öncelik listesinden çıkar).
// Önce / sonra sayfası (ImpactReportService) bu tarihten önceki ve sonraki kaybı aynı kurallarla
// karşılaştırır: tahmini tasarruf ↔ gerçekleşen tasarruf.
//
// Kurallar (ihlalde DomainError, hiçbir şey yazılmaz):
//   - Sorun var olmalı ve henüz çözülmemiş olmalı (aynı düzeltme iki kez kaydedilmez).
//   - Uygulama tarihi gelecekte olamaz (now'dan sonra): yapılmamış düzeltme ölçülemez.
// Kayıt sonradan değiştirilmez (IInterventionRepository: ölçüm gibidir). İki yazma (kayıt + durum)
// aynı veritabanı işleminde olmalı: bunu çağıran (main.cpp) SqliteTransaction ile sağlar; bu
// katman SQLite'ı bilmez.

#include "domain/DateTime.h"
#include "domain/IInterventionRepository.h"
#include "domain/IIssueRepository.h"

#include <cstdint>
#include <optional>
#include <string>

namespace apppulse::application {

// Eklenen iyileştirme kaydının id'sini döndürür.
std::int64_t markFixApplied(domain::IIssueRepository& issues, domain::IInterventionRepository& interventions,
                            std::int64_t issueId, const domain::DateTime& appliedAt,
                            const std::optional<std::string>& note, const domain::DateTime& now);

} // namespace apppulse::application
