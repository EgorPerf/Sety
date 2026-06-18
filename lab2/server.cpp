#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

// Обработчик сигнала SIGCHLD для уборки "зомби-процессов"
void sigchld_handler(int s) {
    // waitpid с опцией WNOHANG не блокирует родителя, если нет завершенных детей
    while(waitpid(-1, NULL, WNOHANG) > 0);
}

int main() {
    // 1. Настройка обработчика сигналов (убираем зомби)
    struct sigaction sa;
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    // 2. Создаем TCP сокет
    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        perror("socket");
        return 1;
    }

    // 3. Настраиваем адрес
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = 0; // 0 означает, что ОС сама выберет свободный порт

    // 4. Привязываем сокет (bind)
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        return 1;
    }

    // 5. Узнаем, какой порт нам выдала система (getsockname)
    socklen_t len = sizeof(server_addr);
    if (getsockname(server_socket, (struct sockaddr*)&server_addr, &len) < 0) {
        perror("getsockname");
        return 1;
    }

    std::cout << ">>> Сервер запущен. Порт: " << ntohs(server_addr.sin_port) << " <<<\n";

    // 6. Слушаем
    listen(server_socket, 5);

    while (true) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);

        // Принимаем соединение
        int client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_len);
        if (client_socket < 0) {
            perror("accept");
            continue;
        }

        // 7. Мультипроцессная обработка (fork)
        pid_t pid = fork();

        if (pid < 0) {
            perror("fork");
            close(client_socket);
        }
        else if (pid == 0) { 
            // --- ЭТО ДОЧЕРНИЙ ПРОЦЕСС ---
            close(server_socket); // Ребенку не нужен слушающий сокет

            std::cout << "[Клиент подключен] " << inet_ntoa(client_addr.sin_addr) << "\n";

            char buffer[1024];
            while (true) {
                memset(buffer, 0, sizeof(buffer));
                int recv_size = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
                
                if (recv_size <= 0) {
                    // Клиент отключился или ошибка
                    break; 
                }

                std::cout << "PID процесса " << getpid() 
                          << " | Получено число: " << buffer << std::endl;
            }

            std::cout << "[Клиент отключен] PID " << getpid() << " завершает работу.\n";
            close(client_socket);
            exit(0); // Важно: завершаем дочерний процесс
        }
        else {
            // --- ЭТО РОДИТЕЛЬСКИЙ ПРОЦЕСС ---
            close(client_socket); // Родителю не нужен сокет клиента (им занимается ребенок)
            // Мы сразу идем ждать нового клиента (while true)
        }
    }

    return 0;
}