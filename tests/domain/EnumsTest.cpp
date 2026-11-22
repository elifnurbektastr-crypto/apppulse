#include "domain/Enums.h"

#include "domain/DomainError.h"

#include <gtest/gtest.h>

#include <vector>

using namespace apppulse::domain;

// Test stratejisi:
//  1. Gidiş-dönüş (round-trip): her değer metne çevrilip geri okununca aynı
//     değer çıkmalı. Tablodaki bir yazım hatasını veya eksik satırı yakalar.
//  2. Metinler şemayla birebir aynı olmalı: veritabanı bu metinleri kabul ediyor.
//  3. Geçersiz metin DomainError fırlatmalı.

// --- 1. Gidiş-dönüş -----------------------------------------------------------

TEST(EnumsTest, TaskOutcomeRoundTrip)
{
    const std::vector<TaskOutcome> all = {
        TaskOutcome::SistemdeTamamlandi, TaskOutcome::BaskaYoldaTamamlandi, TaskOutcome::Terk};
    for (TaskOutcome value : all) {
        EXPECT_EQ(value, parseTaskOutcome(toString(value)));
    }
}

TEST(EnumsTest, DataSourceRoundTrip)
{
    const std::vector<DataSource> all = {
        DataSource::Otomatik, DataSource::CalisanBildirimi,
        DataSource::YoneticiTahmini, DataSource::Dogrulanmis, DataSource::SupheliKacis};
    for (DataSource value : all) {
        EXPECT_EQ(value, parseDataSource(toString(value)));
    }
    EXPECT_EQ("SUPHELI_KACIS", toString(DataSource::SupheliKacis));   // şemadaki metin
}

TEST(EnumsTest, AllDataSourcesListIsComplete)
{
    // Yeni bir kaynak enum'a eklenip bu listeye eklenmezse, güven katsayısı
    // hiç kaydedilmezdi. Liste, şemadaki CHECK listesiyle aynı sayıda olmalı.
    EXPECT_EQ(5u, kAllDataSources.size());
    EXPECT_EQ(DataSource::Otomatik, kAllDataSources[0]);
    EXPECT_EQ(DataSource::Dogrulanmis, kAllDataSources[3]);
    EXPECT_EQ(DataSource::SupheliKacis, kAllDataSources[4]);
}

TEST(EnumsTest, EscapeAnswerRoundTrip)
{
    for (EscapeAnswer value : {EscapeAnswer::Evet, EscapeAnswer::Hayir}) {
        EXPECT_EQ(value, parseEscapeAnswer(toString(value)));
    }
    EXPECT_EQ("EVET", toString(EscapeAnswer::Evet));
    EXPECT_EQ("HAYIR", toString(EscapeAnswer::Hayir));
    EXPECT_THROW(parseEscapeAnswer("evet"), DomainError);
}

TEST(EnumsTest, AllRootCausesListIsComplete)
{
    EXPECT_EQ(4u, kAllRootCauses.size());
    for (RootCause cause : kAllRootCauses) {
        EXPECT_EQ(cause, parseRootCause(toString(cause)));   // her biri geçerli bir değer
    }
}

TEST(EnumsTest, EventTypeRoundTrip)
{
    for (EventType value : {EventType::Friction, EventType::Workaround}) {
        EXPECT_EQ(value, parseEventType(toString(value)));
    }
    EXPECT_EQ("FRICTION", toString(EventType::Friction));
    EXPECT_EQ("WORKAROUND", toString(EventType::Workaround));
}

TEST(EnumsTest, FrictionKindRoundTrip)
{
    const std::vector<FrictionKind> all = {
        FrictionKind::Hata, FrictionKind::Yavaslik, FrictionKind::Tekrar, FrictionKind::Terk};
    for (FrictionKind value : all) {
        EXPECT_EQ(value, parseFrictionKind(toString(value)));
    }
}

TEST(EnumsTest, BaselineMethodRoundTrip)
{
    for (BaselineMethod value : {BaselineMethod::Manuel, BaselineMethod::Medyan}) {
        EXPECT_EQ(value, parseBaselineMethod(toString(value)));
    }
}

TEST(EnumsTest, RootCauseRoundTrip)
{
    const std::vector<RootCause> all = {
        RootCause::TeknikHata, RootCause::KullanimZorlugu,
        RootCause::EgitimEksigi, RootCause::SurecUyumsuzlugu};
    for (RootCause value : all) {
        EXPECT_EQ(value, parseRootCause(toString(value)));
    }
}

TEST(EnumsTest, IssueStatusRoundTrip)
{
    for (IssueStatus value : {IssueStatus::Acik, IssueStatus::Inceleniyor, IssueStatus::Cozuldu}) {
        EXPECT_EQ(value, parseIssueStatus(toString(value)));
    }
}

// --- 2. Metinler şemayla aynı ---------------------------------------------------
// Gidiş-dönüş testi, iki yönde de aynı yanlış metin kullanılırsa geçer.
// Bu yüzden birkaç metni data/schema.sql'den kopyalayıp doğrudan karşılaştırıyoruz.

TEST(EnumsTest, TextsMatchDatabaseSchema)
{
    EXPECT_EQ("SISTEMDE_TAMAMLANDI", toString(TaskOutcome::SistemdeTamamlandi));
    EXPECT_EQ("BASKA_YOLDA_TAMAMLANDI", toString(TaskOutcome::BaskaYoldaTamamlandi));
    EXPECT_EQ("CALISAN_BILDIRIMI", toString(DataSource::CalisanBildirimi));
    EXPECT_EQ("YAVASLIK", toString(FrictionKind::Yavaslik));
    EXPECT_EQ("MEDYAN", toString(BaselineMethod::Medyan));
    EXPECT_EQ("SUREC_UYUMSUZLUGU", toString(RootCause::SurecUyumsuzlugu));
    EXPECT_EQ("INCELENIYOR", toString(IssueStatus::Inceleniyor));
}

TEST(EnumsTest, SameWordInDifferentEnumsDoesNotClash)
{
    // "TERK" hem TaskOutcome'da hem FrictionKind'da var. enum class sayesinde
    // ikisi ayrı tiplerdir; aynı metinden ikisi de doğru okunur.
    EXPECT_EQ(TaskOutcome::Terk, parseTaskOutcome("TERK"));
    EXPECT_EQ(FrictionKind::Terk, parseFrictionKind("TERK"));
}

// --- 3. Geçersiz metin -------------------------------------------------------

TEST(EnumsTest, UnknownTextThrowsDomainError)
{
    EXPECT_THROW(parseTaskOutcome("BILINMEYEN"), DomainError);
    EXPECT_THROW(parseDataSource(""), DomainError);
    EXPECT_THROW(parseRootCause("TEKNIK HATA"), DomainError);   // alt çizgi yerine boşluk
}

TEST(EnumsTest, ParsingIsCaseSensitive)
{
    // Şemadaki CHECK kısıtı da büyük/küçük harf duyarlıdır; tutarlı olmalıyız.
    EXPECT_THROW(parseTaskOutcome("terk"), DomainError);
    EXPECT_THROW(parseIssueStatus("Acik"), DomainError);
}

TEST(EnumsTest, ErrorMessageContainsTheBadText)
{
    // Hata mesajı, sorunu bulmaya yetecek bilgi içermeli.
    try {
        parseDataSource("SENSOR");
        FAIL() << "DomainError bekleniyordu";
    } catch (const DomainError& e) {
        EXPECT_NE(std::string(e.what()).find("SENSOR"), std::string::npos);
    }
}
