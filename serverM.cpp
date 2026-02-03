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

#define PORT "45830" // TCP port Clients will be connecting to
#define SERVER_M_PORT "44830"
#define SERVER_A_PORT "41830"
#define SERVER_P_PORT "42830"
#define SERVER_Q_PORT "43830"
#define BACKLOG 10 // how many pending connections queue will hold
#define MAX_AUTH_SIZE 2048 // Maximum size for username and password combined
#define MAX_BUF 1024

// Function to get the IP address
void *get_in_addr(struct sockaddr *sa) {
    if (sa->sa_family == AF_INET) {
        return &(((struct sockaddr_in*)sa)->sin_addr);
    }
    return &(((struct sockaddr_in6*)sa)->sin6_addr);
}

// Function to encrypt username and password
void encrypt_password(char *data) {
    for (int i = 0; data[i] != '\0'; i++) {
        if ((data[i] >= 'A' && data[i] <= 'Z')) {
            data[i] = (data[i] - 'A' + 3) % 26 + 'A';
        } else if ((data[i] >= 'a' && data[i] <= 'z')) {
            data[i] = (data[i] - 'a' + 3) % 26 + 'a';
        } else if (data[i] >= '0' && data[i] <= '9') {
            data[i] = (data[i] - '0' + 3) % 10 + '0';
        }
    }
}
// Function to set up UPD connection to handle backend services
int udp_send_receive(const char *hostname, const char *port, const char *message,
                     char *response, int response_buf_size) {
    struct addrinfo hints, *servinfo, *p;
    int sockfd, num_bytes;
    int rv;
    struct sockaddr_in my_addr;  // Add this

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;

    if ((rv = getaddrinfo(hostname, port, &hints, &servinfo)) != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rv));
        return -1;
    }

    for (p = servinfo; p != NULL; p = p->ai_next) {
        sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sockfd == -1) {
            perror("UDP socket");
            continue;
        }
        
        // Bind socket to specific port 44830
        memset(&my_addr, 0, sizeof(my_addr));
        my_addr.sin_family = AF_INET;
        my_addr.sin_addr.s_addr = INADDR_ANY;
        my_addr.sin_port = htons(44830);
        
        if (bind(sockfd, (struct sockaddr *)&my_addr, sizeof(my_addr)) == -1) {
            perror("UDP bind");
            close(sockfd);
            continue;
        }
        
        break;
    }

    if (p == NULL) {
        fprintf(stderr, "Failed to create UDP socket\n");
        freeaddrinfo(servinfo);
        return -1;
    }

    // Add print statement for Server communications
    if (strcmp(port, SERVER_A_PORT) == 0) {
        printf("[Server M] Sent the authentication request to Server A.\n");
    }
    else if(strcmp(port, SERVER_P_PORT) == 0){
        printf("[Server M] Forwarded the position request to Server P.\n");
    }

    if ((num_bytes = sendto(sockfd, message, strlen(message), 0, p->ai_addr, p->ai_addrlen)) == -1) {
        perror("sendto");
        close(sockfd);
        freeaddrinfo(servinfo);
        return -1;
    }

    num_bytes = recvfrom(sockfd, response, response_buf_size - 1, 0, NULL, NULL);
    
    // Add print statement after receiving from Servers
    if (num_bytes >= 0 && strcmp(port, SERVER_A_PORT) == 0) {
        printf("[Server M] Received the response from Server A using UDP over %s.\n", SERVER_M_PORT);
    }
    else if(num_bytes >= 0 && strcmp(port, SERVER_P_PORT) == 0){
        printf("[Server M] Received the user's portfolio from server P using UDP over %s\n", SERVER_M_PORT);
    }
    
    if (num_bytes < 0) {
        perror("recvfrom");
        close(sockfd);
        freeaddrinfo(servinfo);
        return -1;
    }

    response[num_bytes] = '\0'; // Null-terminate
    close(sockfd);
    freeaddrinfo(servinfo);
    return num_bytes;
}
void handle_authentication(int client_sockfd, char *username) {
    char buffer[MAX_BUF], password[MAX_BUF];
    char new_buffer[MAX_BUF], response[MAX_BUF];

    while (1) {
        memset(buffer, 0, MAX_BUF);
        if (recv(client_sockfd, buffer, MAX_BUF, 0) <= 0) {
            perror("recv (auth)");
            close(client_sockfd);
            exit(1);
        }

        if (sscanf(buffer, "%s %s", username, password) != 2) {
            const char *err = "Invalid credentials format.";
            send(client_sockfd, err, strlen(err), 0);
            continue;
        }

        printf("[Server M] Received username %s and password ****\n", username);

        encrypt_password(password);
        snprintf(new_buffer, sizeof(new_buffer), "%s %s", username, password);

        int num_bytes = udp_send_receive("127.0.0.1", SERVER_A_PORT, new_buffer, response, sizeof(response));

        if (num_bytes <= 0) {
            const char *err = "Authentication server unavailable.";
            send(client_sockfd, err, strlen(err), 0);
            continue;
        }

        send(client_sockfd, response, num_bytes, 0);
        printf("[Server M] Sent the response from server A to the client using TCP over port %s.\n", PORT);

        if (strcmp(response, "You have been granted access.") == 0) {
            break;
        }
    }
}

