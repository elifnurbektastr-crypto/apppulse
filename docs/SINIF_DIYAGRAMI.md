# AppPulse — Güncel Sınıf Diyagramı

> Bu diyagram **koddaki** sınıfları gösterir (İş birimi 5 + Tampon önce/sonra). Proje özetindeki ilk diyagramdan farklar ve
> gerekçeleri en alttaki tabloda. Diyagramı okunur tutmak için yalnızca önemli alanlar ve metotlar gösterildi.
> Diyagramlar Mermaid ile yazıldı; GitHub ve VS Code (Mermaid eklentisiyle) doğrudan çizer.

## 1. Domain (saf C++, hiçbir şeye bağımlı değil)

```mermaid
classDiagram
    class Organization {
        +name
    }
    class Application {
        +name
        +optional~double~ investmentCost
    }
    class Module {
        +name
        +optional~double~ annualAttemptVolume
    }
    class TaskBaseline {
        +taskType
        +expectedMinutes
        +BaselineMethod method
    }
    class TaskAttempt {
        +taskType
        +userCode
        +startedAt
        +optional~DateTime~ endedAt
        +TaskOutcome outcome
        +durationMinutes() optional~double~
        +addEvent(unique_ptr~UsageEvent~)
    }
    class UsageEvent {
        <<abstract>>
        +DataSource source
        +occurredAt
        +optional~int64~ issueId
        +type()* EventType
        +estimatedLostMinutes(Assumptions)* double
    }
    class FrictionEvent {
        +FrictionKind kind
        +optional~int~ severity
        +optional~int~ retryCount
    }
    class WorkaroundEvent {
        +altTool
        +minutesSpent
    }
    class Issue {
        +title
        +category
        +RootCause rootCause
        +solutionCost
        +IssueStatus status
        +remediableRatioLow
        +remediableRatio
        +remediableRatioHigh
    }
    class Assumptions {
        +hourlyCost
        +minutesPerRetry
        +slownessThreshold
        +confidenceDelta
        +outlierMaxMinutes
        +confidenceWeight(DataSource) double
    }

    Organization "1" --> "*" Application
    Application "1" --> "*" Module
    Module "1" --> "*" TaskAttempt
    Module "1" --> "*" TaskBaseline
    Module "1" --> "*" Issue
    TaskAttempt "1" *-- "*" UsageEvent : sahiplenir
    UsageEvent "*" ..> "0..1" Issue : issueId
    UsageEvent <|-- FrictionEvent
    UsageEvent <|-- WorkaroundEvent

    class ITaskAttemptRepository {
        <<interface>>
    }
    class IStructureRepository {
        <<interface>>
    }
    class IIssueRepository {
        <<interface>>
    }
    class IAssumptionsRepository {
        <<interface>>
    }
    class ITaskBaselineRepository {
        <<interface>>
    }
    class IEventSourceAdapter {
        <<interface>>
    }
    class Intervention {
        +DateTime appliedAt
        +optional~string~ note
    }
    class IInterventionRepository {
        <<interface>>
    }
    Issue "1" --> "*" Intervention
    class EscapeCheck {
        +EscapeAnswer answer
        +DateTime answeredAt
    }
    class IEscapeCheckRepository {
        <<interface>>
        +confirm()
        +deny()
    }
    TaskAttempt "1" --> "0..1" EscapeCheck : sorulan cevap
```

`optional<T>`: değer boş olabilir (şemada NULL olabilen sütunlar).
`TaskAttempt *-- UsageEvent` (dolu elmas) **kompozisyondur**: Olaylar denemeye aittir (`unique_ptr`) ve onunla birlikte yok olur.
Yardımcılar: `DateTime` (değer nesnesi), `DomainError` (istisna), enum'lar (`Enums.h`).

## 2. Application (yalnızca domain'e bağlı)

