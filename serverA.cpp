#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <netdb.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/wait.h>

#include "udp_backend.h"

#define PORT "41830"  // Server A listens on this port
#define MAX_BUF 1024

typedef struct member {
    char user[MAX_BUF];
    char pass[MAX_BUF];
} member;

member members[MAX_BUF];
int member_count = 0;

void store_data(const char *filename) {
    FILE *file = fopen(filename, "r");
    if(!file) {
        perror("Error opening file");
        exit(1);
    }

    while (fscanf(file, "%s %s", members[member_count].user, members[member_count].pass) == 2){
        member_count++;
        if(member_count >= MAX_BUF) break;
    }
    fclose(file);
}

// Function to authenticate user
int authenticate(const char *username, const char *password) {
    for (int i = 0; i < member_count; i++){
       if (strcasecmp(username, members[i].user) == 0) {
            if (strcmp(password, members[i].pass) == 0) { // Compare encrypted password
                return 1; // Authentication successful
            }
            else {
                return 0; //wrong password
            }
        }
    }
    return 0; // Authentication failed
}


int main(void) {
    int sockfd;
    int numbytes;
    struct sockaddr_storage their_addr;
    socklen_t addr_len;
    char buffer[MAX_BUF], username[MAX_BUF], password[MAX_BUF];
    char s[INET6_ADDRSTRLEN];

    printf("[Server A] Booting up using UDP on port %s\n", PORT);
    store_data("members.txt");

    sockfd = setup_udp_server(PORT);

    while(1){

        addr_len = sizeof their_addr;
        if ((numbytes = recvfrom(sockfd, buffer, MAX_BUF-1 , 0, (struct sockaddr *)&their_addr, &addr_len)) == -1) {
            perror("recvfrom");
            continue;
        }

        buffer[numbytes] = '\0';

        if(sscanf(buffer, "%s %s", username, password) != 2){
            fprintf(stderr, "Invalid input format.\n");
            const char *response = "ERROR";
            sendto(sockfd, response, strlen(response), 0, (struct sockaddr *)&their_addr, addr_len);
            close(sockfd);
            return 1;
        }

        printf("[Server A] Received username %s and password ******\n", username);

        int auth_result = authenticate(username, password);
        const char *response;
        if(auth_result == 1) {
            printf("[Server A] Member %s has been authenticated\n", username);
            response = "You have been granted access.";
        }  
        else {
            printf("[Server A] The username %s or password ****** is incorrect.\n", username);
            response = "The credentials are incorrect. Please try again.";
        }

        sendto(sockfd, response, strlen(response), 0, (struct sockaddr *)&their_addr, addr_len);
    }
	
    close(sockfd);
    return 0;
}