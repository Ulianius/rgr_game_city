#include "cities_game.h"

volatile sig_atomic_t server_running = 1;

void signal_handler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        server_running = 0;
    }
}

std::string to_lower_utf8(const std::string& str) {
    std::string result;
    for (size_t i = 0; i < str.length(); ) {
        unsigned char c = str[i];
        if (c >= 'A' && c <= 'Z') {
            result += tolower(c);
            i++;
        }
        else if ((c == 0xD0 || c == 0xD1) && i + 1 < str.length()) {
            std::string letter = str.substr(i, 2);
            bool found = false;
            for (const auto& rl : RUSSIAN_LETTERS) {
                if (letter == rl.upper) {
                    result += rl.lower;
                    found = true;
                    break;
                }
            }
            if (!found) result += letter;
            i += 2;
        }
        else {
            result += str[i];
            i++;
        }
    }
    return result;
}

std::string get_last_letter(const std::string& city) {
    if (city.empty()) return "";
    std::string lower = to_lower_utf8(city);
    while (!lower.empty() && lower.back() == ' ') lower.pop_back();
    if (lower.empty()) return "";
    
    for (int i = lower.length() - 1; i >= 0; ) {
        unsigned char c = lower[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            std::string letter(1, tolower(c));
            if (letter != "ь" && letter != "ъ" && letter != "ы") return letter;
            i--;
        }
        else if (i >= 1 && (lower[i-1] == (char)0xD0 || lower[i-1] == (char)0xD1)) {
            std::string letter = lower.substr(i-1, 2);
            if (letter != "ь" && letter != "ъ" && letter != "ы") return letter;
            i -= 2;
        }
        else i--;
    }
    return "";
}

std::string get_first_letter(const std::string& city) {
    if (city.empty()) return "";
    std::string lower = to_lower_utf8(city);
    size_t i = 0;
    while (i < lower.length() && lower[i] == ' ') i++;
    if (i >= lower.length()) return "";
    
    unsigned char c = lower[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
        return std::string(1, tolower(c));
    if (i + 1 < lower.length() && (lower[i] == (char)0xD0 || lower[i] == (char)0xD1))
        return lower.substr(i, 2);
    return "";
}

bool is_valid_city(const std::string& city) {
    if (city.length() < 3) return false;
    
    std::string lower = to_lower_utf8(city);
    int vowels = 0, consonants = 0;
    int max_same = 1, cur_same = 1;
    int max_diff = 0, cur_diff = 0;
    std::string last_letter = "";
    char last_type = 0;
    
    for (size_t i = 0; i < lower.length(); ) {
        unsigned char c = lower[i];
        
        if (c == ' ' || c == '-') {
            cur_same = 1; cur_diff = 0; last_type = 0; last_letter = "";
            i++;
            continue;
        }
        
        bool is_vowel = false, is_consonant = false;
        std::string current_letter;
        
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            current_letter = std::string(1, tolower(c));
            char l = tolower(c);
            if (l == 'a' || l == 'e' || l == 'i' || l == 'o' || l == 'u' || l == 'y') {
                is_vowel = true; vowels++;
            } else {
                is_consonant = true; consonants++;
            }
            i++;
        }
        else if (i + 1 < lower.length() && (lower[i] == (char)0xD0 || lower[i] == (char)0xD1)) {
            current_letter = lower.substr(i, 2);
            bool is_russian = false, is_soft = false;
            
            for (const auto& rl : RUSSIAN_LETTERS) {
                if (current_letter == rl.lower || current_letter == rl.upper) {
                    is_russian = true;
                    is_vowel = rl.is_vowel;
                    is_soft = rl.is_soft_sign;
                    break;
                }
            }
            
            if (!is_russian) return false;
            
            for (const auto& rl : RUSSIAN_LETTERS) {
                if (current_letter == rl.upper) {
                    current_letter = rl.lower;
                    break;
                }
            }
            
            if (is_vowel) { vowels++; }
            else if (!is_soft) { is_consonant = true; consonants++; }
            i += 2;
        }
        else return false;
        
        if (is_consonant) {
            if (current_letter == last_letter) {
                cur_same++;
                if (cur_same > max_same) max_same = cur_same;
            } else { cur_same = 1; }
            
            if (last_type == 'c') {
                cur_diff++;
                if (cur_diff > max_diff) max_diff = cur_diff;
            } else { cur_diff = 1; }
            last_type = 'c';
        } else if (is_vowel) {
            cur_same = 1; cur_diff = 0; last_type = 'v';
        }
        
        last_letter = current_letter;
    }
    
    return vowels >= 1 && consonants >= 1 && max_same <= 2 && max_diff <= 3;
}

Logger::Logger(const std::string& fname) : filename(fname) {}

std::string Logger::get_current_time() {
    time_t now = time(nullptr);
    char time_str[100];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return std::string(time_str);
}

