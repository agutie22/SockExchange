#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <sys/wait.h>

#include "udp_backend.h"

#define PORT "42830"  // Server P port
#define MAX_BUF 1024
#define MAX_PORTFOLIOS 100

typedef struct {
    char stock[MAX_BUF];
    int quantity;
    double avg_price;
} Holding;

typedef struct {
    char username[MAX_BUF];
    Holding holdings[10];  // Max 10 stocks per user
    int holding_count;
} Portfolio;

Portfolio portfolios[MAX_PORTFOLIOS];
int portfolio_count = 0;

void print_all_portfolios() {
    printf("\n=== Current Portfolios ===\n\n");

    for (int i = 0; i < portfolio_count; i++) {
        printf("User: %s\n", portfolios[i].username);

        if (portfolios[i].holding_count == 0) {
            printf("  No holdings.\n");
        } else {
            for (int j = 0; j < portfolios[i].holding_count; j++) {
                Holding *h = &portfolios[i].holdings[j];
                printf("  Stock: %s | Quantity: %d | Avg Price: $%.2f\n",
                       h->stock, h->quantity, h->avg_price);
            }
        }

        printf("\n"); // Blank line between users
    }
}


void load_portfolios(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Error opening portfolios.txt");
        exit(1);
    }

    Portfolio *current = NULL;
    char line[MAX_BUF];

    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\r\n")] = 0;  // Strip newline

        if (strlen(line) == 0) continue; // Skip empty lines

        char stock[MAX_BUF];
        int qty;
        double price;

        // Try to parse stock info first
        if (sscanf(line, "%s %d %lf", stock, &qty, &price) == 3) {
            if (current == NULL) {
                //fprintf(stderr, "Error: stock line found before any username.\n");
                continue;
            }

            Holding h;
            strcpy(h.stock, stock);
            h.quantity = qty;
            h.avg_price = price;
            current->holdings[current->holding_count++] = h;
        }
        else {
            // Otherwise, assume it's a username
            if (portfolio_count >= MAX_PORTFOLIOS) {
                //fprintf(stderr, "Too many portfolios!\n");
                break;
            }

            Portfolio p;
            memset(&p, 0, sizeof(p));
            strcpy(p.username, line);
            portfolios[portfolio_count++] = p;
            current = &portfolios[portfolio_count - 1];
        }
    }

    fclose(file);
    //printf("[Server P] Loaded %d user portfolios from %s\n", portfolio_count, filename);
    //print_all_portfolios();
}

// Helper to find a portfolio by username
Portfolio* find_portfolio(const char *username) {
    for (int i = 0; i < portfolio_count; i++) {
        if (strcasecmp(portfolios[i].username, username) == 0) {
            return &portfolios[i];
        }
    }
    return NULL;
}

// Handle "buy" command
void handle_buy(char *username, char *stock, int quantity, double price, char *response) {
    Portfolio *p = find_portfolio(username);
    if (!p) {
        snprintf(response, MAX_BUF, "User %s not found.", username);
        return;
    }

    // Find if user already owns the stock
    for (int i = 0; i < p->holding_count; i++) {
        if (strcasecmp(p->holdings[i].stock, stock) == 0) {
            // Update avg price and quantity
            Holding *h = &p->holdings[i];
            h->avg_price = ((h->avg_price * h->quantity) + (price * quantity)) / (h->quantity + quantity);
            h->quantity += quantity;
            snprintf(response, MAX_BUF, "%s successfully bought %d shares of %s", username, quantity, stock);
            return;
        }
    }

    // Add new stock holding
    Holding new_holding;
    strcpy(new_holding.stock, stock);
    new_holding.quantity = quantity;
    new_holding.avg_price = price;
    p->holdings[p->holding_count++] = new_holding;
    snprintf(response, MAX_BUF, "Added new holding: %s %d shares @ $%.2f", stock, quantity, price);
}

