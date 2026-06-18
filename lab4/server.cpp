#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <map>
#include <vector>

int main() {
    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) return 1;

    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)); // Разрешаем быстрый перезапуск порта

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = 0; // 0 = ОС сама выберет свободный порт

    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) return 1;

    socklen_t len = sizeof(server_addr);
    if (getsockname(server_socket, (struct sockaddr*)&server_addr, &len) < 0) return 1;

    std::cout << "Порт сервера: " << ntohs(server_addr.sin_port) << std::endl;

    listen(server_socket, 5);

    // Словарь: дескриптор сокета -> строка "IP:Порт"
    std::map<int, std::string> active_clients;
    active_clients[server_socket] = "SERVER";

    while (true) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        
        int max_fd = server_socket;
        for (const auto& client : active_clients) {
            FD_SET(client.first, &read_fds);
            if (client.first > max_fd) max_fd = client.first;
        }

        // Блокируемся до появления данных на любом из активных сокетов
        if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) < 0) break;

        std::vector<int> sockets_to_remove;
        
        for (const auto& client : active_clients) {
            int socket_fd = client.first;

            // Если на сокете есть активность
            if (FD_ISSET(socket_fd, &read_fds)) {
                if (socket_fd == server_socket) {
                    // --- Новое подключение ---
                    sockaddr_in client_addr{};
                    socklen_t client_len = sizeof(client_addr);
                    int client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_len);
                    
                    if (client_socket < 0) continue;

                    std::string client_info = std::string(inet_ntoa(client_addr.sin_addr)) + ":" + std::to_string(ntohs(client_addr.sin_port));
                    std::cout << "[+] Подключен: " << client_info << std::endl;
                    active_clients[client_socket] = client_info;
                } else {
                    // --- Данные от клиента ---
                    char buffer[1024];
                    int recv_size = recv(socket_fd, buffer, sizeof(buffer) - 1, 0);

                    if (recv_size <= 0) {
                        std::cout << "[-] Отключен: " << active_clients[socket_fd] << std::endl;
                        sockets_to_remove.push_back(socket_fd);
                    } else {
                        buffer[recv_size] = '\0';
                        std::cout << "От [" << active_clients[socket_fd] << "]: " << buffer << std::endl;
                    }
                }
            }
        }

        // Очистка отключившихся клиентов
        for (int socket_fd : sockets_to_remove) {
            close(socket_fd);
            active_clients.erase(socket_fd);
        }
    }

    for (const auto& client : active_clients) close(client.first);
    return 0;
}