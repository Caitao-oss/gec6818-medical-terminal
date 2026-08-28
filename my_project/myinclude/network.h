#ifndef NETWORK_H
#define NETWORK_H

/*TCP 网络客户端模块（对应需求文档第三十~三十五节）
 *后台线程维护与服务器的 TCP 连接：自动重连 + PING/PONG 心跳
 *文本协议：
 *  PATIENT|id|姓名|年龄|性别|电话   ->  OK|PATIENT
 *  HEALTH|id|心率|血氧|体温|收缩压|舒张压 -> OK|HEALTH
 *  SOS                             ->  OK|SOS
 *  PING                            ->  PONG*/

#include "database.h"

/*网络连接状态（首页/设置页显示用）*/
typedef enum {
    NET_DISCONNECTED = 0,   /*未连接（灰色/空心圆）*/
    NET_CONNECTED,          /*已连接（绿色/实心圆）*/
} NetStatus;

/*启动网络线程：读取 g_config，先建 TCP 连接，之后循环 心跳+重连。
 *main.c 初始化时调用一次*/
void network_start(void);

/*查询当前连接状态（UI 直接读，无锁——读单个枚举是原子的）*/
NetStatus network_status(void);

/*上传一条患者信息到服务器
 *@return 0 已发送，-1 未连接或发送失败*/
int network_send_patient(const Patient *p);

/*上传一条健康数据到服务器 @return 0 已发送，-1 失败*/
int network_send_health(int patient_id, const HealthData *h);

/*紧急呼叫通知（文档第三十八节：日志 + TCP 通知）@return 0 已发送，-1 失败*/
int network_send_sos(void);

#endif
