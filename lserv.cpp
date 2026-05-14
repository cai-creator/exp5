
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sqlite3.h>
#include "dgram.h"

#define TICKET_AVAIL 0
#define RECLAIM_TIMEOUT 30

typedef struct {
    char seq[11];
    int max_users;
    char admin_user[32];
    time_t create_time;
} LicenseInfo;

typedef struct {
    pid_t pid;
    char client_ip[16];
    time_t last_heartbeat;
} Ticket;

typedef struct {
    LicenseInfo license;
    Ticket *tickets;
    int used_count;
} LicenseState;

LicenseState *licenses = NULL;
int license_count = 0;

#define oops(m,x){perror(m);exit(x);}

void narrate(char *msg1, char *ip, int pid) {
    fprintf(stderr, "\t\tSERVER: %s %s:%d\n", msg1, ip, pid);
}

void log_msg(const char *msg) {
    fprintf(stderr, "\t\tSERVER: %s\n", msg);
}

LicenseState* find_license_by_seq(char *seq) {
    for(int i=0; i<license_count; i++) {
        if(strcmp(licenses[i].license.seq, seq) == 0) {
            return &licenses[i];
        }
    }
    return NULL;
}

void load_licenses() {
    sqlite3 *db;
    sqlite3_open("licenses.db", &db);
    
    sqlite3_stmt *stmt;
    sqlite3_prepare_v2(db, "SELECT * FROM licenses", -1, &stmt, NULL);
    
    while(sqlite3_step(stmt) == SQLITE_ROW) {
        licenses = (LicenseState*)realloc(licenses, sizeof(LicenseState)*(license_count+1));
        LicenseState *ls = &licenses[license_count];
        
        strcpy(ls->license.seq, (const char*)sqlite3_column_text(stmt, 0));
        ls->license.max_users = sqlite3_column_int(stmt, 1);
        strcpy(ls->license.admin_user, (const char*)sqlite3_column_text(stmt, 2));
        ls->license.create_time = sqlite3_column_int(stmt, 3);
        
        ls->tickets = (Ticket*)calloc(ls->license.max_users, sizeof(Ticket));
        ls->used_count = 0;
        
        license_count++;
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

char* do_hello(char *msg, struct sockaddr_in *client_addr) {
    static char reply[128];
    char seq[11], pid_str[10];
    sscanf(msg+5, "%s %s", seq, pid_str);
    pid_t pid = atoi(pid_str);
    
    LicenseState *ls = find_license_by_seq(seq);
    if(!ls) {
        fprintf(stderr, "\t\tSERVER: Invalid serial number: %s\n", seq);
        return (char*)"FAIL invalid serial number";
    }
    
    if(ls->used_count >= ls->license.max_users) {
        fprintf(stderr, "\t\tSERVER: No tickets available for %s\n", seq);
        return (char*)"FAIL no tickets available";
    }
    
    int slot;
    for(slot=0; slot<ls->license.max_users; slot++) {
        if(ls->tickets[slot].pid == TICKET_AVAIL) break;
    }
    if(slot >= ls->license.max_users) return (char*)"FAIL database corrupt";
    
    Ticket *t = &ls->tickets[slot];
    t->pid = pid;
    strcpy(t->client_ip, inet_ntoa(client_addr->sin_addr));
    t->last_heartbeat = time(NULL);
    
    ls->used_count++;
    
    fprintf(stderr, "\t\tSERVER: Granted ticket for %s, pid=%d, slot=%d, used=%d/%d\n", 
            seq, pid, slot, ls->used_count, ls->license.max_users);
    
    sprintf(reply, "TICK %d.%d", pid, slot);
    return reply;
}

char* do_goodbye(char *msg, struct sockaddr_in *client_addr) {
    char seq[11], ticket_str[20];
    sscanf(msg+5, "%s %s", seq, ticket_str);
    
    LicenseState *ls = find_license_by_seq(seq);
    if(!ls) return (char*)"FAIL invalid serial number";
    
    int pid, slot;
    if(sscanf(ticket_str, "%d.%d", &pid, &slot) != 2) {
        return (char*)"FAIL invalid ticket";
    }
    
    if(slot <0 || slot >= ls->license.max_users || 
       ls->tickets[slot].pid != pid ||
       strcmp(ls->tickets[slot].client_ip, inet_ntoa(client_addr->sin_addr)) !=0) {
        return (char*)"FAIL invalid ticket";
    }
    
    ls->tickets[slot].pid = TICKET_AVAIL;
    ls->used_count--;
    
    return (char*)"THNX See ya!";
}

char* do_validate(char *msg, struct sockaddr_in *client_addr) {
    char seq[11], ticket_str[20];
    sscanf(msg+5, "%s %s", seq, ticket_str);
    
    LicenseState *ls = find_license_by_seq(seq);
    if(!ls) return (char*)"FAIL invalid serial number";
    
    int pid, slot;
    if(sscanf(ticket_str, "%d.%d", &pid, &slot) != 2) {
        return (char*)"FAIL invalid ticket";
    }
    
    if(slot <0 || slot >= ls->license.max_users) {
        return (char*)"FAIL invalid ticket";
    }
    
    Ticket *t = &ls->tickets[slot];
    char *client_ip = inet_ntoa(client_addr->sin_addr);
    if(t->pid == pid && strcmp(t->client_ip, client_ip) ==0) {
        t->last_heartbeat = time(NULL);
        return (char*)"GOOD Valid ticket";
    } else if(t->pid == TICKET_AVAIL) {
        if(ls->used_count >= ls->license.max_users) {
            return (char*)"FAIL no tickets available";
        }
        t->pid = pid;
        strcpy(t->client_ip, client_ip);
        t->last_heartbeat = time(NULL);
        ls->used_count++;
        narrate((char*)"recovered ticket", client_ip, pid);
        return (char*)"GOOD Ticket recovered";
    } else {
        return (char*)"FAIL invalid ticket";
    }
}

void ticket_reclaim(int sig) {
    time_t now = time(NULL);
    
    for(int i=0; i<license_count; i++) {
        LicenseState *ls = &licenses[i];
        for(int j=0; j<ls->license.max_users; j++) {
            Ticket *t = &ls->tickets[j];
            if(t->pid == TICKET_AVAIL) continue;
            
            if(now - t->last_heartbeat > RECLAIM_TIMEOUT) {
                narrate((char*)"freeing timeout ticket", t->client_ip, t->pid);
                t->pid = TICKET_AVAIL;
                ls->used_count--;
                continue;
            }
            
            if(strcmp(t->client_ip, "127.0.0.1") ==0) {
                if(kill(t->pid, 0) == -1 && errno == ESRCH) {
                    narrate((char*)"freeing dead process", t->client_ip, t->pid);
                    t->pid = TICKET_AVAIL;
                    ls->used_count--;
                }
            }
        }
    }
    
    alarm(60);
}

int main(int ac, char *av[]) {
    int port = 2020;
    int sock = make_dgram_server_socket(port);
    if(sock == -1) oops("cannot create socket", 1);
    
    load_licenses();
    
    signal(SIGALRM, ticket_reclaim);
    alarm(60);
    
    log_msg("Server started on port 2020");
    
    struct sockaddr_in client_addr;
    socklen_t addrlen;
    char buf[128];
    
    while(1) {
        addrlen = sizeof(client_addr);
        int ret = recvfrom(sock, buf, 128, 0, (struct sockaddr*)&client_addr, &addrlen);
        if(ret <= 0) {
            if(errno != EINTR) perror("recvfrom");
            continue;
        }
        buf[ret] = '\0';
        
        int left = alarm(0);
        
        char *resp;
        if(strncmp(buf, "HELO", 4) == 0) {
            resp = do_hello(buf, &client_addr);
        } else if(strncmp(buf, "GBYE", 4) == 0) {
            resp = do_goodbye(buf, &client_addr);
        } else if(strncmp(buf, "VALD", 4) == 0) {
            resp = do_validate(buf, &client_addr);
        } else {
            resp = (char*)"FAIL invalid request";
        }
        
        sendto(sock, resp, strlen(resp), 0, (struct sockaddr*)&client_addr, addrlen);
        
        if(left > 0) {
            alarm(left);
        }
    }
}
