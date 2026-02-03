EE450 - Socket Programming Project, Spring 2025
Author: Alex Gutierrez Diaz
USC ID: 8101225830
Date: 4/27/2025

---

WHAT I HAVE DONE:

I have implemented a full networked stock trading system with five components: 
- Client
- Server M (Main Server)
- Server A (Authentication Server)
- Server P (Portfolio Server)
- Server Q (Quote Server)

The project uses both TCP (Client <-> Server M) and UDP (Server M <-> Backend Servers A, P, Q) socket programming.
Each server communicates properly based on the design specifications.

All required features are working, including:
- Login authentication
- Viewing stock quotes
- Buying and selling stocks
- Viewing portfolio positions
- Correct profit calculation
- Proper client and server on-screen messages
- Correct UDP and TCP port handling
- Organized Makefile for easy build and clean

---

CODE FILES AND WHAT THEY DO:

- `client.cpp`: 
  The client interface where users log in, view stock quotes, buy/sell stocks, view their portfolio, and exit.

- `serverM.cpp`: 
  The main server that handles TCP connections from the client, and dispatches requests to Server A, Server Q, and Server P over UDP.

- `serverA.cpp`: 
  The authentication server that verifies the user's username and password using the members.txt file.

- `serverP.cpp`: 
  The portfolio server that tracks each user's stock holdings, handles buying/selling, and returns profit information.

- `serverQ.cpp`: 
  The quote server that returns the current price of stocks, and updates stock prices after every buy/sell.

- `udp_backend.cpp` and `udp_backend.h`:
  Helper modules that encapsulate the setup and sending of UDP sockets between Server M and the backend servers (A, Q, P).

- `Makefile`:
  A Makefile that compiles all servers and client individually, and also provides a "clean" option to remove compiled binaries.

---

FORMAT OF ALL MESSAGES EXCHANGED:

## Authentication Message Formats

### 1. Client to Server M
- **Format:** `<username> <space> <password>`
- **Delimiter:** Single space

### 2. Server M to Server A
- **Format:** `<username> <space> <encrypted_password>`
- **Delimiter:** Single space

### 3. Server A to Server M (Authentication Response)
- **Format:** Plain text string (no structured delimiters)

## Command Message Formats

### 1. Client to Server M Commands
- **Quote Request (all stocks):**
  - Format: `quote` (single word)
  - No delimiters
  
- **Quote Request (specific stock):**
  - Format: `quote <space> <stock_symbol>`
  - Delimiter: Single space
  
- **Buy Request:**
  - Format: `buy <space> <stock_symbol> <space> <quantity>`
  - Delimiter: Single space
  
- **Sell Request:**
  - Format: `sell <space> <stock_symbol> <space> <quantity>`
  - Delimiter: Single space
  
- **Position Request:**
  - Format: `position` (single word)
  - No delimiters
  
- **Exit Command:**
  - Format: `exit` (single word)
  - No delimiters

### 2. Server M to Server Q Messages
- **Quote Request (all stocks):**
  - Format: `quote` (single word)
  - No delimiters
  
- **Quote Request (specific stock):**
  - Format: `quote <space> <stock_symbol>`
  - Delimiter: Single space

- **Price Advancement Request:**
  - Format: `advance <space> <stock_symbol>`
  - Delimiter: Single space

### 3. Server Q to Server M Responses
- **All Quotes Response:**
  - Format: Multiple lines of `<stock_symbol> <space> <price>` pairs
  - Line Delimiter: Newline character `\n`
  - Field Delimiter: Single space

- **Single Quote Response:**
  - Format: `<stock_symbol> <space> <price>`
  - Delimiter: Single space

- **Stock Not Found Error:**
  - Format: `<stock_symbol> <space> does not exist. Please try again.`
  - No delimiters

- **Price Advancement Response:**
  - Format: `Advanced <space> <stock_symbol> <space> to price <space> <new_price>`
  - Delimiter: Single space

### 4. Server M to Server P Messages
- **Buy Request:**
  - Format: `<username> <space> buy <space> <stock_symbol> <space> <quantity> <space> <price>`
  - Delimiter: Single space

- **Sell Request:**
  - Format: `<username> <space> sell <space> <stock_symbol> <space> <quantity>`
  - Delimiter: Single space

