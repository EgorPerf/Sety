#include <iostream>
#include <vector>
#include <cstring>
#include <arpa/inet.h>
#include <unistd.h>
#include <algorithm>
#include <thread>
#include <mutex>
#include <chrono>
#include <string>
#include <fstream>

#define TIMEOUT_SEC 300

struct ChatMessage {
    char nickname[32];
    char text[992];
};

struct Client {
    struct sockaddr_in addr;
    std::chrono::steady_clock::time_point last_active;
    char nickname[32];

    bool operator==(const Client& other) const {
        return addr.sin_addr.s_addr == other.addr.sin_addr.s_addr &&
               addr.sin_port == other.addr.sin_port;
    }
};

std::vector<Client> clients;
std::vector<ChatMessage> history;
std::mutex clients_mutex;
std::mutex history_mutex;
std::string current_log_file;

void send_to_client(int sockfd, const struct sockaddr_in& addr, const char* sender_nick, const char* text) {
    ChatMessage msg;
    memset(&msg, 0, sizeof(msg));
    strncpy(msg.nickname, sender_nick, 31);
    strncpy(msg.text, text, 991);
    sendto(sockfd, &msg, sizeof(msg), MSG_CONFIRM, (const struct sockaddr *)&addr, sizeof(addr));
}

void save_message(ChatMessage msg) {
    std::lock_guard<std::mutex> lock(history_mutex);
    history.push_back(msg);
    std::ofstream ofs(current_log_file, std::ios::binary | std::ios::app);
    if (ofs.is_open()) {
        ofs.write(reinterpret_cast<char*>(&msg), sizeof(ChatMessage));
        ofs.close();
    }
}

void load_history(std::string filename) {
    std::ifstream ifs(filename, std::ios::binary);
    if (ifs.is_open()) {
        ChatMessage msg;
        while (ifs.read(reinterpret_cast<char*>(&msg), sizeof(ChatMessage))) {
            history.push_back(msg);
        }
        ifs.close();
        std::cout << "[Сервер] Загружено сообщений: " << history.size() << "\n";
    } else {
        std::cout << "[Сервер] Файл не найден, будет создан новый.\n";
    }
}

void broadcast_message(int sockfd, ChatMessage msg, Client sender) {
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (const auto& client : clients) {
        if (!(client == sender)) {
            sendto(sockfd, &msg, sizeof(ChatMessage), MSG_CONFIRM, 
                   (const struct sockaddr *)&client.addr, sizeof(client.addr));
        }
    }
}

void cleanup_inactive_clients() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(10));
        std::lock_guard<std::mutex> lock(clients_mutex);
        auto now = std::chrono::steady_clock::now();
        clients.erase(std::remove_if(clients.begin(), clients.end(),
            [now](const Client& c) {
                return std::chrono::duration_cast<std::chrono::seconds>(now - c.last_active).count() > TIMEOUT_SEC;
            }), clients.end());
    }
}

