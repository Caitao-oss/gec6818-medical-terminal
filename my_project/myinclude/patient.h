#ifndef PATIENT_H
#define PATIENT_H

/*患者管理业务层（对应需求文档第七、十、四十一节）
 *UI 层只调用这里的函数，不直接执行 SQL；
 *这一层负责参数检查、业务规则，然后转给 database.c*/

#include "database.h"

/*新增患者。参数检查：姓名不能为空、年龄 0~150、电话只允许数字（可为空）
 *@return 新患者 id，-1 参数非法或数据库失败*/
int patient_add(const char *name, int age, const char *gender, const char *phone);

/*删除患者 @return 0 成功，-1 失败*/
int patient_remove(int id);

/*修改患者。参数检查同 patient_add @return 0 成功*/
int patient_modify(int id, const char *name, int age, const char *gender, const char *phone);

/*遍历全部患者 @return 条数*/
int patient_list(patient_visit_cb cb, void *user_data);

/*按姓名模糊查询 @return 条数*/
int patient_find_by_name(const char *name, patient_visit_cb cb, void *user_data);

/*按 id 查询（最多取一条，回调里把结果拷给 user_data 指向的 Patient）
 *@return 0 找到，-1 没找到*/
int patient_find_by_id(int id, Patient *out);

/*患者总数（首页显示用）@return 条数*/
int patient_count(void);

/*"当前患者"：本项目简化为数据库里的第一个患者（首页/健康监测/用药都以它为对象）。
 *@return 0 成功，-1 数据库里还没有患者*/
int patient_current_get(Patient *out);

#endif
