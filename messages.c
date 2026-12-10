#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>

#include "messages.h"
#include "commands.h"
#include "chat_server.h"
#include "chat_thread.h"

// handles what to do when the server gets a message
int handle_message (client_t *client, char *message) {
    char *m_dup = strdup (message);
    char *strtok_save;
    // remove trailing \r\n from incoming message (safe for any length, even empty)
    m_dup[strcspn (m_dup, "\r\n")] = '\0';
    char *tok = strtok_r(m_dup, " ", &strtok_save);
    int ret;

    // empty line (or only spaces), send BADCMD instead of segfaulting on NULLs
    if (tok == NULL) {
        ret = send_to_client (client, "BADCMD");
        free (m_dup);
        return ret;
    }

    // run the respective command
    if (strncmp (tok, "JOIN", 10) == 0) {
        char *name = strtok_r(NULL, "", &strtok_save);
        if (name == NULL) {
            // JOIN with no name
            ret = send_to_client (client, "BADNAME");
        } else {
            ret = join(client, name);
        }
    } else if (strncmp (tok, "HEARTBEAT", 10) == 0) {
        ret = send_to_client (client, "OK");
    } else if (client->username == NULL) {
        ret = send_to_client (client, "BADNAME");
    } else if (strncmp (tok, "LEAVE", 10) == 0) {
        ret = leave(client);
    } else if (strncmp (tok, "MSG", 10) == 0) {
        char *text = strtok_r(NULL, "", &strtok_save);
        if (text == NULL) {
            // MSG with no text
            ret = send_to_client (client, "BADCMD");
        } else {
            ret = msg(client, text);
        }
    } else if (strncmp (tok, "WHO", 10) == 0) {
        ret = who(client);
    } else if (strncmp (tok, "WHISPER", 10) == 0) {
        // make sure no component of WHISPER is NULL
        char *recipient = strtok_r(NULL, " ", &strtok_save);
        char *text = (recipient != NULL) ? strtok_r(NULL, "", &strtok_save) : NULL;
        if (recipient == NULL) {
            ret = send_to_client (client, "BADNAME");
        } else if (text == NULL) {
            ret = send_to_client (client, "BADCMD");
        } else {
            ret = whisper(client, recipient, text);
        }
    } else {
        ret = send_to_client (client, "BADCMD");
    }
    free (m_dup);
    // if we didn't recognize the command
    return ret;
}

// sends a message to everyone except the sending client
int broadcast_message (client_t *sender, char *message) {
    pthread_mutex_lock(&client_list);
    client_t *cur = clients->next;

    while (cur != NULL) {
        if (!(cur == sender) && !(cur->username == NULL)) {
            send_to_client (cur, message);
        }
        cur = cur->next;
    }
    pthread_mutex_unlock(&client_list);
    return 0;
}

// write a message to a clients socket fd
int send_to_client (client_t *reciever, char *message) {
    // Write back answer
    pthread_mutex_lock(&reciever->lock);
    if (write(reciever->fd, message, strlen (message)) < 0) {
        pthread_mutex_unlock(&reciever->lock);
        perror("[-] Send failed");
        return 1;
    }
    if (write(reciever->fd, "\r\n", 2) < 0) {
        pthread_mutex_unlock(&reciever->lock);
        perror("[-] Send failed");
        return 1;
    }
    pthread_mutex_unlock(&reciever->lock);
    printf ("[<-] Sent to client: %s\r\n", message);
    return 0;
}