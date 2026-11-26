#include "application/CsvReport.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <sstream>

using namespace apppulse::application;
using namespace apppulse::domain;

// --- csvText: kaçış ve formül koruması ---------------------------------------

TEST(CsvReportTest, PlainTextIsWrittenAsIs)
{
    EXPECT_EQ("Fatura ekranı karmaşık", csvText("Fatura ekranı karmaşık"));
    EXPECT_EQ("Virgül, sorun değil", csvText("Virgül, sorun değil"));   // ayraç ';', virgül serbest
    EXPECT_EQ("", csvText(""));
}

TEST(CsvReportTest, SeparatorQuoteAndNewlineAreQuoted)
{
    EXPECT_EQ("\"Stok; sayım\"", csvText("Stok; sayım"));
    EXPECT_EQ("\"Ekran \"\"Kaydet\"\" düğmesi\"", csvText("Ekran \"Kaydet\" düğmesi"));   // iç tırnak ikilenir
    EXPECT_EQ("\"iki\nsatır\"", csvText("iki\nsatır"));
}

TEST(CsvReportTest, FormulaLikeTextIsNeutralized)
{
    // Karar 5: Excel bunları formül olarak çalıştırabilir.
    EXPECT_EQ("\"'=HYPERLINK(\"\"x\"\")\"", csvText("=HYPERLINK(\"x\")"));   // koruma, sonra tırnak
    EXPECT_EQ("'=1+1", csvText("=1+1"));
    EXPECT_EQ("'+90 dakika", csvText("+90 dakika"));
    EXPECT_EQ("'-5 hata", csvText("-5 hata"));
    EXPECT_EQ("'@komut", csvText("@komut"));
    EXPECT_EQ("\"'=A1;B1\"", csvText("=A1;B1"));   // koruma + tırnak birlikte
    EXPECT_EQ("Toplam = 5", csvText("Toplam = 5"));   // yalnızca BAŞTAKİ karakter önemli
}

// --- csvNumber: Türkçe Excel'in sayı olarak okuyacağı biçim --------------------

TEST(CsvReportTest, NumbersUseDecimalCommaWithoutThousandsSeparator)
{
    EXPECT_EQ("28106,04", csvNumber(28106.04));
    EXPECT_EQ("-9771,50", csvNumber(-9771.5));    // eksi sayı korunur (formül koruması YOK)
    EXPECT_EQ("1234567,89", csvNumber(1234567.891));
    EXPECT_EQ("0,50", csvNumber(0.5));
    EXPECT_EQ("3", csvNumber(3.0, 0));
    EXPECT_EQ("9,1", csvNumber(9.07, 1));
}

TEST(CsvReportTest, NegativeZeroAndNonFiniteValues)
{
    EXPECT_EQ("0,00", csvNumber(-0.001));   // "-0,00" yanıltıcı olurdu
    EXPECT_EQ("", csvNumber(std::numeric_limits<double>::quiet_NaN()));
    EXPECT_EQ("", csvNumber(std::numeric_limits<double>::infinity()));
}

TEST(CsvReportTest, RowJoinsCellsWithSemicolonAndCrlf)
{
    EXPECT_EQ("a;b;\r\n", csvRow({"a", "b", ""}));
}

TEST(CsvReportTest, SuggestedFileNameUsesTheLastIncludedDay)
{
    EXPECT_EQ("apppulse_oncelik_2026-11-01_2026-11-30.csv",
              suggestedCsvFileName(DateTime(2026, 11, 1), DateTime(2026, 12, 1)));
}

// --- Rapor -----------------------------------------------------------------

namespace {

DashboardRow sampleRow(const std::string& title, double netBenefit, PaybackKind kind, double months)
{
    DashboardRow row;
    row.comparative.parts = {{"is", 40, 40}};   // Tampon 21d: yeterli gözlem (az veri uyarısı bu testin konusu değil)
    row.moduleName = "Fatura";
    row.item.title = title;
    row.item.rootCause = RootCause::KullanimZorlugu;
    row.item.action.title = "Arayüzü iyileştir";
    row.item.action.owner = "Ürün / UX ekibi";
    row.item.annualizedWeightedLossTl = 66211.91;
    row.item.remediableRatio = 0.5;
    row.item.expectedAnnualSavingsTl = 33105.96;
    row.item.solutionCostTl = 5000.0;
    row.item.recommended = netBenefit > 0.0;
    row.item.payback.kind = kind;
    row.item.payback.months = months;
    row.netBenefitTl = {12464.0, netBenefit, 46948.0};
    row.robustness = Robustness::Robust;
    return row;
}

CsvReportContext sampleContext(bool simulated)
{
    CsvReportContext context;
    context.organizationName = "Demo Lojistik A.Ş. (simüle veri)";
    context.applicationName = "ERP";
    context.sourceName = "ERP Simülatörü";
    context.simulated = simulated;
    context.periodStart = DateTime(2026, 11, 1);
    context.periodEnd = DateTime(2026, 12, 1);
    context.moduleFilter = "Tüm modüller";
    context.sortOrder = "Net fayda (ilk yıl)";
    return context;
}

std::vector<std::string> lines(const std::string& csv)
{
    std::vector<std::string> result;
    std::size_t start = 0;
    for (std::size_t end = csv.find("\r\n"); end != std::string::npos; end = csv.find("\r\n", start)) {
        result.push_back(csv.substr(start, end - start));
        start = end + 2;
    }
    return result;
}

} // namespace

