-- =============================================================================
-- AppPulse - ELLE TEST: cevabı önceden bilinen küçük veri seti
-- =============================================================================
-- Ne yapar? Demo veritabanına "Test" adlı yeni bir modül ve 10 deneme ekler.
-- Gerçek kaybı biz biliyoruz; panelin aynı sonucu bulup bulmadığına bakarız.
--
-- Nasıl kullanılır?
--   1. Paneli bir kez açıp kapat (apppulse_demo.db oluşsun):
--        build\src\ui\Debug\apppulse_demo.db
--   2. Dosyanın yedeğini al (kopyala).
--   3. DB Browser for SQLite ile aç -> "Execute SQL" sekmesi -> bu dosyayı yapıştır
--      -> çalıştır -> "Write Changes" (Ctrl+S).
--   4. Paneli yeniden aç, modül filtresinden "Test"i seç.
--
-- ELLE HESAP (A bölümü):
--   Beklenen süre MANUEL 10 dk. Yavaşlık eşiği 10 × 1,33 = 13,3 dk.
--   6 deneme 10 dk (hatasız)  -> yavaş değil, kayıp 0
--   4 deneme 25 dk (hata var) -> her biri 25 - 10 = 15 dk kayıp -> 60 dk
--   TL (dönem)  = 1 saat × 300 TL × 0,9 (OTOMATIK güven) = 270 TL
--   Yıllık      = 270 × 365 / 30 = 3.285 TL
--   Net fayda   = 3.285 × 0,5 - 1.000 = 642,50 TL
--   Geri ödeme  = 1.000 / (3.285 × 0,5 / 12) ≈ 7,3 ay
-- =============================================================================

BEGIN;

INSERT INTO module (id, application_id, name) VALUES (900, 1, 'Test');
INSERT INTO task_baseline (module_id, task_type, expected_minutes, method)
VALUES (900, 'deneme_isi', 10, 'MANUEL');

INSERT INTO issue (id, module_id, title, category, root_cause, solution_cost,
                   remediable_ratio, remediable_ratio_low, remediable_ratio_high, status)
VALUES (900, 900, 'Test sorunu A', 'hata', 'TEKNIK_HATA', 1000, 0.5, 0.3, 0.7, 'ACIK');

-- 6 hatasız deneme, 10'ar dakika
INSERT INTO task_attempt (id, module_id, task_type, user_code, started_at, ended_at, outcome) VALUES
 (90001, 900, 'deneme_isi', 'elle-u1', '2026-11-03T09:00:00', '2026-11-03T09:10:00', 'SISTEMDE_TAMAMLANDI'),
 (90002, 900, 'deneme_isi', 'elle-u2', '2026-11-05T09:00:00', '2026-11-05T09:10:00', 'SISTEMDE_TAMAMLANDI'),
 (90003, 900, 'deneme_isi', 'elle-u3', '2026-11-10T09:00:00', '2026-11-10T09:10:00', 'SISTEMDE_TAMAMLANDI'),
 (90004, 900, 'deneme_isi', 'elle-u1', '2026-11-12T09:00:00', '2026-11-12T09:10:00', 'SISTEMDE_TAMAMLANDI'),
 (90005, 900, 'deneme_isi', 'elle-u2', '2026-11-17T09:00:00', '2026-11-17T09:10:00', 'SISTEMDE_TAMAMLANDI'),
 (90006, 900, 'deneme_isi', 'elle-u3', '2026-11-19T09:00:00', '2026-11-19T09:10:00', 'SISTEMDE_TAMAMLANDI');

