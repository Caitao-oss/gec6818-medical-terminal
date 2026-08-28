#ifndef DATABASE_H
#define DATABASE_H

/*数据库模块（对应需求文档第八~十、十六、十八、二十节）
 *全部 SQL 使用 prepare/bind/step/finalize 参数绑定方式，禁止拼接用户输入
 *三张表：patients / health_records / medicines*/

#include "general_include.h"
#include "health.h"

/*==================== 患者 ====================*/

/*患者信息（需求文档 7.1）*/
typedef struct
{
    int  id;
    char name[32];
    int  age;
    char gender[8];
    char phone[20];
} Patient;

/*遍历回调：每查到一条记录调用一次。
 *返回非 0 表示提前停止遍历（比如 UI 只想拿第一条）。
 *user_data 用来把 UI 上下文带进回调*/
typedef int (*patient_visit_cb)(const Patient *p, void *user_data);

/*初始化：打开（必要时创建）数据库文件并建三张表。main.c 启动时调用一次*/
int database_init(void);

/*关闭数据库。程序退出时调用*/
void database_close(void);

/*---- 患者表 CRUD（业务层 patient.c 调用，UI 不直接调用）----*/

/*新增患者，@return 新记录的 id，-1 失败*/
int database_patient_insert(const char *name, int age, const char *gender, const char *phone);

/*删除患者，@return 0 成功，-1 失败*/
int database_patient_delete(int id);

/*修改患者，@return 0 成功，-1 失败*/
int database_patient_update(int id, const char *name, int age, const char *gender, const char *phone);

/*患者总数，@return 条数，-1 失败*/
int database_patient_count(void);

/*遍历全部患者 / 按姓名模糊查询（LIKE）/ 按 id 查询
 *@return 实际遍历到的条数，-1 SQL 出错*/
int database_patient_query_all(patient_visit_cb cb, void *user_data);
int database_patient_query_by_name(const char *name, patient_visit_cb cb, void *user_data);
int database_patient_query_by_id(int id, patient_visit_cb cb, void *user_data);

/*==================== 健康记录 ====================*/

/*健康记录遍历回调（按时间倒序返回，即最新在前）*/
typedef int (*health_visit_cb)(const char *timestamp, int heart_rate, int spo2,
                               float temperature, int systolic, int diastolic,
                               void *user_data);

/*写入一条健康记录（timestamp 格式 "2026-08-28 10:30:00"）*/
int database_health_insert(int patient_id, const HealthData *h, const char *timestamp);

/*查询某患者最近 limit 条健康记录（按时间倒序，健康档案页用）*/
int database_health_query_recent(int patient_id, int limit, health_visit_cb cb, void *user_data);

/*==================== 药物 ====================*/

/*药物信息（需求文档 20.1，status: 0 未服用 / 1 已服用）*/
typedef struct
{
    int  id;
    int  patient_id;
    char name[32];
    char dosage[32];
    char take_time[16];
    int  status;
} Medicine;

/*药物遍历回调（按 take_time 排序返回）*/
typedef int (*medicine_visit_cb)(const Medicine *m, void *user_data);

int database_medicine_insert(int patient_id, const char *name, const char *dosage, const char *take_time);
int database_medicine_delete(int id);
/*标记服用状态：status 0 未服用 / 1 已服用*/
int database_medicine_set_status(int id, int status);
/*查询某患者的全部药物（按服用时间排序，"今日用药提醒"页面用）*/
int database_medicine_query(int patient_id, medicine_visit_cb cb, void *user_data);

#endif
