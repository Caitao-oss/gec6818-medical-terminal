/*
 * medical_server.c - PC 端医疗服务器（对应需求文档第三十一、三十三节）
 *
 * 职责：接收 GEC6818 终端上传的患者信息 / 健康数据，应答 PING 心跳。
 * 文本协议（每行一条，\n 结尾）：
 *   PATIENT|id|姓名|年龄|性别|电话        -> OK|PATIENT
 *   HEALTH|id|心率|血氧|体温|收缩压|舒张压 -> OK|HEALTH
 *   SOS                                   -> OK|SOS
 *   PING                                  -> PONG
 *   TIME                                  -> TIME|年-月-日 时:分:秒（终端连上后对时用）
 *
 * 用法（在 PC 上）：  ./medical_server [端口]     默认 8888
 *
 * 编译：由工程 CMakeLists 的 medical_server 目标生成（build/medical_server）。
 * 说明：这是在 PC 上运行的辅助程序，只做接收和打印，不依赖 LVGL/SQLite。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <signal.h>

#define DEFAULT_PORT 8888
#define RECV_BUF     512

static volatile int g_running = 1;

/*Ctrl+C 优雅退出：直接退出阻塞的 accept 循环*/
static void sigint_handler(int sig)
{
    (void)sig;
    g_running = 0;
}

/*解析并处理一行协议文本，打印收到内容并返回应答串（写入 reply）*/
static void handle_line(const char *line, char *reply, size_t reply_size)
{
    if(strncmp(line, "PING", 4) == 0) {
        snprintf(reply, reply_size, "PONG\n");              /*心跳（文档 33.3）*/
    }
    else if(strncmp(line, "TIME", 4) == 0) {
        /*终端 RTC 没有电池，断电时间就丢：连上后用服务器时间对时*/
        char now[32];
        time_t t = time(NULL);
        struct tm *lt = localtime(&t);
        strftime(now, sizeof(now), "%Y-%m-%d %H:%M:%S", lt);
        snprintf(reply, reply_size, "TIME|%s\n", now);
    }
    else if(strncmp(line, "PATIENT|", 8) == 0) {
        printf("[PATIENT] %s\n", line + 8);
        snprintf(reply, reply_size, "OK|PATIENT\n");
    }
    else if(strncmp(line, "HEALTH|", 7) == 0) {
        printf("[HEALTH ] %s\n", line + 7);
        snprintf(reply, reply_size, "OK|HEALTH\n");
    }
    else if(strncmp(line, "SOS", 3) == 0) {
        printf("[!!! SOS !!!] 收到紧急呼叫！\n");
        fflush(stdout);     /*紧急消息立即冲出缓冲，别滞留在管道里*/
        snprintf(reply, reply_size, "OK|SOS\n");
    }
    else {
        printf("[UNKNOWN] %s\n", line);
        snprintf(reply, reply_size, "ERR|UNKNOWN\n");
    }
}

int main(int argc, char *argv[])
{
    signal(SIGINT, sigint_handler);
    signal(SIGPIPE, SIG_IGN);   /*客户端断开后 send 会触发 SIGPIPE，忽略之（用返回值判断）*/

    int port = (argc > 1) ? atoi(argv[1]) : DEFAULT_PORT;

    /*socket -> bind -> listen：标准 TCP 服务端三步（文档第三十一节）*/
    int listen_fd = socket(PF_INET, SOCK_STREAM, 0);
    if(listen_fd < 0) {
        perror("socket");
        return 1;
    }
    /*TIME_WAIT 状态下重启服务器不用等 2 分钟（课程演示时频繁重启用）*/
    int reuse = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);   /*监听本机所有网卡*/
    if(bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        perror("bind");
        return 1;
    }
    if(listen(listen_fd, 5) != 0) {
        perror("listen");
        return 1;
    }
    printf("medical server listening on 0.0.0.0:%d\n", port);

    while(g_running) {
        /*accept：阻塞等终端来连接（一次处理一个客户端，课程项目够用）*/
        struct sockaddr_in cli;
        socklen_t cli_len = sizeof(cli);
        int conn = accept(listen_fd, (struct sockaddr *)&cli, &cli_len);
        if(conn < 0) {
            if(g_running) perror("accept");
            break;
        }
        printf("client connected: %s:%d\n",
               inet_ntoa(cli.sin_addr), ntohs(cli.sin_port));

        /*recv 循环：按行拆协议并逐条应答*/
        char buf[RECV_BUF] = {0};
        char leftover[RECV_BUF] = {0};  /*上次 recv 多出来的半行*/
        ssize_t n;
        while(g_running && (n = recv(conn, buf, sizeof(buf) - 1, 0)) > 0) {
            buf[n] = '\0';
            /*把上次残留的半行拼回来再按 \n 拆，处理 TCP 粘包*/
            memmove(buf + strlen(leftover), buf, n + 1);
            memcpy(buf, leftover, strlen(leftover));

            char *start = buf;
            char *nl;
            leftover[0] = '\0';
            while((nl = strchr(start, '\n')) != NULL) {
                *nl = '\0';
                /*去掉可能的 \r（终端那边可能是 CRLF）*/
                size_t len = strlen(start);
                if(len > 0 && start[len - 1] == '\r') start[len - 1] = '\0';
                if(len > 0) {
                    char reply[64];
                    handle_line(start, reply, sizeof(reply));
                    send(conn, reply, strlen(reply), 0);
                }
                start = nl + 1;
            }
            /*最后一段没有 \n 结尾的存起来等下一包*/
            snprintf(leftover, sizeof(leftover), "%s", start);
        }
        printf("client disconnected\n");
        close(conn);
    }

    close(listen_fd);
    printf("server exit\n");
    return 0;
}
