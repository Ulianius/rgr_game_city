CXX = g++
CXXFLAGS = -Wall -std=c++11 -pthread
TARGETS = server client
OBJS = server.o game.o

all: $(TARGETS)

server: $(OBJS)
	$(CXX) $(CXXFLAGS) -o server $(OBJS)

server.o: server.cpp cities_game.h
	$(CXX) $(CXXFLAGS) -c server.cpp

game.o: game.cpp cities_game.h
	$(CXX) $(CXXFLAGS) -c game.cpp

client: client.cpp
	$(CXX) $(CXXFLAGS) -o client client.cpp

clean:
	rm -f $(TARGETS) *.o cities_game.log
	killall server 2>/dev/null || true

run-server:
	./server

run-client:
	./client 127.0.0.1 8888

view-log:
	cat cities_game.log

.PHONY: all clean run-server run-client view-log