void Logger::write(const std::string& message) {
    std::lock_guard<std::mutex> lock(log_mutex);
    FILE* file = fopen(filename.c_str(), "a");
    if (file) {
        fprintf(file, "[%s] %s\n", get_current_time().c_str(), message.c_str());
        fclose(file);
    }
}

void Logger::write_header(int port) {
    FILE* file = fopen(filename.c_str(), "w");
    if (file) {
        std::string time_str = get_current_time();
        fprintf(file, "=== ГОРОДА - СЕРВЕР ЗАПУЩЕН ===\n");
        fprintf(file, "Время: %s\n", time_str.c_str());
        fprintf(file, "Порт: %d\n", port);
        fprintf(file, "================================\n\n");
        fclose(file); 
    }
}

GameState::GameState() : last_city(""), last_letter(""), current_player_index(0), game_active(false) {}

bool GameState::is_active() { std::lock_guard<std::mutex> lock(state_mutex); return game_active; }
void GameState::set_active(bool active) { std::lock_guard<std::mutex> lock(state_mutex); game_active = active; }
std::string GameState::get_last_city() { std::lock_guard<std::mutex> lock(state_mutex); return last_city; }
std::string GameState::get_last_letter() { std::lock_guard<std::mutex> lock(state_mutex); return last_letter; }
void GameState::set_last_city(const std::string& city) { std::lock_guard<std::mutex> lock(state_mutex); last_city = city; }
void GameState::set_last_letter(const std::string& letter) { std::lock_guard<std::mutex> lock(state_mutex); last_letter = letter; }
void GameState::add_to_used(const std::string& city_lower) { std::lock_guard<std::mutex> lock(state_mutex); used_cities.insert(city_lower); }
bool GameState::is_city_used(const std::string& city_lower) { std::lock_guard<std::mutex> lock(state_mutex); return used_cities.count(city_lower) > 0; }

void GameState::set_players(const std::vector<int>& player_list) {
    std::lock_guard<std::mutex> lock(state_mutex);
    players = player_list;
    current_player_index = 0;
}

void GameState::add_player(int player_id) {
    std::lock_guard<std::mutex> lock(state_mutex);
    players.push_back(player_id);
}

void GameState::remove_player(int player_id) {
    std::lock_guard<std::mutex> lock(state_mutex);
    auto it = std::find(players.begin(), players.end(), player_id);
    if (it != players.end()) {
        players.erase(it);
        if (current_player_index >= (int)players.size() && players.size() > 0)
            current_player_index = 0;
    }
}

int GameState::get_current_player() {
    std::lock_guard<std::mutex> lock(state_mutex);
    return players.empty() ? -1 : players[current_player_index];
}

void GameState::next_player() {
    std::lock_guard<std::mutex> lock(state_mutex);
    if (!players.empty())
        current_player_index = (current_player_index + 1) % players.size();
}

int GameState::get_players_count() { std::lock_guard<std::mutex> lock(state_mutex); return players.size(); }

void GameState::restart() {
    std::lock_guard<std::mutex> lock(state_mutex);
    last_city = "";
    last_letter = "";
    used_cities.clear();
    if (!players.empty()) current_player_index = 0;
    game_active = true;
}

void GameState::reset() {
    std::lock_guard<std::mutex> lock(state_mutex);
    last_city = "";
    last_letter = "";
    used_cities.clear();
    players.clear();
    current_player_index = 0;
    game_active = false;
}

Socket::Socket() : sock_fd(-1) {}
Socket::~Socket() { if (sock_fd != -1) close(sock_fd); }
bool Socket::create() { sock_fd = socket(AF_INET, SOCK_STREAM, 0); return sock_fd >= 0; }

bool Socket::bind(int port) {
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    int opt = 1;
    setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    return ::bind(sock_fd, (struct sockaddr*)&addr, sizeof(addr)) >= 0;
}

bool Socket::listen(int backlog) { return ::listen(sock_fd, backlog) >= 0; }

int Socket::accept(struct sockaddr_in& client_addr) {
    socklen_t length = sizeof(client_addr);
    return ::accept(sock_fd, (struct sockaddr*)&client_addr, &length);
}

Client::Client(int sock, int client_id) : socket_fd(sock), id(client_id), in_game(false), connected(true) {
    name = "Player_" + std::to_string(id);
}

Client::~Client() { disconnect(); }
int Client::get_socket() const { return socket_fd; }
int Client::get_id() const { return id; }
std::string Client::get_name() const { return name; }
bool Client::is_in_game() const { return in_game; }
bool Client::is_connected() const { return connected; }
void Client::set_in_game(bool ig) { in_game = ig; }

void Client::disconnect() {
    connected = false;
    if (socket_fd != -1) { close(socket_fd); socket_fd = -1; }
}

void Client::send_message(const std::string& message) {
    if (connected && socket_fd != -1)
        send(socket_fd, message.c_str(), message.length(), 0);
}