```mermaid
classDiagram
    class IBaselineCalculator {
        <<interface>>
        +expectedMinutes() double
    }
    class ManualBaselineCalculator
    class MedianBaselineCalculator {
        +minimumSampleSize
    }
    class FallbackBaselineCalculator
    IBaselineCalculator <|.. ManualBaselineCalculator
    IBaselineCalculator <|.. MedianBaselineCalculator
    IBaselineCalculator <|.. FallbackBaselineCalculator
    FallbackBaselineCalculator o-- IBaselineCalculator : birincil ve yedek
    ManualBaselineCalculator ..> ITaskBaselineRepository
    note for FallbackBaselineCalculator "Önce manuel değer, yoksa medyan"

    class ICostCalculator {
        <<interface>>
        +costTl() double
        +weightedCostTl() double
    }
    class TimeBasedCostCalculator
    ICostCalculator <|.. TimeBasedCostCalculator

    class IPrioritizationStrategy {
        <<interface>>
        +score(Issue, yillikKayip) double
    }
    class NetBenefitStrategy
    IPrioritizationStrategy <|.. NetBenefitStrategy

    class AnalyticsService {
        +analyzeModule() ModuleLossReport
    }
    class ImprovementPlanner {
        +plan() ImprovementPlan
    }
    class DashboardService {
        +build() DashboardData
    }
    class ScenarioAnalyzer {
        +analyzeModule() ModuleScenarios
    }
    note for ScenarioAnalyzer "Kotumser / beklenen / iyimser: katsayi +- delta, oran low/high"

    ScenarioAnalyzer ..> AnalyticsService
    DashboardService ..> ScenarioAnalyzer
    class ImpactReportService {
        +analyze() vector~InterventionImpact~
    }
    ImpactReportService ..> AnalyticsService
    ImpactReportService ..> IInterventionRepository
    DashboardService ..> ImpactReportService
    class EscapeCheckService {
        +detect() int
        +pending() vector~SuspectedEscape~
        +pendingFor(userCode)
        +summarize() vector~EscapeSummary~
        +confirm()
        +deny()
    }
    EscapeCheckService ..> ITaskAttemptRepository
    EscapeCheckService ..> IBaselineCalculator
    EscapeCheckService ..> IEscapeCheckRepository
    AnalyticsService ..> ITaskAttemptRepository
    AnalyticsService ..> IBaselineCalculator
    AnalyticsService ..> ICostCalculator
    ImprovementPlanner ..> IPrioritizationStrategy
    DashboardService ..> AnalyticsService
    DashboardService ..> ImprovementPlanner
    DashboardService ..> IStructureRepository
    DashboardService ..> IIssueRepository
```

Sınıf olmayan saf fonksiyonlar (saklanacak durumları olmadığı için):
`calculateAttemptLoss` (kayıp süre ve dayanağı), `allocateLoss` (kaybı sorunlara dağıtma), `median`,
`isOutlier` / `isEligibleForBaseline`.

İş birimi 5: `leakageRatio(yıllıkKayıp, yatırım?)` (yatırım yok ya da 0 ise boş) ve `updateInvestmentCost`
(`InvestmentLeakage`); `DashboardService` uygulamanın yatırımını `IStructureRepository` üzerinden okur.

İş birimi 4: `calculatePayback(maliyet, yıllıkTasarruf)` → `Payback` (Hemen / Ay / 10 yıldan uzun / Geri ödenmez);
planlayıcı, senaryo analizi ve `DashboardService` (`PriorityOrder`: net fayda ya da geri ödeme) kullanır.
Geri ödeme bilinçli olarak yeni bir `IPrioritizationStrategy` yapılmadı: "Önerilir" etiketinin anlamı sıralamadan bağımsız kalmalı.

İş birimi 2: `recommendActionFor(RootCause)` ve `isTechnical(RootCause)` (`RootCauseAdvisor`, tablo ile eşleme;
kalıtım bilinçli olarak yok), `reclassifyIssue` (kök neden değiştirme işlemi). `ImprovementRecommendation` her satırda
önerilen aksiyonu taşır; `DashboardData` kök nedene göre kayıp dağılımını ve teknik olmayan payı içerir.

## 3. Infrastructure ve UI

