#ifndef __chat_thread__
#define __chat_thread__

#define BUFFER_SIZE 1024

// linked list of connected clients
typedef struct client client_t;

struct client {
    int fd;
    char* username;
    pthread_mutex_t lock;
    client_t *next;
};

// The loop that runs for each client connection
// Pass it a calloced client_t*
void *talk_to_client (void *);

// initializes a new connection struct
client_t *new_connection (int);

// removes a client from the global list
// NOTE: not for when a user leaves, it's for when the
// client actually disconnects
void remove_client(client_t *);

#endif