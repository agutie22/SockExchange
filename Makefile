CC = g++
CFLAGS = -Wall -g
COMMON = udp_backend.cpp

# Targets
all: serverA serverQ serverP serverM client

serverA: serverA.cpp $(COMMON)
	$(CXX) $(CXXFLAGS) -o serverA serverA.cpp $(COMMON)

serverQ: serverQ.cpp $(COMMON)
	$(CC) $(CXXFLAGS) -o serverQ serverQ.cpp $(COMMON)

serverP: serverP.cpp $(COMMON)
	$(CC) $(CXXFLAGS) -o serverP serverP.cpp $(COMMON)

serverM: serverM.cpp $(COMMON)
	$(CC) $(CXXFLAGS) -o serverM serverM.cpp 

client: client.cpp
	$(CC) $(CXXFLAGS) -o client client.cpp

# Clean everything
clean:
	rm -f serverA serverQ serverP serverM client *.o

