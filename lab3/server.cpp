#include <iostream>
#include <fstream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>

// Мьютекс для общего файла
pthread_mutex_t file_mutex = PTHREAD_MUTEX_INITIALIZER;

struct ClientData {
    int socket;
    std::string address;
    int port;
};

// Потокобезопасная запись
void writeToFile(const std::string& data, const std::string& clientInfo) {
    pthread_mutex_lock(&file_mutex);
    std::ofstream file("server_log.txt", std::ios::app);
    if (file.is_open()) {
        file << clientInfo << " -> " << data << std::endl;
        file.close();
    }
    pthread_mutex_unlock(&file_mutex);
}

// Поток клиента
void* handleClient(void* arg) {
    ClientData* data = (ClientData*)arg;
    std::string clientInfo = data->address + ":" + std::to_string(data->port);
    
    char buffer[1024];
    while (true) {
        int recv_size = recv(data->socket, buffer, sizeof(buffer) - 1, 0);
        if (recv_size <= 0) break;

        buffer[recv_size] = '\0';
        std::string message(buffer);

        std::cout << clientInfo << ": " << message << std::endl;
        writeToFile(message, clientInfo);
    }

    close(data->socket);
    delete data;
    pthread_exit(NULL);
}

int main() {
    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) return 1;

    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = 0; // Динамический порт

    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) return 1;

    socklen_t len = sizeof(server_addr);
    if (getsockname(server_socket, (struct sockaddr*)&server_addr, &len) < 0) return 1;

    std::cout << "Порт сервера: " << ntohs(server_addr.sin_port) << std::endl;

    listen(server_socket, 5);

    while (true) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);

        int client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_len);
        if (client_socket < 0) continue;

        ClientData* client_data = new ClientData{
            client_socket,
            std::string(inet_ntoa(client_addr.sin_addr)),
            ntohs(client_addr.sin_port)
        };

        pthread_t thread;
        if (pthread_create(&thread, NULL, handleClient, (void*)client_data) == 0) {
            pthread_detach(thread);
        } else {
            delete client_data;
            close(client_socket);
        }
    }

    close(server_socket);
    pthread_mutex_destroy(&file_mutex);
    return 0;
}