-- 4 hatalı deneme, 25'er dakika
INSERT INTO task_attempt (id, module_id, task_type, user_code, started_at, ended_at, outcome) VALUES
 (90007, 900, 'deneme_isi', 'elle-u1', '2026-11-04T14:00:00', '2026-11-04T14:25:00', 'SISTEMDE_TAMAMLANDI'),
 (90008, 900, 'deneme_isi', 'elle-u2', '2026-11-11T14:00:00', '2026-11-11T14:25:00', 'SISTEMDE_TAMAMLANDI'),
 (90009, 900, 'deneme_isi', 'elle-u3', '2026-11-18T14:00:00', '2026-11-18T14:25:00', 'SISTEMDE_TAMAMLANDI'),
 (90010, 900, 'deneme_isi', 'elle-u1', '2026-11-25T14:00:00', '2026-11-25T14:25:00', 'SISTEMDE_TAMAMLANDI');

INSERT INTO usage_event (task_attempt_id, issue_id, event_type, occurred_at, data_source,
                         friction_kind, severity, retry_count) VALUES
 (90007, 900, 'FRICTION', '2026-11-04T14:05:00', 'OTOMATIK', 'HATA', 2, 1),
 (90008, 900, 'FRICTION', '2026-11-11T14:05:00', 'OTOMATIK', 'HATA', 2, 1),
 (90009, 900, 'FRICTION', '2026-11-18T14:05:00', 'OTOMATIK', 'HATA', 2, 1),
 (90010, 900, 'FRICTION', '2026-11-25T14:05:00', 'OTOMATIK', 'HATA', 2, 1);

-- -----------------------------------------------------------------------------
-- B BÖLÜMÜ (isteğe bağlı) - S2'yi kendi gözünle gör
-- -----------------------------------------------------------------------------
-- A'yı çalıştırıp sonucu not ettikten sonra aşağıdaki yorum işaretlerini (--)
-- kaldırıp yalnızca bu bölümü çalıştır. Etkisiz bir "Uyarı penceresi" sorunu,
-- aynı 4 hatalı denemede birer olay daha üretiyor; süreler DEĞİŞMİYOR.
-- Gerçek: B'nin kaybı 0. Ama bu veride A ile B HEP birlikte görülüyor: Hiçbirinin
-- tek başına etkisi ölçülemez, hangisinin suçlu olduğunu hiçbir yöntem ayıramaz.
-- AppPulse (S2 düzeltmesinden sonra) bu durumda 60 dk'yı ikiye böler:
--   A: 30 dk -> 1.642,50 TL/yıl,  B: 30 dk -> 1.642,50 TL/yıl
-- B'nin çözümü ucuz (500 TL) olduğu için B "ÖNERİLİR (?)" (net +321,25 TL), A
-- "önerilmez (?)" (net -178,75 TL) görünür; iki satırda da "Kayıp ayrıştırılamadı
-- (birlikte görülüyor)" uyarısı ve karşılaştırmalı kontrolde "Belirsiz" çıkar.
-- B'nin tek başına görüldüğü en az 5 deneme eklenseydi kayıp A'ya giderdi.
-- Not: 10 denemede karşılaştırmalı kontrol "Yetersiz veri" der; bu beklenen davranış.
--
-- INSERT INTO issue (id, module_id, title, category, root_cause, solution_cost,
--                    remediable_ratio, remediable_ratio_low, remediable_ratio_high, status)
-- VALUES (901, 900, 'Test sorunu B (etkisiz)', 'arayuz', 'KULLANIM_ZORLUGU', 500, 0.5, 0.3, 0.7, 'ACIK');
-- INSERT INTO usage_event (task_attempt_id, issue_id, event_type, occurred_at, data_source,
--                          friction_kind, severity, retry_count) VALUES
--  (90007, 901, 'FRICTION', '2026-11-04T14:06:00', 'OTOMATIK', 'YAVASLIK', 1, 0),
--  (90008, 901, 'FRICTION', '2026-11-11T14:06:00', 'OTOMATIK', 'YAVASLIK', 1, 0),
--  (90009, 901, 'FRICTION', '2026-11-18T14:06:00', 'OTOMATIK', 'YAVASLIK', 1, 0),
--  (90010, 901, 'FRICTION', '2026-11-25T14:06:00', 'OTOMATIK', 'YAVASLIK', 1, 0);

COMMIT;
