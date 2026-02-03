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

#define PORT "45830" // Server M TCP port
#define MAXDATASIZE 1024 // Max buffer size, this allows up to 1023 characters

// Get sockaddr, IPv4 or IPv6
void *get_in_addr(struct sockaddr *sa) {
    // check if the address is IPV4
    if (sa->sa_family == AF_INET) { 
        //casts the generic sockaddr * to a more specific sockaddr_in * and returns pointer to the IPv4 address field inside a sockaddr structure
        return &(((struct sockaddr_in*)sa)->sin_addr); 
    }
    return &(((struct sockaddr_in6*)sa)->sin6_addr); // Same as above but for IPv4
}


int main() {
    char s[INET6_ADDRSTRLEN];
    char username[MAXDATASIZE], password[MAXDATASIZE], response[MAXDATASIZE];
    char command[MAXDATASIZE];

    //Prep for a call to getaddrinfo()
    int rv; // Return value
    struct addrinfo hints; // Used to specify address type, i.e. IPv4 and TCP
    struct addrinfo *servinfo; // Used to point at getaddrinfo() results linked list

    printf("[Client] Booting up.\n");

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    
    rv = getaddrinfo("127.0.0.1", PORT, &hints, &servinfo);
    //end

    //Socket setup for TCP connection with ServerM
    int sockfd;
    struct sockaddr_in my_addr;
    socklen_t addrlen = sizeof(my_addr);
    int getsock_check;

    // Create socket
    sockfd = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);
    if (sockfd == -1) {
        perror("client: socket");
        exit(1);
    }

    // Let the OS assign a port by binding to port 0
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = servinfo->ai_family;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(0); // using port 0

    int yes = 1; // Allow reuse of port
    if(setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) == -1) {
        perror("setsockopt");
        exit(1);
    }

    if (bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) == -1){
        perror("client: bind");
        close(sockfd);
        exit(1);
    }

    //Get the dynamically assigned port
    getsock_check = getsockname(sockfd, (struct sockaddr*)&my_addr, &addrlen);
    if (getsock_check == -1) {
        perror("getsockname");
        exit(1);
    }
    int dynamic_port = ntohs(my_addr.sin_port);

    //connect to server
    if(connect(sockfd, servinfo->ai_addr, servinfo->ai_addrlen) == -1) {
        perror("client: connect");
        close(sockfd);
        exit(1);
    }


    inet_ntop(servinfo->ai_family, get_in_addr(servinfo->ai_addr), s, sizeof s);

    freeaddrinfo(servinfo);

    // Authentication phase
    printf("[Client] Logging in.\n");
    while(1) {
        // Get username and password
        printf("Please enter the username:");
        fgets(username, MAXDATASIZE, stdin);
        username[strcspn(username, "\n")] = 0; 

        printf("Please enter the password:");
        fgets(password, MAXDATASIZE, stdin);
        password[strcspn(password, "\n")] = 0; 

        char credentials[MAXDATASIZE*2];
        snprintf(credentials, sizeof (credentials), "%s %s", username, password);

        // Send credentials to serverM
        if(send(sockfd, credentials, strlen(credentials), 0) == -1) {
            perror("send");
            close(sockfd);
            exit(1);
        }

        // Receive server response
        int numbytes = recv(sockfd, response, MAXDATASIZE - 1, 0);
        if (numbytes == -1) {
            perror("recv");
            exit(1);
        }
        response[numbytes] = '\0';
        printf("\n[Client] %s\n", response);
        
        if(strcmp(response, "You have been granted access.") == 0) {
            printf("[Client] Please enter the command:\n");
            printf("<quote>\n<quote <stock name>>\n<buy <stock name> <number of shares>>\n");
            printf("<sell <stock name> <number of shares>>\n<position>\n<exit>\n");

            break;
        }
    }

    // Post-authentication feature selection
    while(1) {

        fgets(command, MAXDATASIZE, stdin);
        command[strcspn(command, "\n")] = 0; // Remove newline
        
        // Check if it's exit command
        if(strncasecmp(command, "exit",4) == 0) {
            //printf("[Client] Session ended.\n");
            break;
        }

        // Send command to server
        if(send(sockfd, command, strlen(command), 0) == -1) {
            perror("send");
            break;
        }
        
        if (strncasecmp(command, "quote", 5) == 0){
            printf("\n[Client] Sent a quote request to the main server\n");
        }
        else if (strncasecmp(command, "position", 8) == 0){
            printf("[Client] %s sent a position request to the main server\n", username);
        }
        
        // Receive response
        int numbytes = recv(sockfd, response, MAXDATASIZE - 1, 0);
        if (numbytes == -1) {
            perror("recv");
            break;
        } else if (numbytes == 0) {
            //printf("[Client] Server closed connection.\n");
            break;
        }
        
        response[numbytes] = '\0';

        if (strncasecmp(command, "quote", 5) == 0){
            printf("[Client] Received the response from the main server using TCP over port %d \n%s\n", ntohs(my_addr.sin_port), response);
        }
        else if (strncasecmp(command, "position", 8) == 0){
            printf("[Client] Received the response from the main server using TCP over port %d \n%s\n", ntohs(my_addr.sin_port), response);
        }
        else {
            printf("[Client] %s", response);
        }

        if (strncasecmp(command, "buy", 3) != 0 && strncasecmp(command, "sell", 4) != 0) {
            printf("\n--Start a new request--\n");
            printf("[Client] Please enter the command:\n");
            printf("<quote>\n<quote <stock name>>\n<buy <stock name> <number of shares>>\n");
            printf("<sell <stock name> <number of shares>>\n<position>\n<exit>\n");
        }
    }
    close(sockfd);
    return 0;
}