// Handle "sell" command
void handle_sell(char *username, char *stock, int quantity, char *response) {
    Portfolio *p = find_portfolio(username);
    if (!p) {
        //snprintf(response, MAX_BUF, "User %s not found.", username);
        return;
    }
    
    for (int i = 0; i < p->holding_count; i++) {
        if (strcasecmp(p->holdings[i].stock, stock) == 0) {
            Holding *h = &p->holdings[i];
            if (h->quantity < quantity) {
                snprintf(response, MAX_BUF, "Error: %s does not have enough shares of %s to sell. Please try again.\n", 
                         username, stock);
                         return;
            } else {
                printf("[Server P] Stock %s has sufficient shares in %s's portfolio. Requesting users' confirmation for sellling stock.\n", stock,username);
                h->quantity -= quantity;
                snprintf(response, MAX_BUF, "%s successfully sold %d shares of %s.\n", 
                         username, quantity, stock);
                
                // Remove the stock if no shares left
                if (h->quantity == 0) {
                    // Shift remaining holdings to fill the gap
                    for (int j = i; j < p->holding_count - 1; j++) {
                        p->holdings[j] = p->holdings[j + 1];
                    }
                    p->holding_count--;
                }
            }
            return;
        }
    }
    
    snprintf(response, MAX_BUF, "Sell failed: %s not found in holdings.", stock);
}

// Handle "positions" command
void handle_positions(char *username, char *response) {
    Portfolio *p = find_portfolio(username);
    if (!p) {
        snprintf(response, MAX_BUF, "User %s not found.", username);
        return;
    }

    snprintf(response, MAX_BUF, "\nstock shares avg_buy_price\n");
    for (int i = 0; i < p->holding_count; i++) {
        char line[128];
        snprintf(line, sizeof(line), "%s %d %.2f\n",
                 p->holdings[i].stock, p->holdings[i].quantity, p->holdings[i].avg_price);
        strncat(response, line, MAX_BUF - strlen(response) - 1);
    }
}

int main(void) {
    int sockfd;
    struct sockaddr_storage their_addr;
    socklen_t addr_len;
    char buffer[MAX_BUF];
    char s[INET6_ADDRSTRLEN];

    printf("[Server P] Booting up using UDP on port %s\n", PORT);
    load_portfolios("portfolios.txt");

    sockfd = setup_udp_server(PORT);

    while (1) {
        addr_len = sizeof their_addr;
        int numbytes = recvfrom(sockfd, buffer, MAX_BUF - 1, 0, (struct sockaddr *)&their_addr, &addr_len);
        if (numbytes == -1) {
            perror("recvfrom");
            continue;
        }

        buffer[numbytes] = '\0';
        // Parse command
        char username[MAX_BUF], command[MAX_BUF], stock[MAX_BUF];
        int quantity;
        double price;
        char response[MAX_BUF];
        memset(response, 0, sizeof(response));

        if (sscanf(buffer, "%s %s", username, command) == 2) {
            if (strcasecmp(command, "positions") == 0) {
                printf("[Server P] Received a position request from the main server for Member: %s\n", username);
                handle_positions(username, response);
                printf("[Server P] Finished sending the gain and portfolio of %s to the main server\n", username);
            } 
            else if (strcasecmp(command, "buy") == 0) {
                printf("[Server P] Received a buy request from the client.\n");
                if (sscanf(buffer, "%*s %*s %s %d %lf", stock, &quantity, &price) == 3) {
                    handle_buy(username, stock, quantity, price, response);
                    printf("[Server P] Successfully bought %d shares of %s and updated %s's portfolio.\n", quantity, stock, username);
                }
            }
            else if (strcasecmp(command, "sell") == 0) {
                printf("[Server P] Received a sell request from the main server.\n");
                if (sscanf(buffer, "%*s %*s %s %d", stock, &quantity) == 2) {
                    handle_sell(username, stock, quantity, response);
                } 
            }
            else {
                snprintf(response, sizeof(response), "Unknown command.");
            }
        } 
        
        else {
            snprintf(response, sizeof(response), "Invalid command format.");
        }

        sendto(sockfd, response, strlen(response), 0, (struct sockaddr *)&their_addr, addr_len);
    }

    close(sockfd);
    return 0;
}
