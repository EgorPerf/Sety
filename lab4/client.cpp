#include <iostream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cout << "Использование: " << argv[0] << " <IP> <порт>\n";
        return 1;
    }

    int client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0) return 1;

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(std::stoi(argv[2]));
    if (inet_aton(argv[1], &server_addr.sin_addr) == 0) return 1;

    if (connect(client_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) return 1;

    int number;
    std::cout << "Введите число (1-10): ";
    std::cin >> number;

    if (number < 1 || number > 10) {
        close(client_socket);
        return 1;
    }

    std::string message = std::to_string(number);
    
    // Цикл отправки с задержкой
    for(int i = 0; i < 10; i++) {
        send(client_socket, message.c_str(), message.length(), 0);
        std::cout << "Отправлено: " << number << " (пауза " << number << " сек...)\n";
        sleep(number); 
    }

    close(client_socket);
    return 0;
}