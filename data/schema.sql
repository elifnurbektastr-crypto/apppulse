-- AppPulse veritabanı şeması (SQLite)
-- Türetilen değerler (kayıp süre, TL etkisi, net fayda, geri ödeme, senaryolar)
-- burada SAKLANMAZ; AnalyticsService hesaplar.

PRAGMA foreign_keys = ON;

-- simulated (Tampon 21c): Veri simülasyon mu? (demo, SIMULE_VERI.txt işaretli klasör). Panel "SİMÜLE VERİ"
-- etiketini kayıtlı bir veriye geri dönüldüğünde de doğru göstersin diye kurumla birlikte saklanır.
-- (Yorum tablo tanımının DIŞINDA: SQLite sütun silerken tanımdaki yorumu ayrıştıramıyor.)
CREATE TABLE organization (
    id        INTEGER PRIMARY KEY,
    name      TEXT NOT NULL UNIQUE,
    simulated INTEGER NOT NULL DEFAULT 0 CHECK (simulated IN (0, 1))
);

-- investment_cost: yazılıma yapılan tek seferlik yatırım (TL). İsteğe bağlı;
-- doluysa raporda "yatırım sızıntısı" (yıllık kayıp / yatırım) gösterilir.
CREATE TABLE application (
    id              INTEGER PRIMARY KEY,
    organization_id INTEGER NOT NULL REFERENCES organization(id),
    name            TEXT NOT NULL,
    investment_cost REAL CHECK (investment_cost IS NULL OR investment_cost >= 0),
    UNIQUE (organization_id, name)
);

CREATE TABLE module (
    id             INTEGER PRIMARY KEY,
    application_id INTEGER NOT NULL REFERENCES application(id),
    name           TEXT NOT NULL,
    -- Tampon 14b: yılda yapılan iş sayısı (isteğe bağlı; yıllıklandırmada veriden önce gelir).
    annual_attempt_volume REAL CHECK (annual_attempt_volume IS NULL OR annual_attempt_volume > 0),
    UNIQUE (application_id, name)
);

-- Bir iş denemesi: friction, workaround ve sonucu birbirine bağlar.
-- task_type: iş türü (örn. 'stok_guncelleme'); beklenen süre bu düzeyde tutulur.
-- user_code: kuruma özel tuzla üretilmiş hash (KVKK; kişi adı tutulmaz).
-- Zamanlar ISO 8601 metin (örn. 2026-11-18T09:30:00).
CREATE TABLE task_attempt (
    id         INTEGER PRIMARY KEY,
    module_id  INTEGER NOT NULL REFERENCES module(id),
    task_type  TEXT NOT NULL,
    user_code  TEXT NOT NULL,
    started_at TEXT NOT NULL,
    ended_at   TEXT,
    outcome    TEXT NOT NULL CHECK (outcome IN
                   ('SISTEMDE_TAMAMLANDI', 'BASKA_YOLDA_TAMAMLANDI', 'TERK')),
    -- Tampon 12: İş büyüklüğü (ör. kalem sayısı), isteğe bağlı. Doluysa beklenen süre
    -- büyüklüğe göre gruplanır (docs/VARSAYIMLAR.md Bölüm 2).
    work_units INTEGER CHECK (work_units IS NULL OR work_units > 0),
    CHECK (ended_at IS NULL OR ended_at >= started_at)
);

-- Beklenen süre (baseline), modül + iş türü düzeyinde.
-- method: MANUEL (yönetici girer) veya MEDYAN (hatasız, sistemde tamamlanan
-- denemelerin medyanından hesaplanır; aykırı değerler hariç).
CREATE TABLE task_baseline (
    module_id        INTEGER NOT NULL REFERENCES module(id),
    task_type        TEXT NOT NULL,
    expected_minutes REAL NOT NULL CHECK (expected_minutes > 0),
    method           TEXT NOT NULL CHECK (method IN ('MANUEL', 'MEDYAN')),
    PRIMARY KEY (module_id, task_type)
);

-- root_cause: sorunun kök nedeni; önerilen aksiyon buna göre değişir.
-- remediable_ratio: beklenen giderilebilir oran; low/high duyarlılık analizi
-- (kötümser/iyimser senaryo) için aralığı belirler.
CREATE TABLE issue (
    id                   INTEGER PRIMARY KEY,
    module_id            INTEGER NOT NULL REFERENCES module(id),
    title                TEXT NOT NULL,
    category             TEXT NOT NULL,
    root_cause           TEXT NOT NULL DEFAULT 'TEKNIK_HATA' CHECK (root_cause IN
                             ('TEKNIK_HATA', 'KULLANIM_ZORLUGU',
                              'EGITIM_EKSIGI', 'SUREC_UYUMSUZLUGU')),
    solution_cost        REAL NOT NULL DEFAULT 0 CHECK (solution_cost >= 0),
    remediable_ratio     REAL NOT NULL DEFAULT 0.5
                         CHECK (remediable_ratio BETWEEN 0 AND 1),
    remediable_ratio_low  REAL NOT NULL DEFAULT 0.3
                         CHECK (remediable_ratio_low BETWEEN 0 AND 1),
    remediable_ratio_high REAL NOT NULL DEFAULT 0.7
                         CHECK (remediable_ratio_high BETWEEN 0 AND 1),
    status               TEXT NOT NULL DEFAULT 'ACIK'
                         CHECK (status IN ('ACIK', 'INCELENIYOR', 'COZULDU')),
    CHECK (remediable_ratio_low <= remediable_ratio
           AND remediable_ratio <= remediable_ratio_high)
);

