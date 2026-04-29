#include <iostream>
#include <string>
#include <cstring>
#include <thread>
#include <atomic>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#define BUFFER_SIZE 1024

class GameClient {
private:
    int sock;
    std::string server_ip;
    int server_port;
    std::atomic<bool> connected;
    
public:
    GameClient(const std::string& ip, int port) 
        : sock(-1), server_ip(ip), server_port(port), connected(false) {}
    
    ~GameClient() {
        if (sock != -1) close(sock);
    }
    
    bool connect_to_server() {
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            std::cerr << "Ошибка создания сокета" << std::endl;
            return false;
        }
        
        struct sockaddr_in serv_addr;
        memset(&serv_addr, 0, sizeof(serv_addr));
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(server_port);
        
        if (inet_pton(AF_INET, server_ip.c_str(), &serv_addr.sin_addr) <= 0) {
            std::cerr << "Неверный IP-адрес" << std::endl;
            return false;
        }
        
        if (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
            std::cerr << "Ошибка подключения к серверу" << std::endl;
            return false;
        }
        
        connected = true;
        return true;
    }
    
    void send_message(const std::string& message) {
        if (connected && sock != -1) {
            std::string msg = message + "\n";
            send(sock, msg.c_str(), msg.length(), 0);
        }
    }
    
    void run() {
        if (!connect_to_server()) {
            return;
        }
        
        std::cout << "Подключено к серверу " << server_ip << ":" << server_port << std::endl;
        
        // Поток для приёма сообщений
        std::thread receiver([this]() {
            char buffer[BUFFER_SIZE];
            while (connected) {
                memset(buffer, 0, BUFFER_SIZE);
                ssize_t num_bytes = recv(sock, buffer, BUFFER_SIZE - 1, 0);
                
                if (num_bytes <= 0) {
                    if (num_bytes == 0) {
                        std::cout << "\nСервер закрыл соединение." << std::endl;
                    } else {
                        std::cout << "\nОшибка получения данных." << std::endl;
                    }
                    connected = false;
                    break;
                }
                
                buffer[num_bytes] = '\0';
                std::cout << buffer;
                
                // Если сервер ждёт ввод города
                std::string msg(buffer);
                if (msg.find("Город:") != std::string::npos) {
                    std::cout.flush();
                }
            }
        });
        
        // Основной поток для отправки сообщений
        std::string input;
        while (connected && std::getline(std::cin, input)) {
            if (input.empty()) continue;
            
            send_message(input);
            
            if (input == "/quit" || input == "exit") {
                break;
            }
        }
        
        connected = false;
        
        if (receiver.joinable()) {
            receiver.join();
        }
        
        std::cout << "Соединение закрыто." << std::endl;
    }
};

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Использование: " << argv[0] << " <IP> <порт>" << std::endl;
        return 1;
    }
    
    GameClient client(argv[1], atoi(argv[2]));
    client.run();
    
    return 0;
}