- **Position Request:**
  - Format: `<username> <space> positions`
  - Delimiter: Single space

### 5. Server P to Server M Responses
- **Buy Success Response (Existing Holding):**
  - Format: `<username> <space> successfully bought <space> <quantity> <space> shares of <space> <stock_symbol>`
  - Delimiter: Single space

- **Buy Success Response (New Holding):**
  - Format: `Added new holding: <space> <stock_symbol> <space> <quantity> <space> shares @ <space> $<price>`
  - Delimiter: Single space

- **Sell Success Response:**
  - Format: `<username> <space> successfully sold <space> <quantity> <space> shares of <space> <stock_symbol>.`
  - Delimiter: Single space

- **Sell Error Response:**
  - Format: `Error: <space> <username> <space> does not have enough shares of <space> <stock_symbol> <space> to sell. Please try again.`
  - Delimiter: Single space
  
- **Position Response:**
  - Format: A header line followed by multiple data lines:
    ```
    \nstock shares avg_buy_price\n
    <stock1> <quantity1> <avg_price1>\n
    <stock2> <quantity2> <avg_price2>\n
    ```
  - Line Delimiter: Newline character `\n`
  - Field Delimiter: Single space

### 6. Transaction Confirmation Messages
- **Server M to Client (Buy/Sell Confirmation Request):**
  - Format: `<stock_symbol>'s <space> current price is <space> <price>. <space> Proceed to buy/sell? <space> (Y/N)`
  - Delimiter: Single space

- **Client to Server M (Confirmation Response):**
  - Format: Single character response (`Y` or `N`) - case insensitive
  - No delimeter
  
## Notes on Implementation Details

**Message Delimiters:**
   - All message fields are separated by spaces
   - Multi-line responses use newline characters to separate lines

**Message Parsing:**
   - Messages are typically parsed using `sscanf()` to extract individual fields
   - Example:
     ```cpp
     sscanf(buffer, "%s %s", username, password);
     sscanf(buffer, "%s %s %d", cmd, stock, &quantity);
     ```

**Buffer Sizes:**
   - All messages are constrained by buffer size (typically MAX_BUF = 1024)
   - This limits the length of usernames, passwords, and message contents

**C-String Termination:**
   - All messages are null-terminated C strings
   - Received messages have explicit null-termination added:
     ```cpp
     buffer[numbytes] = '\0';
     ```
---

IDIOSYNCRASIES (PROJECT LIMITATIONS):

- If the Client enters a wrong command (e.g., invalid keyword), the system prints an error and re-prompts.
- Stock names and usernames are case-insensitive when matching.
- Stock prices always advance after any buy or sell action, even if the client cancels the transaction.
- If a stock price cannot be fetched due to server-side error, the portfolio profit calculation may be skipped for that stock.
- Client assumes the server always responds correctly and does not handle packet loss (since UDP is used for backend).
- TCP sockets automatically close if the server shuts down, but no retry mechanism is built for reconnect.
- No file-based saving of updated portfolios after buying/selling — updates remain in server memory for the session.

---

REUSED CODE:

I have reused reference code from Beej's Guide to Network Programming:

 - TCP Client (client.cpp):
   Based on the official "client.c" example from Beej's Guide.Used for TCP socket creation, connection, send/recv flow, and address handling (getaddrinfo, get_in_addr).

 - TCP Server (serverM.cpp):
   Based on the official "server.c" example from Beej's Guide.Used for TCP server socket setup, bind(), listen(), accept(), and child process management (fork(), sigaction()).

 - UDP Server (serverA.cpp, serverP.cpp, serverQ.cpp):
   Based on the official "listener.c" example from Beej's Guide.Used for UDP socket creation, binding, and receiving (recvfrom), address management.

 - UDP Client (udp_backend.cpp, serverM.cpp):
   Based on the official "talker.c" example from Beej's Guide.Used for UDP socket creation and sending messages (sendto) to backend servers.

In all cases, I modified the original example code to fit the needs of this project, including dynamic port binding, TCP/UDP client-server coordination, structured authentication, portfolio management, and stock trading commands.

I acknowledge that Beej's Guide examples were used as starting templates for the TCP and UDP networking setup.

--- 

### Build Instructions:

To compile all servers and client:

```bash
make OR make all

