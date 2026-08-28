#include "../myinclude/network.h"
#include "../myinclude/config.h"
#include "../myinclude/logger.h"

/*连接状态：单线程（网络线程）写，UI 线程只读，int 大小的赋值是原子的，无需加锁*/
static volatile NetStatus g_net_status = NET_DISCONNECTED;

/*发送用的套接字和锁：发送可能被 UI 线程和网络线程同时调用，加锁串行化*/
static int g_sock = -1;
static pthread_mutex_t g_sock_mutex = PTHREAD_MUTEX_INITIALIZER;

/*安全关闭 socket：先把 fd 置 -1 再 close，避免别的线程拿到失效 fd*/
static void sock_close(void)
{
    pthread_mutex_lock(&g_sock_mutex);
    if(g_sock >= 0) {
        close(g_sock);
        g_sock = -1;
    }
    g_net_status = NET_DISCONNECTED;
    pthread_mutex_unlock(&g_sock_mutex);
}

/*建立 TCP 连接（阻塞式，连接失败返回 -1，由上层重试）*/
static int sock_connect(void)
{
    /*socket(PF_INET, SOCK_STREAM) 创建 TCP 套接字*/
    int fd = socket(PF_INET, SOCK_STREAM, 0);
    if(fd < 0) {
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(g_config.server_port);  /*端口号转网络字节序（大端）*/
    /*inet_pton 把点分十进制 IP 转成 32 位网络序地址*/
    if(inet_pton(AF_INET, g_config.server_ip, &addr.sin_addr) != 1) {
        log_error("network: invalid ip %s", g_config.server_ip);
        close(fd);
        return -1;
    }

    if(connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

/*发送一行协议文本并等待应答。
 *整个"发送+收应答"都在锁内完成：防止心跳的 PONG 和 UI 上传的 OK| 串线。
 *@param req    请求行（不带换行）
 *@param expect 期望的应答前缀（"OK|" 或 "PONG"）
 *@return 0 成功，-1 失败（调用方据此触发重连）*/
static int send_and_recv(const char *req, const char *expect)
{
    char buf[128];
    int len = snprintf(buf, sizeof(buf), "%s\n", req);

    pthread_mutex_lock(&g_sock_mutex);

    int ret = -1;
    int fd = g_sock;
    if(fd < 0) {
        goto out;   /*未连接*/
    }

    if(send(fd, buf, len, 0) != len) {
        goto out;   /*发送失败*/
    }

    /*收应答：用带超时的 recv，服务器无应答时不至于永久阻塞*/
    struct timeval tv = { .tv_sec = g_config.heartbeat, .tv_usec = 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    char reply[64] = {0};
    ssize_t n = recv(fd, reply, sizeof(reply) - 1, 0);
    if(n <= 0) {
        goto out;   /*连接断开或超时*/
    }
    /*收到数据但前缀不对也算失败（协议错位）*/
    if(strncmp(reply, expect, strlen(expect)) != 0) {
        goto out;
    }
    ret = 0;

out:
    pthread_mutex_unlock(&g_sock_mutex);
    return ret;
}

/*向服务器请求当前时间并设置系统时钟。
 *板上 RTC 没有电池，断电时间就丢；PC 服务器时间是准的，
 *所以每次连上先对一次时，首页时钟就准了。
 *协议：TIME -> TIME|2026-08-28 18:51:34（服务器本地时间）
 *@return 0 同步成功，-1 失败（不影响连接，只是时间不准而已）*/
static int time_sync(void)
{
    char buf[64];
    int len = snprintf(buf, sizeof(buf), "TIME\n");

    pthread_mutex_lock(&g_sock_mutex);

    int ret = -1;
    int fd = g_sock;
    if(fd < 0) {
        goto out;   /*未连接*/
    }

    if(send(fd, buf, len, 0) != len) {
        goto out;
    }

    /*收应答：和 send_and_recv 一样带超时，服务器没实现 TIME 也不卡死*/
    struct timeval tv = { .tv_sec = g_config.heartbeat, .tv_usec = 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    char reply[64] = {0};
    ssize_t n = recv(fd, reply, sizeof(reply) - 1, 0);
    if(n <= 0 || strncmp(reply, "TIME|", 5) != 0) {
        goto out;
    }

    /*拆 "2026-08-28 18:51:34" 六个数字，settimeofday 设回系统时钟*/
    int y, mo, d, h, mi, s;
    if(sscanf(reply + 5, "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &s) != 6) {
        goto out;
    }
    struct tm t = {0};
    t.tm_year = y - 1900;
    t.tm_mon  = mo - 1;
    t.tm_mday = d;
    t.tm_hour = h;
    t.tm_min  = mi;
    t.tm_sec  = s;
    struct timeval setv = { .tv_sec = mktime(&t), .tv_usec = 0 };
    if(setv.tv_sec > 0 && settimeofday(&setv, NULL) == 0) {
        ret = 0;
        log_info("time synced from server: %s", reply + 5);
    }

out:
    pthread_mutex_unlock(&g_sock_mutex);
    return ret;
}

/*网络线程主体（文档第三十四、三十六节）：
 *外层循环：连接（最多重试 5 次，间隔 1 秒）
 *内层循环：每 heartbeat 秒发一次 PING，等 PONG；失败就断开重连*/
static void *network_thread(void *arg)
{
    (void)arg;

    while(1) {
        /*---- 阶段 1：自动重连，最多 5 次 ----*/
        int fd = -1;
        for(int i = 0; i < 5 && fd < 0; i++) {
            fd = sock_connect();
            if(fd < 0) {
                log_warn("network connect fail %d/5: %s:%d",
                         i + 1, g_config.server_ip, g_config.server_port);
                sleep(1);       /*文档：失败等 1 秒再试*/
            }
        }

        if(fd < 0) {
            g_net_status = NET_DISCONNECTED;
            /*5 次都失败：歇 5 秒再来一轮（服务器可能暂时没开机）*/
            sleep(5);
            continue;
        }

        pthread_mutex_lock(&g_sock_mutex);
        g_sock = fd;
        g_net_status = NET_CONNECTED;
        pthread_mutex_unlock(&g_sock_mutex);
        log_info("network connected: %s:%d", g_config.server_ip, g_config.server_port);

        /*连上第一件事：对时（板上 RTC 无电池，断电时间会丢）*/
        time_sync();

        /*---- 阶段 2：心跳保活 ----*/
        int alive = 1;
        while(alive) {
            sleep(g_config.heartbeat);
            if(send_and_recv("PING", "PONG") != 0) {
                log_warn("network heartbeat lost, reconnecting");
                alive = 0;
            }
        }
        sock_close();
        /*掉下来后回到外层循环重新连接*/
    }
    return NULL;
}

void network_start(void)
{
    pthread_t tid;
    if(pthread_create(&tid, NULL, network_thread, NULL) != 0) {
        log_error("network thread create fail");
        return;
    }
    pthread_detach(tid);
    log_info("network thread started");
}

NetStatus network_status(void)
{
    return g_net_status;
}

int network_send_patient(const Patient *p)
{
    if(p == NULL) {
        return -1;
    }
    /*协议：PATIENT|id|姓名|年龄|性别|电话（文档 33.1）*/
    char req[192];
    snprintf(req, sizeof(req), "PATIENT|%d|%s|%d|%s|%s",
             p->id, p->name, p->age, p->gender, p->phone);
    if(send_and_recv(req, "OK|") != 0) {
        log_warn("network send patient fail (offline?)");
        return -1;
    }
    log_info("patient uploaded: %s(id=%d)", p->name, p->id);
    return 0;
}

int network_send_health(int patient_id, const HealthData *h)
{
    if(h == NULL) {
        return -1;
    }
    /*协议：HEALTH|id|心率|血氧|体温|收缩压|舒张压（文档 33.2）*/
    char req[128];
    snprintf(req, sizeof(req), "HEALTH|%d|%d|%d|%.1f|%d|%d",
             patient_id, h->heart_rate, h->spo2, h->temperature, h->systolic, h->diastolic);
    if(send_and_recv(req, "OK|") != 0) {
        return -1;
    }
    return 0;
}

int network_send_sos(void)
{
    if(send_and_recv("SOS", "OK|") != 0) {
        log_error("SOS notify fail (offline?)");
        return -1;
    }
    log_info("SOS sent to server");
    return 0;
}
