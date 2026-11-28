# =============================================================================
# application - iş hesaplamaları (baseline, kayıp süre, ileride maliyet ve öncelik)
# =============================================================================
# BAĞIMLILIK KURALI: application yalnızca domain'e bağlıdır. Bu klasördeki
# hiçbir dosya "infrastructure/..." ya da Qt başlığı içermez. Veriye domain'deki
# repository ARAYÜZLERİ üzerinden ulaşılır; testlerde bunların yerine bellekte
# çalışan sahte (fake) sınıflar verilir.

target_sources(apppulse_application PRIVATE
    Statistics.h
    Statistics.cpp
    AttemptRules.h
    AttemptRules.cpp
    IBaselineCalculator.h
    ManualBaselineCalculator.h
    ManualBaselineCalculator.cpp
    MedianBaselineCalculator.h
    MedianBaselineCalculator.cpp
    FallbackBaselineCalculator.h
    FallbackBaselineCalculator.cpp
    LossCalculator.h
    LossCalculator.cpp
    ICostCalculator.h
    TimeBasedCostCalculator.h
    TimeBasedCostCalculator.cpp
    IssueEffects.h
    IssueEffects.cpp
    AnalysisPeriod.h
    AnalysisPeriod.cpp
    LossAllocation.h
    LossAllocation.cpp
    AnnualVolume.h
    AnnualVolume.cpp
    ModuleLossReport.h
    AnalyticsService.h
    AnalyticsService.cpp
    IPrioritizationStrategy.h
    NetBenefitStrategy.h
    NetBenefitStrategy.cpp
    ImprovementPlanner.h
    ImprovementPlanner.cpp
    DashboardService.h
    BudgetPlanner.h
    BudgetPlanner.cpp
    DashboardService.cpp
    RootCauseAdvisor.h
    RootCauseAdvisor.cpp
    FixRecording.h
    FixRecording.cpp
    IssueClassification.h
    IssueClassification.cpp
    ScenarioAnalyzer.h
    ScenarioAnalyzer.cpp
    Payback.h
    Payback.cpp
    InvestmentLeakage.h
    InvestmentLeakage.cpp
    ImpactReportService.h
    ImpactReportService.cpp
    ChartScale.h
    ChartScale.cpp
    DisplayNames.h
    DisplayNames.cpp
    CsvReport.h
    CsvReport.cpp
    EscapeCheckService.h
    EscapeCheckService.cpp
    ComparativeCheck.h
    ComparativeCheck.cpp
    AssumptionChanges.h
    AssumptionChanges.cpp
    SizeBands.h
    SizeBands.cpp
)
