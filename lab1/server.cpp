#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cout << "Использование: " << argv[0] << " <IP для привязки>\n";
        return 1;
    }

    int server_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_socket < 0) {
        std::cerr << "Ошибка создания сокета\n";
        return 1;
    }

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;

    if (inet_aton(argv[1], &server_addr.sin_addr) == 0) {
        std::cerr << "Неверный формат IP адреса\n";
        return 1;
    }

    server_addr.sin_port = 0; 

    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Ошибка привязки сокета\n";
        return 1;
    }

    socklen_t len = sizeof(server_addr);
    if (getsockname(server_socket, (struct sockaddr*)&server_addr, &len) < 0) {
        std::cerr << "Ошибка получения информации о сокете\n";
        return 1;
    }

    std::cout << "Сервер запущен." << std::endl;
    std::cout << "IP: " << inet_ntoa(server_addr.sin_addr) << std::endl;
    std::cout << "Порт: " << ntohs(server_addr.sin_port) << std::endl;
    std::cout << "Ожидание данных...\n" << std::endl;

    while (true) {
        char buffer[1024];
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);

        int recv_len = recvfrom(server_socket, buffer, sizeof(buffer), 0,
                               (struct sockaddr*)&client_addr, &client_len);

        if (recv_len > 0) {
            buffer[recv_len] = '\0';
            
            try {
                int number = std::stoi(buffer);
                
                std::cout << "Получено от [" << inet_ntoa(client_addr.sin_addr) 
                          << ":" << ntohs(client_addr.sin_port) 
                          << "] число: " << number << std::endl;

                number *= 2; 
                std::string response = std::to_string(number);

                sendto(server_socket, response.c_str(), response.length(), 0,
                       (struct sockaddr*)&client_addr, client_len);
            } catch (...) {
                std::cerr << "Ошибка: получены не числовые данные: " << buffer << std::endl;
            }
        }
    }

    close(server_socket);
    return 0;
}