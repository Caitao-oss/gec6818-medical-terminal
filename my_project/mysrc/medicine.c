#include "../myinclude/medicine.h"
#include "../myinclude/logger.h"

int medicine_add(int patient_id, const char *name, const char *dosage, const char *take_time)
{
    /*药名必填（文档 51.4 用户输入异常）*/
    if(name == NULL || name[0] == '\0') {
        log_warn("medicine add: empty name");
        return -1;
    }
    return database_medicine_insert(patient_id, name,
                                    dosage ? dosage : "",
                                    take_time ? take_time : "");
}

int medicine_remove(int id)
{
    return database_medicine_delete(id);
}

int medicine_mark_taken(int id)
{
    return database_medicine_set_status(id, 1);
}

int medicine_list(int patient_id, medicine_visit_cb cb, void *user_data)
{
    return database_medicine_query(patient_id, cb, user_data);
}