```mermaid
classDiagram
    class SqliteDatabase {
        <<RAII>>
        +execute(sql)
        +lastInsertRowId()
    }
    class SqliteStatement {
        <<RAII>>
        +bind()
        +step() bool
        +getText() / getInt64() / getDouble()
    }
    class SqliteTransaction {
        <<RAII>>
        +commit()
    }
    note for SqliteDatabase "Elle RAII: Rule of Five"
    note for SqliteStatement "unique_ptr ve ozel silici: Rule of Zero"
    note for SqliteTransaction "commit edilmezse yikici ROLLBACK yapar"

    ITaskAttemptRepository <|.. SqliteTaskAttemptRepository
    IStructureRepository <|.. SqliteStructureRepository
    IIssueRepository <|.. SqliteIssueRepository
    IAssumptionsRepository <|.. SqliteAssumptionsRepository
    ITaskBaselineRepository <|.. SqliteTaskBaselineRepository
    IEventSourceAdapter <|.. SimulatorAdapter
    IInterventionRepository <|.. SqliteInterventionRepository
    IEscapeCheckRepository <|.. SqliteEscapeCheckRepository
    note for SqliteEscapeCheckRepository "Cevap + olay degisikligi tek transaction"

    class CsvImport {
        <<dosya okuyucu>>
        +parseImport() ImportData
        +readImportFolder() ImportData
    }
    class CsvImporter {
        +importIntoDatabase() ImportSummary
    }
    note for CsvImporter "Tek dis transaction; ic depolar SAVEPOINT acar"
    CsvImporter ..> CsvImport
    class ActivityRules {
        +matchWindow() kural
    }
    class ActivityRecorder {
        +observe(WindowSample) olaylar
        +stop()
    }
    class ActivityLog {
        +parseActivityLog()
        +convertActivityLog() ImportData
        +readActivityFolder() ImportData
    }
    note for ActivityRecorder "Ham baslik yalnizca eslemede; kurala uymayan DIGER"
    ActivityRecorder ..> ActivityRules
    ActivityLog ..> CsvImport : ayni ImportData
    class AgentTray {
        <<Qt tepsi uygulamasi>>
    }
    class WindowsProbe {
        <<Windows API>>
        +sampleForegroundWindow()
    }
    AgentTray *-- ActivityRecorder
    AgentTray ..> WindowsProbe
    CsvImporter ..> SqliteTransaction
    CsvImporter ..> SqliteStructureRepository
    CsvImporter ..> SqliteTaskAttemptRepository
    SqliteTaskAttemptRepository ..> SqliteTransaction
    SqliteAssumptionsRepository ..> SqliteTransaction
    SqliteStatement ..> SqliteDatabase

    class MainWindow {
        <<Qt QMainWindow>>
        -views_ IDashboardView listesi
        +refresh()
    }
    note for MainWindow "Yerlestirir, veriyi dagitir, sinyalleri yonetir (Tampon 16)"
    class IDashboardView {
        <<interface>>
        +showData(DashboardData)*
    }
    note for IDashboardView "Cok bicimlilik: refresh() listeyi dolasip hepsine ayni veriyi verir"
    IDashboardView <|.. SummaryCards
    IDashboardView <|.. PriorityTable
    IDashboardView <|.. IssuesTab
    IDashboardView <|.. NetBenefitTab
    IDashboardView <|.. RootCauseTab
    IDashboardView <|.. ImpactTab
    IDashboardView <|.. EscapeTab
    IDashboardView <|.. PlacesTab
    note for PlacesTab "Nerede kaybediliyor: modul x ekran; kisi yok"
    class PriorityTable {
        <<Qt QGroupBox>>
        +rootCauseChanged(issueId, cause) sinyal
    }
    class EscapeTab {
        +pendingCountChanged(int) sinyal
    }
    class AssumptionsPanel {
        <<Qt QGroupBox>>
        +loadFromStore()
        +saved(changes, hadPrevious) sinyal
    }
    note for AssumptionsPanel "Observer: parca MainWindowu bilmez, sinyal yollar"
    MainWindow o-- IDashboardView
    MainWindow *-- AssumptionsPanel
    MainWindow ..> DashboardService
    MainWindow ..> IIssueRepository : kok neden kaydi
    AssumptionsPanel ..> IAssumptionsRepository
    AssumptionsPanel ..> IStructureRepository : yatirim, yillik islem sayisi
    EscapeTab ..> EscapeCheckService : yalnızca toplu özet
    class EmployeeEscapeDialog {
        <<Qt QDialog>>
    }
    EmployeeEscapeDialog ..> EscapeCheckService : yalnızca kendi soruları
    MainWindow ..> EmployeeEscapeDialog

    class ChartWidget {
        <<abstract, QWidget>>
        +setTitle()
        #hasData()* bool
        #paintChart()*
        #tooltipAt()* QString
    }
    note for ChartWidget "Template Method: akis tabanda, cizim alt sinifta"
    ChartWidget <|-- RankedBarChart
    ChartWidget <|-- DivergingRangeChart
    ChartWidget <|-- WeeklyTrendChart
    RootCauseTab *-- RankedBarChart
    NetBenefitTab *-- DivergingRangeChart
    ImpactTab *-- WeeklyTrendChart
```