void handle_quote_request(int client_sockfd, const char *command) {
    char response[MAX_BUF];
    char stock[MAX_BUF] = "";
    printf("[Server M] Forwarded the quote request to server Q.\n");

    int bytes = udp_send_receive("127.0.0.1", SERVER_Q_PORT, command, response, sizeof(response));
    // Check if this is a request for a specific stock or general quote
    if (strcmp(command, "quote") == 0) {
        printf("[Server M] Received the quote response from server Q using UDP over %s.\n", SERVER_M_PORT);
    } 
    else {
        // Extract stock name from command
        sscanf(command, "quote %s", stock);
        printf("[Server M] Received the quote response from server Q for stock %s using UDP over %s.\n", 
               stock, SERVER_M_PORT);
    }

    if (bytes > 0) {
        send(client_sockfd, response, bytes, 0);
    } else {
        const char *err = "Backend server error.";
        send(client_sockfd, err, strlen(err), 0);
    }
    printf("[Server M] Forwarded the quote response to the client.\n");
}

int fetch_price_from_serverQ(const char *stock, double *price_out) {
    printf("[Server M] Sent quote request to server Q.\n");

    char quote_cmd[MAX_BUF], price_response[MAX_BUF];
    snprintf(quote_cmd, sizeof(quote_cmd), "quote %s", stock);

    int bytes = udp_send_receive("127.0.0.1", SERVER_Q_PORT, quote_cmd, price_response, sizeof(price_response));
    printf("[Server M] Received quote response from server Q.\n");
    if (bytes <= 0 || strstr(price_response, "does not exist")) {
        return -1;
    }

    char stock_name[MAX_BUF];
    if (sscanf(price_response, "%s %lf", stock_name, price_out) != 2) {
        return -1;
    }

    return 0; // Success
}

int ask_confirmation_from_client(int client_sockfd, const char *message) {
    if (strstr(message, "sell") != NULL) {
        printf("[Server M] Forwarded the sell confirmation to the client.\n");
    } else if (strstr(message, "buy") != NULL) {
        printf("[Server M] Sent the buy confirmation to the client.\n");
    }
    
    send(client_sockfd, message, strlen(message), 0);

    char confirm_buf[MAX_BUF];
    memset(confirm_buf, 0, sizeof(confirm_buf));
    if (recv(client_sockfd, confirm_buf, sizeof(confirm_buf), 0) <= 0) {
        perror("recv (confirmation)");
        return 0; // assume no if client disconnects
    }

    return (strncasecmp(confirm_buf, "y", 1) == 0);
}