-- Tek tablo kalıtımı: FRICTION ve WORKAROUND olayları aynı tabloda.
-- CHECK kısıtı, türe ait olmayan sütunların boş kalmasını zorunlu kılar.
CREATE TABLE usage_event (
    id              INTEGER PRIMARY KEY,
    task_attempt_id INTEGER NOT NULL REFERENCES task_attempt(id),
    issue_id        INTEGER REFERENCES issue(id),
    event_type      TEXT NOT NULL CHECK (event_type IN ('FRICTION', 'WORKAROUND')),
    occurred_at     TEXT NOT NULL,
    data_source     TEXT NOT NULL CHECK (data_source IN
                        ('OTOMATIK', 'CALISAN_BILDIRIMI',
                         'YONETICI_TAHMINI', 'DOGRULANMIS', 'SUPHELI_KACIS')),
    -- FRICTION alanları
    friction_kind   TEXT CHECK (friction_kind IN
                        ('HATA', 'YAVASLIK', 'TEKRAR', 'TERK')),
    severity        INTEGER CHECK (severity BETWEEN 1 AND 3),
    retry_count     INTEGER CHECK (retry_count >= 0),
    -- WORKAROUND alanları
    alt_tool        TEXT,
    minutes_spent   REAL CHECK (minutes_spent >= 0),
    CHECK (
        (event_type = 'FRICTION'
            AND friction_kind IS NOT NULL
            AND alt_tool IS NULL
            AND minutes_spent IS NULL)
        OR
        (event_type = 'WORKAROUND'
            AND alt_tool IS NOT NULL
            AND minutes_spent IS NOT NULL
            AND friction_kind IS NULL
            AND severity IS NULL
            AND retry_count IS NULL)
    )
);

-- Bir sorunun düzeltilme kaydı; önce/sonra karşılaştırması applied_at'ten türetilir.
CREATE TABLE intervention (
    id         INTEGER PRIMARY KEY,
    issue_id   INTEGER NOT NULL REFERENCES issue(id),
    applied_at TEXT NOT NULL,
    note       TEXT
);

-- Ayarlanabilir varsayımlar (bilimsel sabit değil, yönetici değiştirebilir).
-- minutes_per_retry: baseline yokken kayıp süre tahmini için yedek değer.
-- slowness_threshold: gerçek süre, beklenen sürenin bu katını aşarsa deneme
--                     "yavaş" sayılır (1,33 ≈ beklenenden 1/3 daha yavaş).
-- confidence_delta: duyarlılık analizinde güven katsayısına eklenen/çıkarılan pay.
-- outlier_max_minutes: bundan uzun süren denemeler hesaba katılmaz.
CREATE TABLE assumption (
    organization_id     INTEGER PRIMARY KEY REFERENCES organization(id),
    hourly_cost         REAL NOT NULL CHECK (hourly_cost >= 0),
    minutes_per_retry   REAL NOT NULL DEFAULT 5 CHECK (minutes_per_retry >= 0),
    slowness_threshold  REAL NOT NULL DEFAULT 1.33 CHECK (slowness_threshold >= 1),
    confidence_delta    REAL NOT NULL DEFAULT 0.1
                        CHECK (confidence_delta BETWEEN 0 AND 0.5),
    outlier_max_minutes REAL NOT NULL DEFAULT 480 CHECK (outlier_max_minutes > 0)
);

CREATE TABLE confidence_weight (
    organization_id INTEGER NOT NULL REFERENCES organization(id),
    data_source     TEXT NOT NULL CHECK (data_source IN
                        ('OTOMATIK', 'CALISAN_BILDIRIMI',
                         'YONETICI_TAHMINI', 'DOGRULANMIS', 'SUPHELI_KACIS')),
    weight          REAL NOT NULL CHECK (weight BETWEEN 0 AND 1),
    PRIMARY KEY (organization_id, data_source)
);

-- Tampon 8: "Bu işi başka yolla mı yaptın?" sorusunun cevabı. Deneme başına en fazla
-- bir cevap (PRIMARY KEY): aynı deneme tekrar sorulmaz. Cevabın etkisi usage_event'te
-- (EVET: şüpheli olay CALISAN_BILDIRIMI olur; HAYIR: şüpheli olay silinir); bu tablo
-- kimin ne zaman cevapladığının izini tutar.
CREATE TABLE escape_check (
    task_attempt_id INTEGER PRIMARY KEY REFERENCES task_attempt(id),
    answer          TEXT NOT NULL CHECK (answer IN ('EVET', 'HAYIR')),
    answered_at     TEXT NOT NULL
);

CREATE INDEX idx_usage_event_attempt  ON usage_event (task_attempt_id);
CREATE INDEX idx_usage_event_time     ON usage_event (occurred_at);
CREATE INDEX idx_usage_event_issue    ON usage_event (issue_id);
CREATE INDEX idx_task_attempt_module  ON task_attempt (module_id, task_type, started_at);

-- Şema sürümü (SQLite'ın dosya başlığındaki tamsayı). Uygulama açarken karşılaştırır:
-- eski bir dosya sessizce yanlış çalışmasın, açık bir mesajla reddedilsin.
-- 2: Tampon 8 (SUPHELI_KACIS kaynağı ve escape_check tablosu).
-- 3: Tampon 12 (task_attempt.work_units, iş büyüklüğü).
-- 4: Tampon 14b (module.annual_attempt_volume, yıllık işlem sayısı).
PRAGMA user_version = 5;