`DemoScenario` (fonksiyonlar: `seedDemoScenario`, `openOrCreateDemo`, `recreateDemo`) simülatörü ve depoları kullanarak
demo veritabanını kurar. Tampon 8'de şüphe tespiti kuralını yeniden yazmamak için `EscapeCheckService`'i kullanır:
altyapının application'a bağlandığı tek, bilinçli yer (DemoScenario bir kompozisyon yardımcısıdır). `DatabaseError` altyapı katmanının istisna sınıfıdır.

## 4. Proje özetindeki diyagramdan farklar

| Özetteki | Koddaki | Gerekçe |
|---|---|---|
| Tek `IRepository` | Varlık başına arayüz: `ITaskAttemptRepository`, `IIssueRepository`, `IAssumptionsRepository`, `ITaskBaselineRepository` ve ağaç için tek `IStructureRepository` | Her varlığın sorguları farklı; tek genel arayüz ya çok genel kalır ya şişer. Özet bunu öngörüyordu (Bölüm 6 notu). Kurum/uygulama/modül aynı biçimde sorgulandığı için tek arayüzde. |
| `IBaselineCalculator` ← Manual, Median | Ayrıca `FallbackBaselineCalculator` | Onaylanan seçim kuralı ("manuel varsa o, yoksa medyan") adı olan, ayrı test edilen bir sınıfta. |
| `ICostCalculator` ← `TimeBasedCostCalculator` | Aynı | Tek uygulama, ama maliyet yöntemi değişebileceği için arayüz korundu. |
| — | `DashboardService` | Panelin rakamları Qt'siz hesaplansın ve test edilsin; panel, konsol demosu ve testler aynı kaynağı kullansın. |
| — | `TaskBaseline` sınıfı + `TaskAttempt`'in olaylara **sahip** olması | Beklenen süre saklanan bir varlık; olayların tek sahibi deneme (RAII). |
| `ScenarioAnalyzer ..> AnalyticsService` | Aynı; ayrıca `DashboardService` onu kullanır | Beklenen senaryonun raporu dışarıdan verilir, yalnızca kötümser ve iyimser yeniden hesaplanır. |
| `ImpactReportService ..> IRepository` | Aynı amaç; `AnalyticsService` + `IInterventionRepository` kullanır | Önce/sonra pencerelerini aynı kayıp kurallarıyla hesaplamak için analiz servisini yeniden kullanır. |
| `AlertService` | Henüz yok | Kullanılmayan sınıf önceden yazılmadı. |
| `CsvAdapter` | `CsvImport` + `CsvImporter` (Tampon 17) ve ajan zinciri (Tampon 18) | Dış veri, okunan kayıtların doğrudan yeni bir kuruma yazılmasıyla gelir (ya hepsi ya hiçbiri); `IEventSourceAdapter` simülatör için kaldı. |
| Kapsam dışı: "çalışanın bilgisayarındaki uygulama kullanımını izleme" | **Ölçüm ajanı** (`ActivityRules`, `ActivityRecorder`, `ActivityLog`, `agent/AgentTray`, `agent/WindowsProbe`) | Kullanıcının kararıyla (23.11.2026) eklendi: AppPulse'un her sisteme bağlanıp süreyi ölçebilmesi için. KVKK korumaları: yalnızca kurallardaki programlar, başlık saklanmaz, rastgele anonim kod, aydınlatma ve onay, yönetici kişi göremez (`docs/AJAN.md`). |
| `Intervention` | Var (Tampon) | Uygulanan iyileştirme kaydı; önce/sonra karşılaştırmasının dayanağı. |