void handle_buy_request(int client_sockfd, const char *username, const char *command) {
    char stock[MAX_BUF], cmd[16];
    int quantity;

    if (sscanf(command, "%s %s %d", cmd, stock, &quantity) != 3) {
        const char *err = "Error: stock name/shares are required. Please specify a stock name to buy.\n";
        send(client_sockfd, err, strlen(err), 0);
        return;
    }

    double price;
    if (fetch_price_from_serverQ(stock, &price) == -1) {
        const char *err = "Error: stock name does not exist. Please check again.\n";
        send(client_sockfd, err, strlen(err), 0);
        return;
    }

    printf("[Server M] Sent the quote request to server Q.\n");
    double total_cost = price * quantity;
    char confirm_msg[MAX_BUF];
    snprintf(confirm_msg, sizeof(confirm_msg),
             "%s's current price is %.2f. Proceed to buy? (Y/N)\n",
             stock, price);

    if (ask_confirmation_from_client(client_sockfd, confirm_msg)) {
        printf("[Server M] Buy approved.\n");
        char purchase_cmd[MAX_BUF], purchase_resp[MAX_BUF];
        snprintf(purchase_cmd, sizeof(purchase_cmd), "%s buy %s %d %.2f", username, stock, quantity, price);

        int bytes = udp_send_receive("127.0.0.1", SERVER_P_PORT, purchase_cmd, purchase_resp, sizeof(purchase_resp));
        printf("[Server M] Forwarded the buy confirmation response to Server P. \n");

        if (bytes > 0) {
            send(client_sockfd, purchase_resp, bytes, 0);
        } else {
            const char *fail_msg = "Purchase failed.";
            send(client_sockfd, fail_msg, strlen(fail_msg), 0);
        }
    } else {
        printf("[Server M] Buy denied.\n");
        const char *cancel_msg = "Transaction cancelled.";
        send(client_sockfd, cancel_msg, strlen(cancel_msg), 0);
    }

    printf("[Server M] Forwarded the buy result to the client.\n");
    // Always advance the price
    char advance_cmd[MAX_BUF], advance_resp[64];
    snprintf(advance_cmd, sizeof(advance_cmd), "advance %s", stock);
    udp_send_receive("127.0.0.1", SERVER_Q_PORT, advance_cmd, advance_resp, sizeof(advance_resp));
    printf("[Server M] Sent a time forward request for %s.\n", stock);
}

void handle_sell_request(int client_sockfd, const char *username, const char *command) {
    char stock[MAX_BUF], cmd[16];
    int quantity;

    if (sscanf(command, "%s %s %d", cmd, stock, &quantity) != 3) {
        const char *err = "Error: stock name/shares are required. Please specify a stock name to sell.\n";
        send(client_sockfd, err, strlen(err), 0);
        return;
    }

    // Check current price from ServerQ
    double price;
    if (fetch_price_from_serverQ(stock, &price) == -1) {
        const char *err = "Error: stock name does not exist. Please check again.\n";
        send(client_sockfd, err, strlen(err), 0);
        return;
    }

    printf("[Server M] Sent the quote request to server Q.\n");

    // Ask for confirmation
    char confirm_msg[MAX_BUF];
    snprintf(confirm_msg, sizeof(confirm_msg),
             "%s's current price is %.2f. Proceed to sell? (Y/N)",
             stock, price);
    
    if (ask_confirmation_from_client(client_sockfd, confirm_msg)) {
        //printf("[Server M] Sell approved.\n");
        
        // Send sell command to ServerP - ServerP will handle validation and execution
        char sell_cmd[MAX_BUF], sell_resp[MAX_BUF];
        snprintf(sell_cmd, sizeof(sell_cmd), "%s sell %s %d ", username, stock, quantity);
        
        int bytes = udp_send_receive("127.0.0.1", SERVER_P_PORT, sell_cmd, sell_resp, sizeof(sell_resp));
        printf("[Server M] Forwarded the sell confirmation response to Server P.\n");
        
        if (bytes > 0) {
            send(client_sockfd, sell_resp, bytes, 0);
        } else {
            const char *fail_msg = "Sale failed.";
            send(client_sockfd, fail_msg, strlen(fail_msg), 0);
        }
    } else {
        printf("[Server M] Sell denied.\n");
        const char *cancel_msg = "Transaction cancelled.";
        send(client_sockfd, cancel_msg, strlen(cancel_msg), 0);
    }
    
    printf("[Server M] Forwarded the sell result to the client.\n");
    
    // Always advance price
    char advance_cmd[MAX_BUF], advance_resp[64];
    snprintf(advance_cmd, sizeof(advance_cmd), "advance %s", stock);
    udp_send_receive("127.0.0.1", SERVER_Q_PORT, advance_cmd, advance_resp, sizeof(advance_resp));
    printf("[Server M] Sent a time forward request for %s.\n", stock);
}

