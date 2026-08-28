#ifndef HEALTH_H
#define HEALTH_H

/*健康监测模块（对应需求文档第十一~十五、三十六、三十七节）
 *后台 pthread 模拟采集生命体征，Mutex 保护共享数据，
 *UI 线程通过 health_get()/health_history_get() 加锁读取*/

#include "general_include.h"

/*一次健康采集的五个指标（需求文档第十二节）*/
typedef struct
{
    int   heart_rate;   /*心率 BPM*/
    int   spo2;         /*血氧 %*/
    float temperature;  /*体温 ℃*/
    int   systolic;     /*收缩压 mmHg*/
    int   diastolic;    /*舒张压 mmHg*/
} HealthData;

/*健康采集线程的启动函数：main.c 初始化时调用一次。
 *线程内部每 1 秒生成一组新数据（随机游走，模拟真实设备的缓慢波动）*/
void health_start(void);

/*取当前一组健康数据（加锁拷贝，UI 的 lv_timer 回调里调用）*/
void health_get(HealthData *out);

/*切换指标用的编号：健康监测页图表按钮用它选择画哪条曲线*/
enum {
    HEALTH_METRIC_HR = 0,   /*心率*/
    HEALTH_METRIC_SPO2,     /*血氧*/
    HEALTH_METRIC_TEMP,     /*体温（值放大 10 倍存 int，如 36.5 -> 365）*/
    HEALTH_METRIC_BP_SYS,   /*收缩压*/
    HEALTH_METRIC_NUM
};

/*历史数据环形缓冲长度：图表最多画最近 60 个点*/
#define HEALTH_HISTORY_LEN 60

/*拷贝某个指标最近的历史数据（加锁）。
 *@param metric HEALTH_METRIC_x 编号
 *@param out    输出数组（调用者提供，至少 HEALTH_HISTORY_LEN 个 int）
 *@return 有效点数（0 ~ HEALTH_HISTORY_LEN）*/
int health_history_get(int metric, int *out);

#endif
