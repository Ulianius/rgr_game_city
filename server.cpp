#include "cities_game.h"

GameServer::GameServer() : logger(LOG_FILE), next_client_id(0) {}

GameServer::~GameServer() {
    std::lock_guard<std::mutex> lock(server_mutex);
    for (auto& pair : clients) delete pair.second;
    clients.clear();
}

void GameServer::broadcast_to_all(const std::string& message, int exclude_id) {
    std::lock_guard<std::mutex> lock(server_mutex);
    for (auto& pair : clients)
        if (pair.first != exclude_id && pair.second->is_connected())
            pair.second->send_message(message);
}

void GameServer::broadcast_to_game(const std::string& message, int exclude_id) {
    std::lock_guard<std::mutex> lock(server_mutex);
    for (auto& pair : clients)
        if (pair.second->is_in_game() && pair.first != exclude_id && pair.second->is_connected())
            pair.second->send_message(message);
}

void GameServer::log_event(const std::string& event) {
    logger.write(event);
    std::cout << event << std::endl;
}

void GameServer::cleanup_client(int client_id) {
    if (clients.count(client_id)) {
        delete clients[client_id];
        clients.erase(client_id);
        game_state.remove_player(client_id);
    }
}

void GameServer::check_game_after_disconnect() {
    if (game_state.is_active() && game_state.get_players_count() < 2) {
        broadcast_to_game("Игра окончена. Недостаточно игроков.\n");
        game_state.set_active(false);
        game_state.reset();
        log_event("Игра завершена из-за нехватки игроков");
    }
}

void GameServer::notify_current_player() {
    int current_id = game_state.get_current_player();
    if (current_id != -1 && clients.count(current_id) && clients[current_id]->is_connected()) {
        std::stringstream msg;
        msg << "\nВаш ход!\n";
        if (!game_state.get_last_city().empty()) {
            msg << "Последний город: " << game_state.get_last_city() << "\n";
            msg << "Нужна буква: " << game_state.get_last_letter() << "\n";
        } else {
            msg << "Начинайте игру! Назовите любой город.\n";
        }
        msg << "Город: ";
        clients[current_id]->send_message(msg.str());
    }
}

void GameServer::process_city(Client* client, const std::string& city_str) {
    std::string city = city_str;
    size_t start = city.find_first_not_of(" \t\n\r");
    size_t end = city.find_last_not_of(" \t\n\r");
    
    if (start == std::string::npos) {
        client->send_message("Ошибка: Пустое название!\nГород: ");
        return;
    }
    city = city.substr(start, end - start + 1);
    
    if (game_state.get_current_player() != client->get_id()) {
        client->send_message("Не ваш ход!\n");
        return;
    }
    
    if (!is_valid_city(city)) {
        client->send_message("Ошибка: Некорректное название!\nГород: ");
        return;
    }
    
    std::string city_lower = to_lower_utf8(city);
    if (game_state.is_city_used(city_lower)) {
        client->send_message("Ошибка: Город '" + city + "' уже был!\nГород: ");
        return;
    }
    
    if (!game_state.get_last_city().empty()) {
        if (get_first_letter(city) != game_state.get_last_letter()) {
            std::stringstream err;
            err << "Ошибка: Город должен начинаться на '" << game_state.get_last_letter() << "'\nГород: ";
            client->send_message(err.str());
            return;
        }
    }
    
    client->send_message("Город '" + city + "' принят!\n");
    log_event(client->get_name() + " назвал: " + city);
    
    game_state.add_to_used(city_lower);
    game_state.set_last_city(city);
    std::string last_letter = get_last_letter(city);
    
    if (last_letter.empty()) {
        game_state.set_last_letter("");
        broadcast_to_game("\n" + client->get_name() + " назвал: " + city + "\n");
        broadcast_to_game("Игра окончена! Победитель: " + client->get_name() + "!\n");
        game_state.set_active(false);
        return;
    }
    
    game_state.set_last_letter(last_letter);
    broadcast_to_game("\n" + client->get_name() + " назвал: " + city + "\n");
    broadcast_to_game("Следующая буква: " + last_letter + "\n");
    
    game_state.next_player();
    notify_current_player();
}

