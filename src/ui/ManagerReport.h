#pragma once
// -----------------------------------------------------------------------------
// ManagerReport - Tek sayfalık yönetici raporu (PDF) (Tampon 21f)
// -----------------------------------------------------------------------------
// Hocaya, bir yöneticiye ya da başvuruya e-postayla gönderilebilir özet: ana rakamlar, yıllık kaybın nasıl
// hesaplandığı, öncelikli kararlar, kaybın yerleri ve nedenleri. Seçili dilde (T()) ve simüle veri ise açıkça
// etiketli. Rakamlar paneldekiyle AYNI kaynaktan (DashboardData): rapor hesap yapmaz, yalnızca yazar.
//
// Neden HTML -> QTextDocument -> QPdfWriter? Ek kütüphane gerektirmez (QtGui), tablo ve sayfa bölme hazır gelir;
// metin seçilebilir ve aranabilir kalır (ekran görüntüsünün aksine).

#include "application/DashboardService.h"
#include "domain/Assumptions.h"

#include <QString>

namespace apppulse::ui {

struct DataIdentity;

QString managerReportHtml(const application::DashboardData& data, const DataIdentity& identity,
                          const domain::Assumptions& assumptions);

// PDF'e yazar (A4). Başarısızsa false ve error dolu.
bool writeManagerReportPdf(const QString& path, const QString& html, QString* error);

} // namespace apppulse::ui