void handle_positions_request(int client_sockfd, const char *username) {
    
    // Prepare command to send to ServerP to get basic portfolio info
    char positions_cmd[MAX_BUF], positions_resp[MAX_BUF];
    snprintf(positions_cmd, sizeof(positions_cmd), "%s positions", username);
    
    // Contact ServerP to retrieve the client's portfolio
    int bytes = udp_send_receive("127.0.0.1", SERVER_P_PORT, positions_cmd, positions_resp, sizeof(positions_resp));
    
    if (bytes <= 0) {
        //printf("[Server M] Failed to retrieve portfolio from Server P.\n");
        const char *err = "Failed to retrieve portfolio information.";
        send(client_sockfd, err, strlen(err), 0);
        return;
    }
        
    // Parse the portfolio response to get stock names and quantities
    char final_response[MAX_BUF * 2];  // Larger buffer for final response with P/L
    strcpy(final_response, positions_resp);
    strcat(final_response, "\n");
    
    // Make a copy of positions_resp for tokenizing since strtok modifies the string
    char positions_copy[MAX_BUF];
    strcpy(positions_copy, positions_resp);
    
    char *line = strtok(positions_copy, "\n");
    // Skip the header line
    if (line) line = strtok(NULL, "\n");
    
    // For each holding, use fetch_price_from_serverQ to get current price
    double total_profit = 0.0; // Initialize grand total

    while (line) {
        char stock[MAX_BUF], pl_line[MAX_BUF];
        int quantity;
        double avg_price;
        
        if (sscanf(line, "%s %d %lf", stock, &quantity, &avg_price) == 3) {
            double current_price;

            if (fetch_price_from_serverQ(stock, &current_price) == 0) {
                double original_investment = quantity * avg_price;
                double current_value = quantity * current_price;
                double profit = current_value - original_investment;

                total_profit += profit;
            } else {
                snprintf(pl_line, sizeof(pl_line),
                        "%s: Could not retrieve current price\n", stock);
                strcat(final_response, pl_line);
            }
        }
        
        line = strtok(NULL, "\n");
    }
    
    char summary[MAX_BUF];
    snprintf(summary, sizeof(summary), "%s's current profit is: $%.2f", username, total_profit);
    strcat(final_response, summary);
    // Send the enhanced response to the client
    send(client_sockfd, final_response, strlen(final_response), 0);
    printf("[Server M] Forwarded the gain to the client.\n");
}

