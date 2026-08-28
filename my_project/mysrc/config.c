#include "../myinclude/config.h"

/*全局配置对象，默认值：文档第二十七节的示例值*/
AppConfig g_config = {
    .server_ip   = "192.168.1.100",
    .server_port = 8888,
    .heartbeat   = 5,
};

/*选定的数据目录，data_dir_ensure() 成功后缓存到这里*/
static char g_data_dir[128] = {0};

/*递归创建目录：先建上级，再建本级。
 *mkdir() 一次只能建一层，/data/medical 需要建两次。
 *@return 0 成功（已存在也算成功），-1 失败*/
static int mkdirs(const char *path)
{
    char buf[128];
    snprintf(buf, sizeof(buf), "%s", path);

    /*逐段扫描，遇到 '/' 就把前半段当目录建一次*/
    for(int i = 1; buf[i] != '\0'; i++) {
        if(buf[i] == '/') {
            buf[i] = '\0';
            mkdir(buf, 0777);   /*已存在会返回 EEXIST，忽略即可*/
            buf[i] = '/';
        }
    }
    /*建最后一级*/
    if(mkdir(buf, 0777) != 0 && errno != EEXIST) {
        return -1;
    }
    return 0;
}

int data_dir_ensure(char *out, int size)
{
    /*已经确定过就直接返回缓存结果*/
    if(g_data_dir[0] != '\0') {
        snprintf(out, size, "%s", g_data_dir);
        return 0;
    }

    /*优先：需求文档规定的 /data/medical*/
    if(mkdirs("/data/medical") == 0 && access("/data/medical", W_OK) == 0) {
        snprintf(g_data_dir, sizeof(g_data_dir), "/data/medical");
    }
    else {
        /*退路：PC 调试时通常没有权限写根目录，退到工程当前目录下*/
        if(mkdirs("./data/medical") != 0) {
            perror("config.c mkdirs ./data/medical fail");
            return -1;
        }
        snprintf(g_data_dir, sizeof(g_data_dir), "./data/medical");
    }

    snprintf(out, size, "%s", g_data_dir);
    return 0;
}

int config_load(void)
{
    char dir[128];
    char path[160];
    if(data_dir_ensure(dir, sizeof(dir)) != 0) {
        return -1;
    }
    snprintf(path, sizeof(path), "%s/system.conf", dir);

    /*Linux IO：open 只读打开。文件不存在时走默认值并补建一份*/
    int fd = open(path, O_RDONLY);
    if(fd < 0) {
        log_write("INFO", "config %s not found, use defaults", path);
        return config_save();   /*把默认配置写成文件，方便用户在板上直接改*/
    }

    /*一次读入并手动加结尾，逐行解析 key=value*/
    char buf[512] = {0};
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if(n <= 0) {
        return config_save();
    }

    /*strtok 按行切分，每行用 sscanf 匹配 "key=value" 前缀*/
    char *line = strtok(buf, "\n");
    while(line != NULL) {
        char value[64] = {0};
        if(sscanf(line, "server_ip=%63s", value) == 1) {
            snprintf(g_config.server_ip, sizeof(g_config.server_ip), "%s", value);
        }
        else if(sscanf(line, "server_port=%d", &g_config.server_port) == 1) {
            /*数值已直接写入*/
        }
        else if(sscanf(line, "heartbeat=%d", &g_config.heartbeat) == 1) {
            /*数值已直接写入*/
        }
        line = strtok(NULL, "\n");
    }

    /*防御非法配置值*/
    if(g_config.server_port <= 0 || g_config.server_port > 65535) g_config.server_port = 8888;
    if(g_config.heartbeat <= 0) g_config.heartbeat = 5;

    log_write("INFO", "config loaded: %s:%d heartbeat=%ds",
              g_config.server_ip, g_config.server_port, g_config.heartbeat);
    return 0;
}

int config_save(void)
{
    char dir[128];
    char path[160];
    if(data_dir_ensure(dir, sizeof(dir)) != 0) {
        return -1;
    }
    snprintf(path, sizeof(path), "%s/system.conf", dir);

    /*Linux IO：O_TRUNC 先清空旧内容，再写入完整配置（整文件重写）*/
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if(fd < 0) {
        perror("config.c config_save open fail");
        return -1;
    }

    char buf[256];
    int len = snprintf(buf, sizeof(buf),
                       "server_ip=%s\nserver_port=%d\nheartbeat=%d\n",
                       g_config.server_ip, g_config.server_port, g_config.heartbeat);
    ssize_t n = write(fd, buf, len);
    close(fd);

    if(n != len) {
        return -1;
    }
    log_write("INFO", "config saved: %s:%d heartbeat=%ds",
              g_config.server_ip, g_config.server_port, g_config.heartbeat);
    return 0;
}
