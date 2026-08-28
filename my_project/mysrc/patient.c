#include "../myinclude/patient.h"
#include "../myinclude/logger.h"

/*参数检查：新增/修改共用。
 *文档 51.4：姓名为空、年龄非法、电话非法都属于用户输入异常，要在进数据库前拦下
 *@return 0 合法，-1 非法*/
static int check_args(const char *name, int age, const char *phone)
{
    /*姓名：不能为空指针或空串*/
    if(name == NULL || name[0] == '\0') {
        return -1;
    }
    /*年龄：0~150 之间才算人*/
    if(age < 0 || age > 150) {
        return -1;
    }
    /*电话：允许为空；填了就必须全是数字（长度 <= 19）*/
    if(phone != NULL) {
        for(int i = 0; phone[i] != '\0'; i++) {
            if(phone[i] < '0' || phone[i] > '9') {
                return -1;
            }
        }
    }
    return 0;
}

int patient_add(const char *name, int age, const char *gender, const char *phone)
{
    if(check_args(name, age, phone) != 0) {
        log_warn("patient add: invalid args");
        return -1;
    }
    return database_patient_insert(name, age, gender ? gender : "", phone ? phone : "");
}

int patient_remove(int id)
{
    return database_patient_delete(id);
}

int patient_modify(int id, const char *name, int age, const char *gender, const char *phone)
{
    if(check_args(name, age, phone) != 0) {
        log_warn("patient modify: invalid args");
        return -1;
    }
    return database_patient_update(id, name, age, gender ? gender : "", phone ? phone : "");
}

int patient_list(patient_visit_cb cb, void *user_data)
{
    return database_patient_query_all(cb, user_data);
}

int patient_find_by_name(const char *name, patient_visit_cb cb, void *user_data)
{
    if(name == NULL) {
        return -1;
    }
    return database_patient_query_by_name(name, cb, user_data);
}

/*database_patient_query_by_id 的回调：只拷第一条就停*/
static int copy_first_cb(const Patient *p, void *user_data)
{
    Patient *out = (Patient *)user_data;
    if(out != NULL) {
        *out = *p;
    }
    return 1;   /*返回 1 让遍历提前结束*/
}

int patient_find_by_id(int id, Patient *out)
{
    return (database_patient_query_by_id(id, copy_first_cb, out) > 0) ? 0 : -1;
}

int patient_count(void)
{
    return database_patient_count();
}

int patient_current_get(Patient *out)
{
    /*当前患者 = 第一个患者：query_all 按 id 升序返回，拷第一条即停*/
    return (database_patient_query_all(copy_first_cb, out) > 0) ? 0 : -1;
}
