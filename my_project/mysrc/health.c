#include "../myinclude/health.h"
#include "../myinclude/logger.h"

/*健康采集线程的数据区（文档第三十七节：Mutex 保护共享数据）
 *health_thread 写，UI 线程读，访问都要先拿 g_health_mutex*/
static HealthData g_health;                     /*最新一组数据*/
static int g_history[HEALTH_METRIC_NUM][HEALTH_HISTORY_LEN];  /*各指标历史环形缓冲*/
static int g_history_count[HEALTH_METRIC_NUM];  /*每条曲线已有的点数（最多 60）*/
static pthread_mutex_t g_health_mutex = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_health_running = 0;       /*线程退出标志（本项目线程常驻，暂不退出）*/

/*把一个新值压入某指标的环形缓冲：满了就整体前移一格（60 个点的规模直接挪数组，
 *比维护头尾下标更直观，也方便 UI 按顺序拷贝）*/
static void history_push(int metric, int value)
{
    int *hist = g_history[metric];
    int *cnt = &g_history_count[metric];

    if(*cnt >= HEALTH_HISTORY_LEN) {
        memmove(hist, hist + 1, (HEALTH_HISTORY_LEN - 1) * sizeof(int));
        *cnt = HEALTH_HISTORY_LEN - 1;
    }
    hist[*cnt] = value;
    (*cnt)++;
}

/*把当前数据拆成各指标的历史点。体温放大 10 倍存 int，图表画的时候再除回来*/
static void history_push_all(void)
{
    history_push(HEALTH_METRIC_HR,   g_health.heart_rate);
    history_push(HEALTH_METRIC_SPO2, g_health.spo2);
    history_push(HEALTH_METRIC_TEMP, (int)(g_health.temperature * 10));
    history_push(HEALTH_METRIC_BP_SYS, g_health.systolic);
}

/*往 value 上加一个 [-step, step] 的随机步进，并限制在 [min, max] 区间内。
 *这就是"随机游走"：数值围绕基准缓慢波动，比纯随机更像真实生命体征*/
static int random_walk(int value, int base, int step, int min, int max)
{
    int delta = (rand() % (2 * step + 1)) - step;
    /*偏向回到基准值：偏离越远，往回拉的力度越大，避免长时间飘在极值*/
    int back = (base - value) / 10;
    value += delta + back;
    if(value < min) value = min;
    if(value > max) value = max;
    return value;
}

/*健康采集线程主体（文档第十三节）*/
static void *health_thread(void *arg)
{
    (void)arg;

    /*基准值（文档 11 节示例：78BPM / 98% / 36.5℃ / 120/80）*/
    g_health.heart_rate = 78;
    g_health.spo2       = 98;
    g_health.temperature= 36.5f;
    g_health.systolic   = 120;
    g_health.diastolic  = 80;

    while(g_health_running) {
        /*锁内更新共享数据：范围参考文档 15 节趋势图的坐标范围*/
        pthread_mutex_lock(&g_health_mutex);
        g_health.heart_rate  = random_walk(g_health.heart_rate, 78, 3, 60, 100);
        g_health.spo2        = random_walk(g_health.spo2, 98, 1, 93, 100);
        g_health.systolic    = random_walk(g_health.systolic, 120, 3, 100, 140);
        g_health.diastolic   = random_walk(g_health.diastolic, 80, 2, 60, 95);
        /*体温变化很小：单位 0.1℃，±0.02℃ 步进*/
        g_health.temperature = random_walk((int)(g_health.temperature * 100), 3650, 2, 3600, 3800) / 100.0f;
        history_push_all();
        pthread_mutex_unlock(&g_health_mutex);

        /*每 1 秒采一组（文档 18 节：UI 每秒刷新，数据库 30 秒存一次，
         *入库由健康监测页面的 lv_timer 做，线程里不碰 SQLite）*/
        usleep(1000 * 1000);
    }
    return NULL;
}

void health_start(void)
{
    /*只允许启动一次*/
    if(g_health_running) {
        return;
    }
    g_health_running = 1;
    /*随机数种子：固定种子的话每次开机波形都一样，用时间做种子*/
    srand((unsigned)time(NULL));

    pthread_t tid;
    if(pthread_create(&tid, NULL, health_thread, NULL) != 0) {
        log_error("health thread create fail");
        g_health_running = 0;
        return;
    }
    pthread_detach(tid);    /*线程常驻，结束时自回收，main 不用 join*/
    log_info("health thread started");
}

void health_get(HealthData *out)
{
    if(out == NULL) {
        return;
    }
    pthread_mutex_lock(&g_health_mutex);
    *out = g_health;
    pthread_mutex_unlock(&g_health_mutex);
}

int health_history_get(int metric, int *out)
{
    if(metric < 0 || metric >= HEALTH_METRIC_NUM || out == NULL) {
        return 0;
    }
    pthread_mutex_lock(&g_health_mutex);
    int cnt = g_history_count[metric];
    memcpy(out, g_history[metric], cnt * sizeof(int));
    pthread_mutex_unlock(&g_health_mutex);
    return cnt;
}