void handle_client_commands(int client_sockfd, const char *username) {
    char buffer[MAX_BUF];

    while (1) {
        memset(buffer, 0, MAX_BUF);
        if (recv(client_sockfd, buffer, sizeof(buffer), 0) <= 0) {
            perror("recv (cmd)");
            break;
        }

        //printf("[Server M] Command received: %s\n", buffer);

        if (strncasecmp(buffer, "exit", 4) == 0) {
            printf("[Server M] Client disconnected.\n");
            break;
        }
        else if (strncasecmp(buffer, "quote", 5) == 0) {
            if(strcasecmp(buffer, "quote") == 0){
                printf("[Server M] Received a quote request from %s, using TCP over port %s.\n", username, PORT);
            }
            else{
                char stock[MAX_BUF];
                sscanf(buffer, "quote %s", stock);
                printf("[Server M] Received a quote request from %s for stock %s, using TCP over port %s.\n", username, stock, PORT);
            }
            handle_quote_request(client_sockfd, buffer);

        }
        else if (strncasecmp(buffer, "buy", 3) == 0) {
            printf("[Server M] Received a buy request from member %s using TCP over port %s.\n", username, PORT);
            handle_buy_request(client_sockfd, username, buffer);
        }
        else if (strncasecmp(buffer, "sell", 4) == 0) {
            printf("[Server M] Received a sell request from member %s using TCP over port %s.\n", username, PORT);
            handle_sell_request(client_sockfd, username, buffer);
        }
        else if (strncasecmp(buffer, "position", 8) == 0) {
            printf("[Server M] Received a position request from Member to check %s's gain using TCP over port %s.\n", username, PORT);
            handle_positions_request(client_sockfd, username);
        }
        else {
            char err[MAX_BUF];
            snprintf(err, sizeof(err), "Invalid command: %s", buffer);
            send(client_sockfd, err, strlen(err), 0);
        }
    }
}

// Function to handle client request via TCP
void process_request(int client_sockfd) {
    char username[MAX_BUF/2];

    handle_authentication(client_sockfd, username);

    handle_client_commands(client_sockfd, username);
}


void sigchld_handler(int s) {
    int saved_errno = errno;
    while (waitpid(-1, NULL, WNOHANG) > 0);
    errno = saved_errno;
}


int main(void) {
    int new_fd;
    struct addrinfo *p;
    struct sockaddr_storage their_addr;
    socklen_t sin_size;
    struct sigaction sa;
    char s[INET6_ADDRSTRLEN];

    printf("Booting up using UDP on port %s.\n", SERVER_M_PORT);

    //Structure setup for TCP client connection
    int rv;
    struct addrinfo hints_tcp;
    struct addrinfo *servinfo_tcp;

    memset(&hints_tcp, 0, sizeof hints_tcp);
    hints_tcp.ai_family = AF_UNSPEC;
    hints_tcp.ai_socktype = SOCK_STREAM;
    hints_tcp.ai_flags = AI_PASSIVE;

    if ((rv = getaddrinfo("127.0.0.1", PORT, &hints_tcp, &servinfo_tcp)) != 0) {
        fprintf(stderr, "getaddrinfo error: %s\n", gai_strerror(rv));
        exit(1);
    }
    // end

    //TCP client socket setup
    int tcp_sockfd;
    int yes = 1;
    
    // loop through all the results and bind to the first
    for(p = servinfo_tcp; p != NULL; p = p->ai_next){
        tcp_sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if( tcp_sockfd == -1){
            perror("server: socket");
            continue;
        }
        if (setsockopt(tcp_sockfd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(int)) == -1) {
            perror("setsockopt");
            exit(1);
        }
        if (bind(tcp_sockfd, p->ai_addr, p->ai_addrlen) == -1) {
            close(tcp_sockfd);
            perror("server: bind");
            continue;
        }

        break;
    }
    //end
    
    freeaddrinfo(servinfo_tcp);

    if(p == NULL) {
        fprintf(stderr, "server: failed to bind\n");
        exit(1);
    }

    if (listen(tcp_sockfd, BACKLOG) == -1) {
        perror("listen");
        exit(1);
    }

    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
        exit(1);
    }

    // Accept client connections
    while (1) {
        sin_size = sizeof their_addr;
        new_fd = accept(tcp_sockfd, (struct sockaddr *)&their_addr, &sin_size);
        if (new_fd == -1) {
            perror("accept");
            continue;
        }

        inet_ntop(their_addr.ss_family, get_in_addr((struct sockaddr *)&their_addr), s, sizeof s);
        //printf("Server got connection from %s\n", s);

        if (!fork()) { // Child process
            close(tcp_sockfd);
            process_request(new_fd);
            close(new_fd);
            exit(0);
        }
        close(new_fd);
    }

    return 0;
}
