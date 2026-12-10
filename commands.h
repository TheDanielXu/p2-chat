#ifndef __commands__
#define __commands__

#include "chat_thread.h"

int join (client_t *, char *);
int leave (client_t *);
int who (client_t *);
int msg (client_t *, char *);
int whisper (client_t *, char *, char *);

#endif