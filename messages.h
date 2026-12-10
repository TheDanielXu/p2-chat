#ifndef __messages__
#define __messages__

#include "chat_thread.h"

int handle_message (client_t *client, char *);
int broadcast_message (client_t *, char *);
int send_to_client (client_t *, char *);

#endif