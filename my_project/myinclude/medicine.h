#ifndef MEDICINE_H
#define MEDICINE_H

/*用药提醒业务层（对应需求文档第二十节）
 *药物增删、标记服用状态，SQL 全部在 database.c*/

#include "database.h"

/*给当前患者添加一种药
 *@param name     药名（必填）
 *@param dosage   用法用量（如 "一次一片"）
 *@param take_time 服药时间（如 "08:00"）
 *@return 新药物 id，-1 失败*/
int medicine_add(int patient_id, const char *name, const char *dosage, const char *take_time);

/*删除一种药 @return 0 成功*/
int medicine_remove(int id);

/*标记某药已服用 @return 0 成功*/
int medicine_mark_taken(int id);

/*遍历某患者的全部药物（按服药时间排序）@return 条数*/
int medicine_list(int patient_id, medicine_visit_cb cb, void *user_data);

#endif
