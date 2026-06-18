#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cout << "Использование: " << argv[0] << " <IP адрес> <порт>\n";
        return 1;
    }

    // Создаем UDP сокет
    int client_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (client_socket < 0) {
        std::cerr << "Ошибка создания сокета\n";
        return 1;
    }

    // Настраиваем адрес сервера
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(std::stoi(argv[2]));
    if (inet_aton(argv[1], &server_addr.sin_addr) == 0) {
        std::cerr << "Неверный IP адрес\n";
        return 1;
    }

    int i = 1;
    int count = 10;

    while (count > 0) {
        // Отправляем число
        std::string message = std::to_string(i);
        sendto(client_socket, message.c_str(), message.length(), 0,
               (struct sockaddr*)&server_addr, sizeof(server_addr));

        std::cout << "Отправлено: " << i << std::endl;

        // Получаем ответ
        char buffer[1024];
        socklen_t server_len = sizeof(server_addr);
        int recv_len = recvfrom(client_socket, buffer, sizeof(buffer), 0,
                               (struct sockaddr*)&server_addr, &server_len);

        if (recv_len > 0) {
            buffer[recv_len] = '\0';
            std::cout << "Получен ответ: " << buffer << std::endl;
        }

        sleep(i);
        count--;
	i++;
    }

    close(client_socket);
    return 0;
}
