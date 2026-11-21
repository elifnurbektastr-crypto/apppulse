#pragma once
// -----------------------------------------------------------------------------
// SqliteTransaction - "ya hepsi ya hiçbiri" işlem bloğunun RAII sarmalayıcısı
// -----------------------------------------------------------------------------
// Kullanım:
//     {
//         SqliteTransaction tx(db);   // BEGIN
//         ... birkaç INSERT ...        // biri istisna fırlatırsa...
//         tx.commit();                 // COMMIT (buraya ulaşılırsa)
//     }                                // ...commit olmadıysa yıkıcı ROLLBACK yapar
//
// Neden RAII? Elle yazılan "try { ... COMMIT } catch { ROLLBACK; throw; }"
// kalıbı her yerde tekrarlanırdı ve bir yerde unutulması, yarım kalmış bir
// işlemin açık kalması demekti. Burada geri alma OTOMATİK: commit() çağrılmadan
// kapsamdan çıkılırsa (istisna ya da erken return) işlem geri alınır.
//
// Sınırlama: SQLite iç içe BEGIN desteklemez. Bir transaction açıkken ikincisini
// açmak DatabaseError verir. Repository'lerde her kayıt işlemi tek bir
// transaction olduğundan şimdilik yeterli.

namespace apppulse::infrastructure {

class SqliteDatabase;

class SqliteTransaction {
public:
    explicit SqliteTransaction(SqliteDatabase& database);   // BEGIN

    // commit() çağrılmadıysa ROLLBACK. Yıkıcı ASLA istisna fırlatmaz:
    // Zaten bir istisna yüzünden çalışıyor olabilir; ikinci bir istisna
    // programı anında sonlandırır (std::terminate).
    ~SqliteTransaction();

    // Kopyalama ve taşıma yasak: Bir işlem bloğu tek bir kapsama aittir.
    // (Taşınabilseydi "işlemi kim geri alacak?" sorusu belirsizleşirdi.)
    SqliteTransaction(const SqliteTransaction&) = delete;
    SqliteTransaction& operator=(const SqliteTransaction&) = delete;
    SqliteTransaction(SqliteTransaction&&) = delete;
    SqliteTransaction& operator=(SqliteTransaction&&) = delete;

    // Değişiklikleri kalıcı yapar. İkinci kez çağrılırsa DatabaseError.
    void commit();

private:
    // Referans üye: Transaction veritabanına SAHİP DEĞİL, sadece onu kullanır.
    // Veritabanı nesnesi transaction'dan uzun yaşamalı (her zaman öyle: tx
    // kısa ömürlü bir yerel değişkendir).
    SqliteDatabase& database_;
    bool finished_ = false;
};

} // namespace apppulse::infrastructure
