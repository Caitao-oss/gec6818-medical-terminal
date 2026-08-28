#include "../myinclude/database.h"
#include "../myinclude/config.h"
#include "../myinclude/logger.h"
#include "sqlite3.h"

/*全局数据库连接：database_init() 打开后整个进程共用一个句柄。
 *SQLite 默认 THREADSAFE=1（串行化模式），跨线程使用同一连接是安全的；
 *但本项目约定：健康线程只产生数据，所有 SQL 都在 UI 主线程执行*/
static sqlite3 *g_db = NULL;

/*绑定文本的小工具：sqlite3_bind_text 的第四参数用 SQLITE_TRANSIENT，
 *让 SQLite 自己拷贝一份字符串，调用方的临时缓冲随时可以释放*/
#define BIND_TEXT(stmt, idx, str) sqlite3_bind_text((stmt), (idx), (str), -1, SQLITE_TRANSIENT)

/*---- 内部工具 ----*/

/*建表：IF NOT EXISTS 保证重复启动不报错（对应文档第九、十六、二十节的建表 SQL）*/
static int create_tables(void)
{
    const char *sql =
        "CREATE TABLE IF NOT EXISTS patients ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name TEXT NOT NULL,"
        "  age INTEGER,"
        "  gender TEXT,"
        "  phone TEXT"
        ");"
        "CREATE TABLE IF NOT EXISTS health_records ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  patient_id INTEGER NOT NULL,"
        "  heart_rate INTEGER,"
        "  spo2 INTEGER,"
        "  temperature REAL,"
        "  systolic INTEGER,"
        "  diastolic INTEGER,"
        "  timestamp TEXT,"
        "  FOREIGN KEY(patient_id) REFERENCES patients(id)"
        ");"
        "CREATE TABLE IF NOT EXISTS medicines ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  patient_id INTEGER NOT NULL,"
        "  name TEXT NOT NULL,"
        "  dosage TEXT,"
        "  take_time TEXT,"
        "  status INTEGER DEFAULT 0,"
        "  FOREIGN KEY(patient_id) REFERENCES patients(id)"
        ");";

    char *errmsg = NULL;
    if(sqlite3_exec(g_db, sql, NULL, NULL, &errmsg) != SQLITE_OK) {
        log_error("create tables fail: %s", errmsg ? errmsg : "?");
        sqlite3_free(errmsg);
        return -1;
    }
    return 0;
}

int database_init(void)
{
    char dir[128];
    char path[160];
    if(data_dir_ensure(dir, sizeof(dir)) != 0) {
        return -1;
    }
    snprintf(path, sizeof(path), "%s/medical.db", dir);

    /*sqlite3_open：文件不存在会自动创建*/
    if(sqlite3_open(path, &g_db) != SQLITE_OK) {
        log_error("database open fail: %s", sqlite3_errmsg(g_db));
        sqlite3_close(g_db);
        g_db = NULL;
        return -1;
    }
    log_info("database opened: %s", path);

    if(create_tables() != 0) {
        return -1;
    }
    return 0;
}

void database_close(void)
{
    if(g_db != NULL) {
        sqlite3_close(g_db);
        g_db = NULL;
        log_info("database closed");
    }
}

/*==================== 患者表 ====================*/

int database_patient_insert(const char *name, int age, const char *gender, const char *phone)
{
    /*参数绑定方式执行 INSERT（文档 10.1 的规范写法）*/
    sqlite3_stmt *stmt = NULL;
    const char *sql = "INSERT INTO patients (name, age, gender, phone) VALUES (?, ?, ?, ?);";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("patient insert prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    /*四个 ? 的顺序：name(1) age(2) gender(3) phone(4)*/
    BIND_TEXT(stmt, 1, name);
    sqlite3_bind_int(stmt, 2, age);
    BIND_TEXT(stmt, 3, gender);
    BIND_TEXT(stmt, 4, phone);

    int ret = -1;
    if(sqlite3_step(stmt) == SQLITE_DONE) {
        ret = (int)sqlite3_last_insert_rowid(g_db);
        log_info("patient added: %s(id=%d)", name, ret);
    }
    else {
        log_error("patient insert fail: %s", sqlite3_errmsg(g_db));
    }
    sqlite3_finalize(stmt);
    return ret;
}

int database_patient_delete(int id)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "DELETE FROM patients WHERE id = ?;";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("patient delete prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    sqlite3_bind_int(stmt, 1, id);

    int ret = -1;
    if(sqlite3_step(stmt) == SQLITE_DONE) {
        ret = 0;
        log_info("patient deleted: id=%d", id);
    }
    else {
        log_error("patient delete fail: %s", sqlite3_errmsg(g_db));
    }
    sqlite3_finalize(stmt);
    return ret;
}

int database_patient_update(int id, const char *name, int age, const char *gender, const char *phone)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "UPDATE patients SET name=?, age=?, gender=?, phone=? WHERE id=?;";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("patient update prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    BIND_TEXT(stmt, 1, name);
    sqlite3_bind_int(stmt, 2, age);
    BIND_TEXT(stmt, 3, gender);
    BIND_TEXT(stmt, 4, phone);
    sqlite3_bind_int(stmt, 5, id);

    int ret = -1;
    if(sqlite3_step(stmt) == SQLITE_DONE) {
        ret = 0;
        log_info("patient updated: id=%d", id);
    }
    else {
        log_error("patient update fail: %s", sqlite3_errmsg(g_db));
    }
    sqlite3_finalize(stmt);
    return ret;
}

int database_patient_count(void)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT COUNT(*) FROM patients;";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return -1;
    }

    int count = -1;
    if(sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return count;
}

