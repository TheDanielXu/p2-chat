#ifndef __chat_server__
#define __chat_server__

#include "chat_thread.h"
#include <pthread.h>

// timeout in seconds
#define TIMEOUT 60

// list of all currently connected clients, -1 fd signifies it is the head
extern client_t *clients;
extern pthread_mutex_t client_list;


#endif