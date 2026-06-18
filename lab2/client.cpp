#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

int main(int argc, char* argv[]) {
    // Проверка аргументов командной строки
    if (argc != 3) {
        std::cout << "Использование: " << argv[0] << " <IP адрес> <порт>\n";
        return 1;
    }

    int port = std::stoi(argv[2]);
    const char* ip = argv[1];

    // 1. Создание сокета
    int client_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (client_socket < 0) {
        std::cerr << "Ошибка создания сокета\n";
        return 1;
    }

    // 2. Настройка адреса сервера
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    if (inet_aton(ip, &server_addr.sin_addr) == 0) {
        std::cerr << "Неверный IP адрес\n";
        return 1;
    }

    // 3. Подключение
    if (connect(client_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Ошибка подключения к серверу\n";
        return 1;
    }

    // 4. Ввод данных пользователем
    int i_val;
    std::cout << "Введите число i (для отправки и задержки в секундах): ";
    std::cin >> i_val;

    if (i_val <= 0) {
        std::cout << "Число должно быть положительным! Устанавливаю i=1.\n";
        i_val = 1;
    }

    // 5. Цикл отправки (например, 10 раз)
    int repeat_count = 10;
    
    for(int k = 1; k <= repeat_count; k++) {
        std::string message = std::to_string(i_val);
        
        // Отправка
        ssize_t sent = send(client_socket, message.c_str(), message.length(), 0);
        
        if (sent < 0) {
            std::cerr << "Ошибка отправки\n";
            break;
        }

        std::cout << "[" << k << "/" << repeat_count << "] " 
                  << "Отправлено: " << i_val 
                  << ". Жду " << i_val << " сек...\n";
        
        sleep(i_val); // Задержка i секунд
    }

    std::cout << "Цикл завершен. Отключаюсь.\n";
    close(client_socket);
    return 0;
}