int main() {
    int choice;
    std::cout << "1. Начать новый чат\n2. Загрузить историю из файла\nВыбор: ";
    std::cin >> choice;

    if (choice == 2) {
        std::cout << "Введите имя файла: ";
        std::cin >> current_log_file;
        load_history(current_log_file);
    } else {
        std::cout << "Введите имя для нового файла лога: ";
        std::cin >> current_log_file;
    }

    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) return 1;

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(0); 

    if (bind(sockfd, (const struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        close(sockfd);
        return 1;
    }

    socklen_t s_len = sizeof(server_addr);
    if (getsockname(sockfd, (struct sockaddr *)&server_addr, &s_len) == -1) {
        close(sockfd);
        return 1;
    }

    std::cout << "[Сервер] Работает на порту " << ntohs(server_addr.sin_port) << "\n";
    std::thread cleanup_thread(cleanup_inactive_clients);
    cleanup_thread.detach();

    ChatMessage buffer_msg;
    while (true) {
        socklen_t len = sizeof(client_addr);
        memset(&buffer_msg, 0, sizeof(buffer_msg));
        int n = recvfrom(sockfd, &buffer_msg, sizeof(buffer_msg), MSG_WAITALL, (struct sockaddr *)&client_addr, &len);
        
        if (n == sizeof(ChatMessage)) {
            Client current_client = {client_addr, std::chrono::steady_clock::now(), ""};
            strncpy(current_client.nickname, buffer_msg.nickname, 31);

            bool is_new = false;
            {
                std::lock_guard<std::mutex> lock(clients_mutex);
                auto it = std::find(clients.begin(), clients.end(), current_client);
                if (it == clients.end()) {
                    clients.push_back(current_client);
                    is_new = true;
                    std::cout << "[Сервер] Подключился: " << current_client.nickname << "\n";
                } else {
                    it->last_active = current_client.last_active;
                }
            }

            if (is_new) {
                std::lock_guard<std::mutex> lock(history_mutex);
                for (const auto& h_msg : history) {
                    sendto(sockfd, &h_msg, sizeof(ChatMessage), MSG_CONFIRM, (const struct sockaddr *)&client_addr, len);
                }
            }

            std::string text_str(buffer_msg.text);
            
            if (text_str == "/quit" || text_str == "exit" || text_str == "quit") {
                std::lock_guard<std::mutex> lock(clients_mutex);
                clients.erase(std::remove(clients.begin(), clients.end(), current_client), clients.end());
                std::cout << "[Сервер] Отключился: " << current_client.nickname << "\n";
            } else if (text_str == "/users") {
                std::string user_list = "Онлайн: ";
                std::lock_guard<std::mutex> lock(clients_mutex);
                for (size_t i = 0; i < clients.size(); ++i) {
                    user_list += clients[i].nickname;
                    if (i < clients.size() - 1) user_list += " | ";
                }
                send_to_client(sockfd, client_addr, "Сервер", user_list.c_str());
            } else if (text_str == "/delete") {
                std::string list = "Ваши сообщения:\n";
                std::lock_guard<std::mutex> lock(history_mutex);
                for (size_t i = 0; i < history.size(); ++i) {
                    if (strcmp(history[i].nickname, current_client.nickname) == 0) {
                        std::string line = std::to_string(i) + ". " + history[i].text + "\n";
                        if (list.length() + line.length() < 900) {
                            list += line;
                        }
                    }
                }
                list += "Введите номер сообщения для удаления:";
                send_to_client(sockfd, client_addr, "Сервер", list.c_str());
            } else if (text_str.rfind("/rm ", 0) == 0) {
                try {
                    size_t id = std::stoi(text_str.substr(4));
                    bool deleted = false;
                    {
                        std::lock_guard<std::mutex> lock(history_mutex);
                        if (id < history.size() && strcmp(history[id].nickname, current_client.nickname) == 0) {
                            history.erase(history.begin() + id);
                            deleted = true;
                            std::ofstream ofs(current_log_file, std::ios::binary | std::ios::trunc);
                            for (const auto& h_msg : history) {
                                ofs.write(reinterpret_cast<const char*>(&h_msg), sizeof(ChatMessage));
                            }
                        }
                    }
                    if (deleted) {
                        ChatMessage clear_msg;
                        memset(&clear_msg, 0, sizeof(clear_msg));
                        strncpy(clear_msg.nickname, "Сервер", 31);
                        strncpy(clear_msg.text, "/CMD_CLEAR", 991);
                        
                        std::lock_guard<std::mutex> c_lock(clients_mutex);
                        std::lock_guard<std::mutex> h_lock(history_mutex);
                        for (const auto& c : clients) {
                            sendto(sockfd, &clear_msg, sizeof(ChatMessage), MSG_CONFIRM, (const struct sockaddr *)&c.addr, sizeof(c.addr));
                            for (const auto& h_msg : history) {
                                sendto(sockfd, &h_msg, sizeof(ChatMessage), MSG_CONFIRM, (const struct sockaddr *)&c.addr, sizeof(c.addr));
                            }
                        }
                    }
                } catch (...) {}
            } else if (text_str.rfind("/msg ", 0) == 0) {
                size_t space_pos = text_str.find(' ', 5);
                if (space_pos != std::string::npos) {
                    std::string target_nick = text_str.substr(5, space_pos - 5);
                    
                    if (target_nick == current_client.nickname) {
                        send_to_client(sockfd, client_addr, "Сервер", "Вы не можете отправить сообщение самому себе");
                    } else {
                        std::string priv_msg = "[ЛС] " + text_str.substr(space_pos + 1);
                        bool found = false;
                        
                        std::lock_guard<std::mutex> lock(clients_mutex);
                        for (const auto& c : clients) {
                            if (target_nick == c.nickname) {
                                send_to_client(sockfd, c.addr, buffer_msg.nickname, priv_msg.c_str());
                                found = true;
                                break;
                            }
                        }
                        if (!found) {
                            send_to_client(sockfd, client_addr, "Сервер", "Пользователь не найден");
                        }
                    }
                }
            } else {
                save_message(buffer_msg);
                std::cout << "[" << buffer_msg.nickname << "]: " << buffer_msg.text << "\n";
                std::thread(broadcast_message, sockfd, buffer_msg, current_client).detach();
            }
        }
    }
    close(sockfd);
    return 0;
}