void GameServer::handle_client(Client* client) {
    char buffer[BUFFER_SIZE];
    ssize_t num_bytes;
    
    std::stringstream welcome;
    welcome << "\nДобро пожаловать в игру 'Города'!\n"
            << "Ваш ID: " << client->get_id() << "\n"
            << "Команды: /join, /start, /chat, /restart, /quit\n\n";
    client->send_message(welcome.str());
    
    while ((num_bytes = recv(client->get_socket(), buffer, BUFFER_SIZE - 1, 0)) > 0) {
        buffer[num_bytes] = '\0';
        std::string input(buffer);
        input.erase(std::remove(input.begin(), input.end(), '\n'), input.end());
        input.erase(std::remove(input.begin(), input.end(), '\r'), input.end());
        if (input.empty()) continue;
        
        if (input == "/quit") break;
        
        if (input == "/join") {
            if (!client->is_in_game()) {
                client->set_in_game(true);
                game_state.add_player(client->get_id());
                client->send_message("Вы в игре!\n");
                broadcast_to_game(client->get_name() + " присоединился. Игроков: " + 
                                 std::to_string(game_state.get_players_count()) + "\n");
            } else client->send_message("Вы уже в игре!\n");
            continue;
        }
        
        if (input == "/start") {
            if (game_state.get_players_count() >= 2 && !game_state.is_active()) {
                game_state.set_active(true);
                game_state.restart();
                std::vector<int> players;
                for (auto& pair : clients)
                    if (pair.second->is_in_game() && pair.second->is_connected())
                        players.push_back(pair.first);
                game_state.set_players(players);
                broadcast_to_game("Игра началась!\n");
                notify_current_player();
            } else client->send_message("Нужно минимум 2 игрока!\n");
            continue;
        }
        
        if (input == "/restart") {
            if (game_state.get_players_count() >= 2) {
                game_state.restart();
                broadcast_to_game("Игра перезапущена!\n");
                notify_current_player();
            } else client->send_message("Недостаточно игроков!\n");
            continue;
        }
        
        if (input.substr(0, 5) == "/chat") {
            std::string msg = input.substr(5);
            if (!msg.empty() && msg[0] == ' ') msg = msg.substr(1);
            if (!msg.empty()) {
                broadcast_to_all("[Чат] " + client->get_name() + ": " + msg + "\n");
            }
            continue;
        }
        
        if (game_state.is_active() && client->is_in_game())
            process_city(client, input);
        else if (!game_state.is_active())
            client->send_message("Игра не началась. /join и /start\n");
        else
            client->send_message("Вы не в игре. /join\n");
    }
    
    log_event(client->get_name() + " отключился");
    
    bool was_in_game = client->is_in_game();
    
    {
        std::lock_guard<std::mutex> lock(server_mutex);
        cleanup_client(client->get_id());
    }
    
    if (was_in_game) {
        broadcast_to_game(client->get_name() + " покинул игру!\n");
        check_game_after_disconnect();
    }
}

bool GameServer::start(int port) {
    if (!main_socket.create() || !main_socket.bind(port) || !main_socket.listen(MAX_CLIENTS)) {
        std::cerr << "Ошибка запуска сервера\n";
        return false;
    }
    logger.write_header(port);
    std::cout << "Сервер запущен на порту " << port << "\n";
    return true;
}

void GameServer::run() {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    while (server_running) {
        struct sockaddr_in client_addr;
        int client_socket = main_socket.accept(client_addr);
        if (client_socket < 0) continue;
        
        std::lock_guard<std::mutex> lock(server_mutex);
        int client_id = next_client_id++;
        Client* client = new Client(client_socket, client_id);
        clients[client_id] = client;
        
        std::cout << "Клиент #" << client_id << " подключился\n";
        
        std::thread(&GameServer::handle_client, this, client).detach();
    }
}
int main() {
    GameServer server;
    if (server.start(DEFAULT_PORT)) server.run();
    return 0;
}