/*共用实现：执行一个"返回患者行"的 SELECT，逐行调用回调。
 *三个 query_xxx 只是 SQL 不同，读行逻辑完全一样，抽出来避免重复*/
static int patient_query_exec(const char *sql, int bind_id, const char *bind_name,
                              patient_visit_cb cb, void *user_data)
{
    sqlite3_stmt *stmt = NULL;
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("patient query prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    /*两个可选参数按 SQL 里的顺序绑定；用不到的保持 -1 表示"不传"*/
    if(bind_id >= 0) {
        sqlite3_bind_int(stmt, 1, bind_id);
    }
    if(bind_name != NULL) {
        BIND_TEXT(stmt, 1, bind_name);
    }

    int rows = 0;
    while(sqlite3_step(stmt) == SQLITE_ROW) {
        Patient p;
        p.id  = sqlite3_column_int(stmt, 0);
        snprintf(p.name,   sizeof(p.name),   "%s", sqlite3_column_text(stmt, 1) ? (const char *)sqlite3_column_text(stmt, 1) : "");
        p.age = sqlite3_column_int(stmt, 2);
        snprintf(p.gender, sizeof(p.gender), "%s", sqlite3_column_text(stmt, 3) ? (const char *)sqlite3_column_text(stmt, 3) : "");
        snprintf(p.phone,  sizeof(p.phone),  "%s", sqlite3_column_text(stmt, 4) ? (const char *)sqlite3_column_text(stmt, 4) : "");

        rows++;
        if(cb != NULL && cb(&p, user_data) != 0) {
            break;      /*回调要求提前结束*/
        }
    }
    sqlite3_finalize(stmt);
    return rows;
}

int database_patient_query_all(patient_visit_cb cb, void *user_data)
{
    return patient_query_exec("SELECT id, name, age, gender, phone FROM patients;",
                              -1, NULL, cb, user_data);
}

int database_patient_query_by_name(const char *name, patient_visit_cb cb, void *user_data)
{
    /*LIKE 的通配符拼在绑定值里（值是参数，不是拼进 SQL 语句本身，无注入风险）*/
    char pattern[72];
    snprintf(pattern, sizeof(pattern), "%%%s%%", name ? name : "");
    return patient_query_exec("SELECT id, name, age, gender, phone FROM patients WHERE name LIKE ?;",
                              -1, pattern, cb, user_data);
}

int database_patient_query_by_id(int id, patient_visit_cb cb, void *user_data)
{
    return patient_query_exec("SELECT id, name, age, gender, phone FROM patients WHERE id = ?;",
                              id, NULL, cb, user_data);
}

/*==================== 健康记录表 ====================*/

int database_health_insert(int patient_id, const HealthData *h, const char *timestamp)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "INSERT INTO health_records "
                      "(patient_id, heart_rate, spo2, temperature, systolic, diastolic, timestamp) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?);";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("health insert prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    sqlite3_bind_int(stmt, 1, patient_id);
    sqlite3_bind_int(stmt, 2, h->heart_rate);
    sqlite3_bind_int(stmt, 3, h->spo2);
    sqlite3_bind_double(stmt, 4, h->temperature);
    sqlite3_bind_int(stmt, 5, h->systolic);
    sqlite3_bind_int(stmt, 6, h->diastolic);
    BIND_TEXT(stmt, 7, timestamp);

    int ret = -1;
    if(sqlite3_step(stmt) == SQLITE_DONE) {
        ret = 0;
    }
    else {
        log_error("health insert fail: %s", sqlite3_errmsg(g_db));
    }
    sqlite3_finalize(stmt);
    return ret;
}

int database_health_query_recent(int patient_id, int limit, health_visit_cb cb, void *user_data)
{
    sqlite3_stmt *stmt = NULL;
    /*ORDER BY id DESC：自增 id 越大越新，取前 limit 条即"最近 limit 条"*/
    const char *sql = "SELECT timestamp, heart_rate, spo2, temperature, systolic, diastolic "
                      "FROM health_records WHERE patient_id = ? ORDER BY id DESC LIMIT ?;";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("health query prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    sqlite3_bind_int(stmt, 1, patient_id);
    sqlite3_bind_int(stmt, 2, limit);

    int rows = 0;
    while(sqlite3_step(stmt) == SQLITE_ROW) {
        const char *ts = (const char *)sqlite3_column_text(stmt, 0);
        rows++;
        if(cb != NULL && cb(ts ? ts : "",
                            sqlite3_column_int(stmt, 1), sqlite3_column_int(stmt, 2),
                            (float)sqlite3_column_double(stmt, 3),
                            sqlite3_column_int(stmt, 4), sqlite3_column_int(stmt, 5),
                            user_data) != 0) {
            break;
        }
    }
    sqlite3_finalize(stmt);
    return rows;
}

/*==================== 药物表 ====================*/

int database_medicine_insert(int patient_id, const char *name, const char *dosage, const char *take_time)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "INSERT INTO medicines (patient_id, name, dosage, take_time, status) "
                      "VALUES (?, ?, ?, ?, 0);";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("medicine insert prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    sqlite3_bind_int(stmt, 1, patient_id);
    BIND_TEXT(stmt, 2, name);
    BIND_TEXT(stmt, 3, dosage);
    BIND_TEXT(stmt, 4, take_time);

    int ret = -1;
    if(sqlite3_step(stmt) == SQLITE_DONE) {
        ret = (int)sqlite3_last_insert_rowid(g_db);
        log_info("medicine added: %s", name);
    }
    else {
        log_error("medicine insert fail: %s", sqlite3_errmsg(g_db));
    }
    sqlite3_finalize(stmt);
    return ret;
}

int database_medicine_delete(int id)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "DELETE FROM medicines WHERE id = ?;";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return -1;
    }
    sqlite3_bind_int(stmt, 1, id);

    int ret = -1;
    if(sqlite3_step(stmt) == SQLITE_DONE) {
        ret = 0;
        log_info("medicine deleted: id=%d", id);
    }
    sqlite3_finalize(stmt);
    return ret;
}

