#include <iostream>
#include <string>
#include <cstring>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>

struct ChatMessage {
    char nickname[32];
    char text[992];
};

void receive_messages(int sockfd) {
    ChatMessage msg;
    struct sockaddr_in server_addr;
    socklen_t len = sizeof(server_addr);
    while (true) {
        memset(&msg, 0, sizeof(msg));
        int n = recvfrom(sockfd, &msg, sizeof(msg), MSG_WAITALL, (struct sockaddr *)&server_addr, &len);
        if (n > 0) {
            if (strcmp(msg.text, "/CMD_CLEAR") == 0) {
                std::cout << "\033[2J\033[1;1H" << std::flush;
            } else {
                std::cout << "\n[" << msg.nickname << "]: " << msg.text << "\n> " << std::flush;
            }
        }
    }
}

int main() {
    int sockfd;
    struct sockaddr_in server_addr;
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0) return 1;

    std::string server_ip;
    std::cout << "Введите IP сервера: ";
    std::getline(std::cin, server_ip);

    int server_port;
    std::cout << "Введите порт сервера: ";
    std::cin >> server_port;
    std::cin.ignore();

    std::string nickname;
    std::cout << "Введите ваше имя: ";
    std::getline(std::cin, nickname);

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);
    server_addr.sin_addr.s_addr = inet_addr(server_ip.c_str()); 

    std::cout << " Доступные команды \n/users - список онлайн\n/msg ИМЯ ТЕКСТ - личное сообщение\n/delete - удалить сообщение\n/quit (exit) - выход\n";

    ChatMessage msg;
    memset(&msg, 0, sizeof(msg));
    strncpy(msg.nickname, nickname.c_str(), 31);
    strncpy(msg.text, "присоединился к чату", 991);

    sendto(sockfd, &msg, sizeof(msg), MSG_CONFIRM, (const struct sockaddr *)&server_addr, sizeof(server_addr));

    std::thread(receive_messages, sockfd).detach();

    std::string input;
    bool delete_mode = false;

    while (true) {
        std::cout << "> ";
        std::getline(std::cin, input);

        if (input == "/quit" || input == "exit" || input == "quit") {
            memset(msg.text, 0, sizeof(msg.text));
            strncpy(msg.text, input.c_str(), 991);
            sendto(sockfd, &msg, sizeof(msg), MSG_CONFIRM, (const struct sockaddr *)&server_addr, sizeof(server_addr));
            break;
        }

        if (!input.empty()) {
            if (delete_mode) {
                input = "/rm " + input;
                delete_mode = false;
            } else if (input == "/delete") {
                delete_mode = true;
            }

            memset(msg.text, 0, sizeof(msg.text));
            strncpy(msg.text, input.c_str(), 991);
            sendto(sockfd, &msg, sizeof(msg), MSG_CONFIRM, (const struct sockaddr *)&server_addr, sizeof(server_addr));
        }
    }
    close(sockfd);
    return 0;
}