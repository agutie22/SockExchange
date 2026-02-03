#ifndef UDP_BACKEND_H
#define UDP_BACKEND_H

#include <netinet/in.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/types.h>

int setup_udp_server(const char *port);
void *get_in_addr(struct sockaddr *sa);

#endif