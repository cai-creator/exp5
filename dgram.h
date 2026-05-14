
#ifndef DGRAM_H
#define DGRAM_H

#include <sys/socket.h>
#include <netinet/in.h>

int make_internet_address(char *hostname, int port, struct sockaddr_in *addrp);
int make_dgram_server_socket(int portnum);
int make_dgram_client_socket();

#endif
