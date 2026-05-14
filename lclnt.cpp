
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <cstring>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/time.h>
#include <sys/select.h>
#include <termios.h>
#include "dgram.h"

static int sd;
static struct sockaddr_in serv_addr;
static socklen_t serv_alen;
static char ticket_buf[20];
static char seq[11];
static int have_ticket = 0;
static pid_t mypid;

#define oops(m,x){perror(m);exit(x);}

char* do_transaction(char *msg) {
    static char buf[128];
    struct sockaddr retaddr;
    socklen_t addrlen = sizeof(retaddr);
    int ret;
    
    for(int i=0; i<3; i++) {
        ret = sendto(sd, msg, strlen(msg), 0, (struct sockaddr*)&serv_addr, serv_alen);
        if(ret == -1) {
            perror("sendto");
            sleep(1);
            continue;
        }
        
        struct timeval tv;
        tv.tv_sec = 2;
        tv.tv_usec = 0;
        setsockopt(sd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        
        ret = recvfrom(sd, buf, 128, 0, &retaddr, &addrlen);
        if(ret >0) {
            buf[ret] = '\0';
            return buf;
        }
        sleep(1);
    }
    return NULL;
}

int setup() {
    mypid = getpid();
    sd = make_dgram_client_socket();
    if(sd == -1) oops("Cannot create socket", 1);
    
    char *server_host = (char*)"127.0.0.1";
    make_internet_address(server_host, 2020, &serv_addr);
    serv_alen = sizeof(serv_addr);
    
    FILE *f = fopen(".license", "r");
    if(!f) {
        printf("请输入许可证序列号：");
        scanf("%10s", seq);
        f = fopen(".license", "w");
        fprintf(f, "%s", seq);
        fclose(f);
    } else {
        fscanf(f, "%s", seq);
        fclose(f);
    }
    return 0;
}

int get_ticket() {
    if(have_ticket) return 0;
    char buf[128];
    sprintf(buf, "HELO %s %d", seq, mypid);
    
    char *resp = do_transaction(buf);
    if(!resp) {
        printf("无法连接到许可证服务器\n");
        return -1;
    }
    
    if(strncmp(resp, "TICK", 4) ==0) {
        strcpy(ticket_buf, resp+5);
        have_ticket = 1;
        printf("成功获取许可证，开始运行程序...\n");
        return 0;
    } else {
        printf("获取许可证失败：%s\n", resp+5);
        return -1;
    }
}

int release_ticket() {
    if(!have_ticket) return 0;
    char buf[128];
    sprintf(buf, "GBYE %s %s", seq, ticket_buf);
    
    do_transaction(buf);
    have_ticket = 0;
    return 0;
}

void* heartbeat_thread(void *arg) {
    while(have_ticket) {
        sleep(10);
        if(!have_ticket) break;
        
        char buf[128];
        sprintf(buf, "VALD %s %s", seq, ticket_buf);
        char *resp = do_transaction(buf);
        
        if(!resp || strncmp(resp, "FAIL",4) ==0) {
            printf("许可证验证失败，尝试重新获取...\n");
            have_ticket = 0;
            if(get_ticket() !=0) {
                printf("重新获取许可证失败，程序将退出\n");
                exit(1);
            }
        } else {
            printf("许可证验证成功\n");
        }
    }
    return NULL;
}

int kbhit() {
    struct timeval tv;
    fd_set fds;
    tv.tv_sec = 0;
    tv.tv_usec = 0;
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    select(STDIN_FILENO+1, &fds, NULL, NULL, &tv);
    return FD_ISSET(STDIN_FILENO, &fds);
}

void do_work() {
    printf(" Licensed Software is running...\n");
    
    int is_terminal = isatty(STDIN_FILENO);
    if(is_terminal) {
        printf("按 ESC 键退出程序...\n");
    } else {
        printf("后台运行模式，按 Ctrl+C 或 kill 命令终止...\n");
    }
    
    struct termios oldt, newt;
    int term_attr_set = 0;
    
    if(is_terminal) {
        tcgetattr(STDIN_FILENO, &oldt);
        newt = oldt;
        newt.c_lflag &= ~(ICANON | ECHO);
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);
        term_attr_set = 1;
    }
    
    for(int i=0; i<600; i++) {
        if(is_terminal && kbhit()) {
            int ch = getchar();
            if(ch == 27) {
                printf("\n收到 ESC 键，准备退出...\n");
                if(term_attr_set) {
                    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
                }
                return;
            }
        }
        sleep(1);
    }
    
    if(term_attr_set) {
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    }
}

int main() {
    setup();
    if(get_ticket() !=0) {
        exit(1);
    }
    
    pthread_t tid;
    pthread_create(&tid, NULL, heartbeat_thread, NULL);
    
    do_work();
    
    release_ticket();
    close(sd);
    printf("程序正常退出\n");
    return 0;
}
