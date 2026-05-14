
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
#include <cstring>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

int make_internet_address(char *hostname, int port, struct sockaddr_in *addrp) {
    struct hostent *hp;
    bzero((void *)addrp, sizeof(struct sockaddr_in));
    hp = gethostbyname(hostname);
    if(hp==NULL) return -1;
    addrp->sin_family = AF_INET;
    bcopy((void *)hp->h_addr, (void *)&addrp->sin_addr, hp->h_length);
    addrp->sin_port = htons(port);
    return 0;
}

int make_dgram_server_socket(int portnum) {
    struct sockaddr_in saddr;
    int sock_id = socket(PF_INET, SOCK_DGRAM, 0);
    if (sock_id == -1) return -1;
    
    bzero((void *)&saddr, sizeof(struct sockaddr_in));
    saddr.sin_family = AF_INET;
    saddr.sin_addr.s_addr = htonl(INADDR_ANY);  // 绑定到所有接口
    saddr.sin_port = htons(portnum);
    
    if (bind(sock_id, (struct sockaddr*)&saddr, sizeof(saddr)) != 0) return -1;
    return sock_id;
}

int make_dgram_client_socket() {
    return socket(PF_INET, SOCK_DGRAM, 0);
}
