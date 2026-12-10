#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>

#include "chat_thread.h"
#include "chat_server.h"
#include "messages.h"
#include <errno.h>

void *talk_to_client (void *connection) {
    char buffer[BUFFER_SIZE];
    int n;
    
    client_t *client = (client_t *) connection;

    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        // Read client request
        n = read(client->fd, buffer, BUFFER_SIZE - 1);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                printf("[*] Client timed out\n");
            } else {
                perror("[-] read error");
            }
            // any failed read (timeout or error such as ECONNRESET)
            // means this connection is done so dont process the empty buffer
            break;
        } else if (n == 0) {
            break;
        }

        printf("[->] Received from client: %s", buffer);

        // handle the incoming message
        handle_message (client, buffer);
    }

    // Close the current client connection
    printf("[*] Client disconnected. Cleaning up socket.\n");
    
    // Only tell the others someone left if this client had actually joined
    // (username is NULL if they never joined, or already sent LEAVE)
    if (client->username != NULL) {
        int replylen = 7 + strlen (client->username);
        char *broadcast = calloc(replylen, sizeof(char));
        snprintf (broadcast, replylen, "LEAVE %s", client->username);
        broadcast_message(client, broadcast);
        free (broadcast);
    }

    // fixes segfault when client leaves
    remove_client(client);

    return NULL;
}

client_t *new_connection(int fd) {
    // init values
    client_t *ret = calloc(1, sizeof(client_t));
    ret->fd = fd;
    ret->next = NULL;
    ret->username = NULL;
    pthread_mutex_init(&ret->lock, NULL);
    return ret;
}

void remove_client(client_t *client) {
    pthread_mutex_lock(&client_list);
    client_t *prev = clients;

    // find the client before this one
    while (prev->next != NULL && prev->next != client) {
        prev = prev->next;
    }
    // link the previous to the next, then free ourself (and name if set)
    if (prev->next == client) {
        prev->next = client->next;
    }
    pthread_mutex_unlock(&client_list);

    close(client->fd);
    pthread_mutex_destroy(&client->lock);
    if (client->username) free (client->username);
    free(client);
}