TEST(CsvReportTest, ReportStartsWithBomAndContextBlock)
{
    DashboardData data;
    const std::string csv = buildPriorityCsv(data, sampleContext(true));
    ASSERT_EQ(0u, csv.rfind(kUtf8Bom, 0));   // ilk 3 bayt BOM

    const auto all = lines(csv.substr(kUtf8Bom.size()));
    EXPECT_EQ("AppPulse — Öncelik listesi", all[0]);
    EXPECT_EQ("Veri;SİMÜLE VERİ — gerçek bir şirkete ait değildir", all[1]);
    EXPECT_NE(std::string::npos, csv.find("Dönem;01.11.2026 – 30.11.2026\r\n"));
    EXPECT_NE(std::string::npos, csv.find("Saatlik maliyet (TL);300,00\r\n"));
    EXPECT_NE(std::string::npos, csv.find("Güven katsayısı: Otomatik ölçüm;0,90\r\n"));
    // Bilgi bloğu ile tablo arasında tek boş satır, ardından başlık.
    EXPECT_NE(std::string::npos, csv.find("\r\n\r\nSıra;Durum;Modül;Sorun;"));
}

TEST(CsvReportTest, RealDataHasNoSimulatedLabel)
{
    const std::string csv = buildPriorityCsv(DashboardData{}, sampleContext(false));
    EXPECT_EQ(std::string::npos, csv.find("SİMÜLE"));
}

TEST(CsvReportTest, PriorityRowsAreWrittenInScreenOrderWithExactNumbers)
{
    DashboardData data;
    data.priorities.push_back(sampleRow("Fatura ekranı karmaşık", 28105.96, PaybackKind::Months, 1.81));
    DashboardRow never = sampleRow("=Onay akışı", -9771.53, PaybackKind::Never, 0.0);
    never.item.solutionCostMissing = true;
    data.priorities.push_back(never);

    const auto all = lines(buildPriorityCsv(data, sampleContext(true)));
    ASSERT_GE(all.size(), 3u);
    const std::string& header = all[all.size() - 3];
    EXPECT_EQ("Sıra;Durum;Modül;Sorun;Kök neden;Önerilen aksiyon;Sorumlu;Yıllık kayıp (TL);Giderilebilir oran;"
              "Yıllık tasarruf (TL);Çözüm maliyeti (TL);Net fayda (TL);Net fayda kötümser (TL);"
              "Net fayda iyimser (TL);Sağlamlık;Geri ödeme (ay);Geri ödeme durumu;Uyarı",
              header);
    EXPECT_EQ("1;Önerilir;Fatura;Fatura ekranı karmaşık;Kullanım zorluğu;Arayüzü iyileştir;Ürün / UX ekibi;"
              "66211,91;0,50;33105,96;5000,00;28105,96;12464,00;46948,00;Sağlam;1,8;ay;",
              all[all.size() - 2]);
    // Hiç geri ödemeyen: ay sütunu boş, durum yazılı; başlık formül gibi başladığı için korunmuş.
    EXPECT_EQ("2;Önerilmez;Fatura;'=Onay akışı;Kullanım zorluğu;Arayüzü iyileştir;Ürün / UX ekibi;"
              "66211,91;0,50;33105,96;5000,00;-9771,53;12464,00;46948,00;Sağlam;;geri ödenmez;"
              "Maliyet girilmemiş olabilir",
              all.back());
}

TEST(CsvReportTest, ImmediatePaybackIsZeroMonths)
{
    DashboardData data;
    data.priorities.push_back(sampleRow("Ücretsiz çözüm", 100.0, PaybackKind::Immediate, 0.0));
    const auto all = lines(buildPriorityCsv(data, sampleContext(true)));
    EXPECT_NE(std::string::npos, all.back().find(";0,0;hemen;"));
}
