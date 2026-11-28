# AppPulse

**A decision support system that measures productivity loss in enterprise software in money terms and ranks fixes by net benefit.**

[![CI](https://github.com/elifnurbektastr-crypto/apppulse/actions/workflows/ci.yml/badge.svg)](https://github.com/elifnurbektastr-crypto/apppulse/actions/workflows/ci.yml) [![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

C++17 · Qt 6 · SQLite · CMake · 491 automated tests · Windows

**Download:** [portable Windows package (zip)](https://github.com/elifnurbektastr-crypto/apppulse/releases/latest): unzip and run `apppulse_ui.exe`.

[Türkçe README](README.md)

## The problem

A company spends a lot of money on an ERP or CRM system, and the system does not pay off. Employees find it slow and
error-prone and go back to doing the work in Excel; management says "we paid for it, so it will be used". Both sides
may be right, but nobody has numbers: Which screen wastes how much time, what does that cost per year, and which fix
pays for itself fastest?

AppPulse answers these questions with numbers:

- It calculates how many **hours and how much money** each issue costs the company per year.
- It makes visible the tasks where employees **abandon the system** for another tool (workarounds).
- It ranks fixes by cost, effect and uncertainty, and for a given budget it picks the **best combination of fixes**.
- It is not tied to any particular software: data comes from a small measurement agent, a CSV file or a simulator.

> **The demo data is simulated** and does not belong to a real company. It is clearly labelled in the dashboard, in the
> report and in the console output.

The source language of the code comments and documentation is Turkish; class and function names are in English. The
dashboard can be switched to English under **Settings**. Company, module and issue names in the demo data are data and
stay in Turkish.

## Screenshots

![Overview](docs/gorseller/overview_en.png)

| Decisions: priority list | Budget plan |
|---|---|
| ![Decisions](docs/gorseller/decisions_en.png) | ![Budget plan](docs/gorseller/budget_en.png) |

## Features

| Area | What it does |
|---|---|
| Loss calculation | Expected duration per task (by task size), lost time and its cost. When several issues occur in the same attempt, the loss is split by each issue's effect when seen alone. The annual estimate is based on task volume. |
| Root cause | Technical error, usability, missing training, process mismatch. The recommended action and the owner depend on the root cause. |
| Uncertainty | Pessimistic, expected and optimistic scenarios; a robustness label for each decision; payback period; how many observations a decision rests on. |
| Decision support | Priority list, budget planner (best combination of fixes that fits a budget), "How was this calculated?" breakdown, fix tracking with realised savings compared to the estimate. |
| Investment leakage | Annual loss as a share of the software investment, and how much each module contributes. |
| Workaround detection | Tasks abandoned after an error are flagged as "suspected workarounds" and the employee is asked. Unconfirmed suspicions count with low confidence. Managers never see identities. |
| Data sources | Measurement agent (anonymous, built with Turkish data protection law, KVKK, in mind), CSV import, simulator. The data source and analysis period are chosen in the dashboard. |
| Reporting | Manager report (PDF), priority list export as Excel-compatible CSV. |
| User interface | Sidebar navigation, overview cards, charts. Light and dark theme, accent colour, font size, currency symbol. Solution cost and fixable ratio can be edited in the table. |
| Languages | Turkish (source) and English. Experimental: German, French, Spanish, Italian, Portuguese, Russian, Arabic (right to left), Chinese and Japanese. Number and date formats follow the language. |
| Validation | The method is tested against 5 scenarios with known true loss ([`docs/DOGRULAMA.md`](docs/DOGRULAMA.md)); for 5 company scenarios the correct decision is written down before the data is generated and checked by an automated test ([`docs/TEST_RAPORU.md`](docs/TEST_RAPORU.md)); an acceptance test checks every figure to the cent. |

491 unit and integration tests, all passing. The build has no warnings at `/W4`. All calculations are tested without
Qt and without a database, using fake repositories.

**Main messages of the demo:**
1. **The most expensive issue is not the highest priority.** "Stok kaydında zaman aşımı" (stock entry timeout) has the
   highest annual loss (about 88,400 TL) but ranks 3rd because its fix is expensive; the cheap and effective fix for
   "Fatura ekranı karmaşık" (complex invoice screen) ranks 1st.
2. **Not every slowdown means "fix the code".** 56% of the classified loss is not technical: it comes from usability,
   training and process; the recommendation and the owner change with the root cause.
3. **Fixing the most expensive issue is the riskiest investment.** The two cheap fixes are profitable in every scenario
   ("Robust"); the 40,000 TL fix for the most expensive issue loses money in the pessimistic scenario ("Depends on
   assumptions": −8,990 to 39,409 TL).
4. **Not profitable in the first year does not mean it never pays back.** The cheap fixes pay for themselves in
   1.5 to 1.8 months; the approval flow fix that looks unprofitable pays back in about 34 months (pessimistic 64.5).
5. **About 13.6% of the investment is wasted every year.** Annual loss of 339,338 TL against an ERP investment of
   2,500,000 TL (scenario range 11.9% to 15.2%).
6. **Estimated savings are not realised savings.** For the barcode bug fixed on 9 November, the annual loss dropped from
   75,255 TL to 37,797 TL: realised savings of 37,458 TL, about 71% of the estimate (52,679 TL).
7. **The system cannot see workarounds, so it asks.** Tasks abandoned after an error are flagged as suspected
   workarounds and the employee is asked "Did you do this task another way?". An unconfirmed suspicion counts with
   low confidence (0.30); "yes" turns it into an employee report (0.60), "no" removes it. 3 suspicions are pending
   in the demo.

---

## Setup

### Requirements

| Tool | Note |
|---|---|
| Visual Studio 2022 | "Desktop development with C++" workload (MSVC compiler) |
| CMake ≥ 3.20 | `winget install Kitware.CMake` |
| Git | |
| Qt 6 (optional) | Only for the dashboard. Without Qt the dashboard is skipped; the core, the tests and the console demo still build. |

GoogleTest and SQLite are **not installed separately**: CMake downloads fixed versions on the first configure (the
SQLite download is verified with SHA256).

**Installing Qt** (no account needed, requires Python):

```
python -m pip install aqtinstall
python -m aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O C:\Qt
```

Install Qt to a path without non-ASCII characters (e.g. `C:\Qt`). If you installed it elsewhere, pass
`-DAPPPULSE_QT_DIR=<path>/6.8.3/msvc2022_64` when configuring.

### Build and test

In the project folder:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## Portable package

A zip that needs no installation is produced; it runs on a Windows PC without Visual Studio or Qt:

```
cmake --build build --config Release --target apppulse_ui
cpack --config build/CPackConfig.cmake -C Release      -> build/AppPulse-0.1.0-win64.zip
```

Unzip it into a **writable** folder (Documents, Desktop; not "Program Files"): the database is created next to the
program.

## Running

| Program | Command | What it does |
|---|---|---|
| **Dashboard** | `build\src\ui\Debug\apppulse_ui.exe` | Creates the demo data on first start (a few seconds), then uses the existing data. |
| **Console demo** | `build\src\demo\Debug\apppulse_demo.exe [database] [seed]` | Rebuilds the demo data and prints module reports and the company-wide priority list. Run `chcp 65001` first for Turkish characters. |
| **Validation experiment** | `build\src\validation\Debug\apppulse_validation.exe [seed]` | Generates 5 scenarios with known true loss and compares them with what AppPulse finds. |

Things to try in the dashboard:
- **Switch to English:** Settings → Language → English → Save and restart.
- **Load your own data:** File → Load data from CSV… (Ctrl+O) → select `data/import/ornek`. 900 attempts are added as a
  new organisation; the demo data is not touched. Format: [`docs/ICE_AKTARMA.md`](docs/ICE_AKTARMA.md).
- **Load agent data:** File → Load agent logs… (Ctrl+L) → `data/import/ajan_ornek` (logs of 3 anonymous employees,
  1,437 tasks). "Where is time lost?" shows where the loss occurs. Agent setup, rules and privacy:
  [`docs/AJAN.md`](docs/AJAN.md).
- **Acceptance test:** Load `data/import/kabul_testi` the same way. Every figure in the dashboard can be compared with
  [`BEKLENEN_SONUCLAR.md`](data/import/kabul_testi/BEKLENEN_SONUCLAR.md) (the same check runs automatically in
  `AcceptanceDataTest`).
- **Change assumptions:** Raise the hourly cost from 300 to 450 → an "Unsaved changes" warning appears → Save and
  recalculate → all amounts grow by 1.5× and the status bar says what changed.
- **Edit cost and ratio:** Double-click the solution cost or the fixable ratio of an issue in the priority list; the
  ranking is recalculated immediately.
- **Budget plan:** Enter a budget; the planner picks the combination of fixes with the highest total net benefit.
- **Record a fix:** Mark a fix as applied with a date; "Before / after" then compares realised and estimated savings.
- **Workaround confirmations:** File → Employee screen (simulation) → pick an anonymous code (e.g. `sim-u03`) → answer
  "Yes" (tool, minutes) or "No" → the dashboard recalculates.
- **Manager report:** File → Manager report (PDF)… (Ctrl+P).
- **CSV export:** File → Export priority list as CSV… (Ctrl+E).

---

## Architecture

```
apppulse/
├─ CMakeLists.txt
├─ data/schema.sql          SQLite schema (single source)
├─ data/import/             Sample, acceptance test, agent and scenario data (your own data goes here, not into git)
├─ docs/                    Assumptions, validation, test report, agent, import, class diagram
├─ packaging/               README and sample agent rules for the portable package
├─ src/
│  ├─ domain/               Plain C++: entities, events, enums, repository INTERFACES
│  ├─ application/          Calculations: expected duration, loss, cost, priority, scenarios, budget plan, dashboard data
│  ├─ infrastructure/       SQLite (RAII), repository implementations, CSV and agent import, simulator
│  ├─ ui/                   Qt Widgets dashboard: MainWindow + pages (IDashboardView), charts, PDF report
│  ├─ agent/                Measurement agent (Windows): tray application + window reading
│  ├─ demo/                 Console demo
│  └─ validation/           Validation experiment with known true loss
├─ tests/                   domain, application, infrastructure tests (GoogleTest)
├─ tools/                   Translation tools (ceviri.py) and company scenario generator
└─ translations/            Translation sources (kaynak/<lang>.json) and Qt .ts files
```

**Dependency rule** (inward only):

```
ui ──▶ application ──▶ domain ◀── infrastructure
                                  (implements the interfaces in domain)
```

- `domain` depends on nothing (no Qt, no SQLite).
- `application` sees only `domain` and reaches data through repository **interfaces**, so every calculation is
  tested with fake repositories and no database.
- `infrastructure` implements the domain interfaces (Dependency Inversion).
- `ui` contains no business rules. `MainWindow` lays out the parts, hands out the data and handles events; each part
  of the screen is its own class implementing `IDashboardView::showData`. Parts notify `MainWindow` through Qt
  signals (Observer).
- **The rule is enforced by the build:** `application` is a separate library and the SQLite and Qt include paths never
  reach it, so including `<sqlite3.h>` or `<QString>` there is a compile error. An inner layer including an
  `infrastructure/` or `ui/` header is caught by `tests/KatmanKurali.cmake` (at configure time and in every `ctest` run).
- Concrete classes are created and wired only in the `main.cpp` files (composition root).

**CMake targets:** `apppulse_domain` · `apppulse_application` · `apppulse_infrastructure` (static libraries) ·
`apppulse_ui` (Qt dashboard) · `apppulse_agent` (measurement agent) · `apppulse_demo` (console) · `apppulse_validation` · `apppulse_tests`

### Design patterns and OOP concepts: where and why?

| Concept | Where | Why |
|---|---|---|
| **Inheritance + polymorphism** | `UsageEvent` ← `FrictionEvent`, `WorkaroundEvent` | The two event types estimate lost time **differently** (`estimatedLostMinutes`). Inheritance is used only here. |
| **Strategy** | `IBaselineCalculator` (Manual / Median / Fallback), `ICostCalculator`, `IPrioritizationStrategy` | The method can change; new methods are added without changing the calling code. |
| **Repository + Dependency Inversion** | `domain/I*Repository.h` ← `infrastructure/Sqlite*Repository` | Business logic is independent of the database; tests use fake repositories. |
| **Adapter** | `IEventSourceAdapter` ← `SimulatorAdapter` | Every data source is converted to the same interface. |
| **RAII** | `SqliteDatabase` (Rule of Five), `SqliteStatement` (`unique_ptr` + custom deleter, Rule of Zero), `SqliteTransaction` (ROLLBACK unless committed) | Resources are always released, even when an exception is thrown. |
| **Smart pointers / single ownership** | `TaskAttempt` owns its events through `unique_ptr`; not copyable, movable | "Who deletes this?" is answered by the design. |
| **Custom exceptions** | `DomainError` (business rule), `DatabaseError` (infrastructure) | Upper layers can tell error kinds apart. |
| **Template Method** | `ChartWidget` ← `RankedBarChart`, `DivergingRangeChart`, `WeeklyTrendChart`, `AreaTrendChart`, `DonutChart` | Background, title, empty state and tooltip flow are written once in the base; each chart only draws itself. |
| **Composition root** | `src/ui/main.cpp`, `src/demo/main.cpp` | Concrete classes are wired in one place. |
| **Table lookup (deliberately NO inheritance)** | `RootCauseAdvisor` (root cause → action), `Enums.cpp` | No difference in behaviour, only in text and owner; no unnecessary pattern added. |

Every class starts with a note explaining why it is built this way and what the alternative was.

**Self-study:** The measurement agent was also run on the developer's own computer with real usage. What it captured well and where it fell short (in Turkish): [`docs/OZ_DENEME.md`](docs/OZ_DENEME.md).

---

## How the project started

The project grew out of a problem presented in an object-oriented programming course: employees refuse to use a
software system worth millions because it keeps failing, while the company insists it be used because of the
investment. AppPulse is not specific to that company; it is designed as a general product for different companies
and software.

**Development process:** An AI-assisted coding tool (Claude Code) was used during development. `CLAUDE.md` is that
tool's configuration file for the code map. Design decisions, assumptions, known limits and validation results are
documented with their reasons.

**About the translations:** All 406 interface strings are translated into 11 languages and placeholders are checked
automatically. Translations other than Turkish were prepared with AI assistance; languages other than English are
experimental and have not been reviewed by native speakers.

## License

MIT. See [`LICENSE`](LICENSE).