int database_medicine_set_status(int id, int status)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "UPDATE medicines SET status = ? WHERE id = ?;";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return -1;
    }
    sqlite3_bind_int(stmt, 1, status);
    sqlite3_bind_int(stmt, 2, id);

    int ret = -1;
    if(sqlite3_step(stmt) == SQLITE_DONE) {
        ret = 0;
        log_info("medicine status: id=%d status=%d", id, status);
    }
    sqlite3_finalize(stmt);
    return ret;
}

int database_medicine_query(int patient_id, medicine_visit_cb cb, void *user_data)
{
    sqlite3_stmt *stmt = NULL;
    const char *sql = "SELECT id, patient_id, name, dosage, take_time, status "
                      "FROM medicines WHERE patient_id = ? ORDER BY take_time;";
    if(sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        log_error("medicine query prepare fail: %s", sqlite3_errmsg(g_db));
        return -1;
    }
    sqlite3_bind_int(stmt, 1, patient_id);

    int rows = 0;
    while(sqlite3_step(stmt) == SQLITE_ROW) {
        Medicine m;
        m.id         = sqlite3_column_int(stmt, 0);
        m.patient_id = sqlite3_column_int(stmt, 1);
        snprintf(m.name,      sizeof(m.name),      "%s", sqlite3_column_text(stmt, 2) ? (const char *)sqlite3_column_text(stmt, 2) : "");
        snprintf(m.dosage,    sizeof(m.dosage),    "%s", sqlite3_column_text(stmt, 3) ? (const char *)sqlite3_column_text(stmt, 3) : "");
        snprintf(m.take_time, sizeof(m.take_time), "%s", sqlite3_column_text(stmt, 4) ? (const char *)sqlite3_column_text(stmt, 4) : "");
        m.status     = sqlite3_column_int(stmt, 5);

        rows++;
        if(cb != NULL && cb(&m, user_data) != 0) {
            break;
        }
    }
    sqlite3_finalize(stmt);
    return rows;
}
