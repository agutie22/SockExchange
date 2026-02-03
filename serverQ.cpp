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


#define PORT "43830"  // Server Q listens on this port
#define MAX_BUF 1024
#define MAX_QUOTES 100

typedef struct {
    char stock[MAX_BUF];
    double prices[MAX_BUF];
    int current_index;
} Quote;

Quote quotes[MAX_QUOTES];
int quote_count = 0;

// Load quotes.txt into memory
void load_quotes(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Error opening quotes.txt");
        exit(1);
    }

    while (!feof(file)) {
        Quote q;
        int loaded = fscanf(file, "%s", q.stock);
        if (loaded != 1) break;

        int i;
        for (i = 0; i < 10; i++) {
            if (fscanf(file, "%lf", &q.prices[i]) != 1) {
                fprintf(stderr, "Error parsing price %d for stock %s\n", i, q.stock);
                exit(1);
            }
        }

        q.current_index = 0;
        quotes[quote_count++] = q;

        if (quote_count >= MAX_QUOTES) break;
    }

    fclose(file);
    //printf("[Server Q] Loaded %d stocks from %s\n", quote_count, filename);
}

int find_stock_index(const char *stock) {
    for (int i = 0; i < quote_count; i++) {
        if (strcasecmp(stock, quotes[i].stock) == 0) return i;
    }
    return -1;
}

void handle_quote_all(int sockfd, struct sockaddr *addr, socklen_t addr_len) {
    char full_response[MAX_BUF] = "";
    for (int i = 0; i < quote_count; i++) {
        char line[128];
        snprintf(line, sizeof(line), "%s %.2f\n", quotes[i].stock, quotes[i].prices[quotes[i].current_index]); //fix newline spacing
        strncat(full_response, line, sizeof(full_response) - strlen(full_response) - 1);
    }
    sendto(sockfd, full_response, strlen(full_response), 0, addr, addr_len);
    printf("[Server Q] Returned all stock quotes.\n");
}

void handle_quote_single(int sockfd, struct sockaddr *addr, socklen_t addr_len, const char *stock) {
    int index = find_stock_index(stock);
    char response[MAX_BUF];
    if (index == -1) {
        snprintf(response, sizeof(response), "%s does not exist. Please try again.", stock);
    } else {
        snprintf(response, sizeof(response), "%s %.2f", quotes[index].stock, quotes[index].prices[quotes[index].current_index]);
        printf("[Server Q] Returned the stock quote of %s\n", stock);
    }
    sendto(sockfd, response, strlen(response), 0, addr, addr_len);
}

void handle_advance(int sockfd, struct sockaddr *addr, socklen_t addr_len, const char *stock) {
    int index = find_stock_index(stock);
    char response[MAX_BUF];
    if (index == -1) {
        snprintf(response, sizeof(response), "%s does not exist. Please try.", stock);
    } else {
        printf("[Server Q] Received a time forward request for %s,\n"
            "the current price of that stock is %.2f at time %d.\n",
            stock,
            quotes[index].prices[quotes[index].current_index],
            quotes[index].current_index);

        quotes[index].current_index = (quotes[index].current_index + 1) % 10;
        snprintf(response, sizeof(response), "Advanced %s to price %.2f",
                 quotes[index].stock, quotes[index].prices[quotes[index].current_index]);
    }
    sendto(sockfd, response, strlen(response), 0, addr, addr_len);
}

int main(void) {
    int sockfd;
    struct sockaddr_storage their_addr;
    socklen_t addr_len;
    char buffer[MAX_BUF], stock_query[MAX_BUF];
    char s[INET6_ADDRSTRLEN];

    printf("[Server Q] Booting up using UDP on port %s\n", PORT);
    load_quotes("quotes.txt");

    sockfd = setup_udp_server(PORT);

    while (1) {
        addr_len = sizeof their_addr;
        int numbytes = recvfrom(sockfd, buffer, MAX_BUF - 1, 0,
                                (struct sockaddr *)&their_addr, &addr_len);
        if (numbytes == -1) {
            perror("recvfrom");
            continue;
        }
    
        buffer[numbytes] = '\0';
        //printf("[Server Q] Received query: '%s'\n", buffer);
    
        if (strcmp(buffer, "quote") == 0) {
            printf("[Server Q] Received a quote request from the main server.\n");
            handle_quote_all(sockfd, (struct sockaddr *)&their_addr, addr_len);
        } 
        else {
            char command[16], stock_query[MAX_BUF];
            if (sscanf(buffer, "%s %s", command, stock_query) == 2) {
                if (strcasecmp(command, "quote") == 0) {
                    printf("[Server Q] Received a quote request from the main server for stock %s\n",stock_query);
                    handle_quote_single(sockfd, (struct sockaddr *)&their_addr, addr_len, stock_query);
                } else if (strcasecmp(command, "advance") == 0) {
                    handle_advance(sockfd, (struct sockaddr *)&their_addr, addr_len, stock_query);
                } else {
                    const char *msg = "Invalid command format.";
                    sendto(sockfd, msg, strlen(msg), 0, (struct sockaddr *)&their_addr, addr_len);
                }
            } else {
                const char *msg = "Invalid command format.";
                sendto(sockfd, msg, strlen(msg), 0, (struct sockaddr *)&their_addr, addr_len);
            }
        }
    }
    
    close(sockfd);
    return 0;
}