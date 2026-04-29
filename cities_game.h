#ifndef CITIES_GAME_H
#define CITIES_GAME_H

#include <iostream>
#include <string>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <ctime>
#include <mutex>
#include <thread>
#include <vector>
#include <sstream>
#include <map>
#include <set>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>

#define BUFFER_SIZE 512
#define DEFAULT_PORT 8888
#define MAX_CLIENTS 10
#define LOG_FILE "cities_game.log"

extern volatile sig_atomic_t server_running;
void signal_handler(int sig);

struct RussianLetter {
    std::string upper;
    std::string lower;
    bool is_soft_sign;
    bool is_vowel;
};

const RussianLetter RUSSIAN_LETTERS[] = {
    {"А", "а", false, true},   {"Б", "б", false, false},  {"В", "в", false, false},
    {"Г", "г", false, false},  {"Д", "д", false, false},  {"Е", "е", false, true},
    {"Ё", "ё", false, true},   {"Ж", "ж", false, false},  {"З", "з", false, false},
    {"И", "и", false, true},   {"Й", "й", false, false},  {"К", "к", false, false},
    {"Л", "л", false, false},  {"М", "м", false, false},  {"Н", "н", false, false},
    {"О", "о", false, true},   {"П", "п", false, false},  {"Р", "р", false, false},
    {"С", "с", false, false},  {"Т", "т", false, false},  {"У", "у", false, true},
    {"Ф", "ф", false, false},  {"Х", "х", false, false},  {"Ц", "ц", false, false},
    {"Ч", "ч", false, false},  {"Ш", "ш", false, false},  {"Щ", "щ", false, false},
    {"Ъ", "ъ", true, false},   {"Ы", "ы", false, true},   {"Ь", "ь", true, false},
    {"Э", "э", false, true},   {"Ю", "ю", false, true},   {"Я", "я", false, true}
};
std::string to_lower_utf8(const std::string& str);
std::string get_last_letter(const std::string& city);
std::string get_first_letter(const std::string& city);
bool is_valid_city(const std::string& city);

class Logger {
private:
    std::string filename;
    std::mutex log_mutex;
    std::string get_current_time();
public:
    Logger(const std::string& fname);
    void write(const std::string& message);
    void write_header(int port);
};

class GameState {
private:
    std::string last_city;
    std::string last_letter;
    std::set<std::string> used_cities;
    std::vector<int> players;
    int current_player_index;
    bool game_active;
    std::mutex state_mutex;
public:
    GameState();
    bool is_active();
    void set_active(bool active);
    std::string get_last_city();
    std::string get_last_letter();
    void set_last_city(const std::string& city);
    void set_last_letter(const std::string& letter);
    void add_to_used(const std::string& city_lower);
    bool is_city_used(const std::string& city_lower);
    void set_players(const std::vector<int>& player_list);
    void add_player(int player_id);
    void remove_player(int player_id);
    int get_current_player();
    void next_player();
    int get_players_count();
    void restart();
    void reset();
};

class Socket {
private:
    int sock_fd;
public:
    Socket();
    ~Socket();
    bool create();
    bool bind(int port);
    bool listen(int backlog);
    int accept(struct sockaddr_in& client_addr);
};
class Client {
private:
    int socket_fd;
    int id;
    std::string name;
    bool in_game;
    bool connected;
public:
    Client(int sock, int client_id);
    ~Client();
    int get_socket() const;
    int get_id() const;
    std::string get_name() const;
    bool is_in_game() const;
    bool is_connected() const;
    void set_in_game(bool ig);
    void disconnect();
    void send_message(const std::string& message);
};

class GameServer {
private:
    Socket main_socket;
    Logger logger;
    std::mutex server_mutex;
    std::map<int, Client*> clients;
    GameState game_state;
    int next_client_id;
    
    void broadcast_to_all(const std::string& message, int exclude_id = -1);
    void broadcast_to_game(const std::string& message, int exclude_id = -1);
    void log_event(const std::string& event);
    void cleanup_client(int client_id);
    void notify_current_player();
    void process_city(Client* client, const std::string& city_str);
    void handle_client(Client* client);
    void check_game_after_disconnect();
    
public:
    GameServer();
    ~GameServer();
    bool start(int port = DEFAULT_PORT);
    void run();
};

#endif