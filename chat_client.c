#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdbool.h>
#include <pthread.h>
#include "port_utils.h"
#include "chat_server.h"

// stu.cs.jmu.edu IP address
#define SERVER_IP "134.126.141.221"
#define BUFFER_SIZE 1024

void *listen_to_server (void *server_fd);
void *read_stdin (void *server_fd);
void *hearbeat (void *server_fd);

bool debug = false;
// only one thread can write to stdout at once
pthread_mutex_t stdout_lock;
// only one thread can write to server at once
pthread_mutex_t server_fd_lock;

int main(int argc, char *argv[]) {
    int server_fd;
    struct sockaddr_in server_addr;
    int port;

    pthread_t heartbeat_id;
    pthread_t listener_id;
    pthread_t input_id;

    // Check command line arguments
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [optional_port]\n", argv[0]);
        exit(1);
    } else if (argc == 2) {
        // Override with user provided port
        port = atoi(argv[1]);
    } else {
        // Fetch default port from utility function
        char *port_str = get_port();
        port = atoi(port_str);
    }

    // Create the socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("[-] Socket creation failed");
        exit(1);
    }
    // Fill out the sockaddr struct
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);

    // Fill the IP address field in the sockaddr struct
    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        perror("[-] Invalid address");
        close(server_fd);
        exit(1);
    }
    // Connect to the server
    printf("[*] Connecting to %s:%d...\n", SERVER_IP, port);
    if (connect(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("[-] Connection failed");
        close(server_fd);
        exit(1);
    }
    printf("[+] Connected successfully.\n");

    pthread_mutex_init(&stdout_lock, NULL);
    pthread_mutex_init(&server_fd_lock, NULL);

    pthread_create (&listener_id, NULL, listen_to_server, (void *)(intptr_t) server_fd);
    pthread_create (&input_id, NULL, read_stdin, (void *)(intptr_t) server_fd);
    pthread_create (&heartbeat_id, NULL, hearbeat, (void *)(intptr_t) server_fd);

    pthread_join (listener_id, NULL);
    pthread_cancel (input_id);
    close(server_fd);
    return 0;
}

void *read_stdin (void *server_fd) {
    char input[BUFFER_SIZE];
    char message_buffer[BUFFER_SIZE];
    int fd = (int)(intptr_t) server_fd;
    while (1) {
        if (fgets(input, sizeof(input), stdin) == NULL) {
            printf("\n[*] Exiting...\n");
            break;
        }

        // Remove existing newline
        input[strcspn(input, "\r\n")] = '\0';

        size_t len = strlen(input);

        if (len + 2 > BUFFER_SIZE) {
            fprintf(stderr, "[-] Message too long.\n");
            continue;
        }

        // Append CRLF
        memcpy(message_buffer, input, len);
        message_buffer[len] = '\r';
        message_buffer[len + 1] = '\n';

        size_t total = len + 2;

        pthread_mutex_lock (&server_fd_lock);
        write(fd, message_buffer, total);
        pthread_mutex_unlock (&server_fd_lock);

        if (debug) {
            printf("[<-] Sent: %s\n", input);
        }
    }
    return NULL;
}

void *listen_to_server (void *server_fd) {
    char recv_buffer[BUFFER_SIZE];
    int fd = (int)(intptr_t) server_fd;

    while (1) {
        memset(recv_buffer, 0, BUFFER_SIZE);
        int n = read(fd, recv_buffer, BUFFER_SIZE);
        if (n <= 0) break;
        pthread_mutex_lock (&stdout_lock);
        write (STDOUT_FILENO, recv_buffer, n);
        pthread_mutex_unlock (&stdout_lock);
    }

    return NULL;
}

void *hearbeat (void *server_fd) {
    int fd = (int)(intptr_t) server_fd;
    while (1) {
        // send heartbeat 1 second more frequently than server timeouts occur (to account for network delay etc)
        sleep(TIMEOUT - 1);
        pthread_mutex_lock (&server_fd_lock);
        write (fd, "HEARTBEAT\r\n", 12);
        pthread_mutex_unlock (&server_fd_lock);
    }
    return NULL;
}