#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>

#include "commands.h"
#include "messages.h"
#include "chat_server.h"
#include "chat_thread.h"

// when a new user joins, returns 0 on successful reply
int
join (client_t *sender, char *usrname)
{
    // check if they already joined or name has a space
    if (sender->username != NULL || strchr (usrname, ' ') != NULL) {
        return send_to_client (sender, "BADNAME");
    }

    // no race condition will be imposed by allocating here
    char *newname = strdup (usrname);
    if (newname == NULL) {
        return send_to_client (sender, "BADNAME");
    }

    // The "already joined?" check, the "name taken?" check and the assignment
    // must all happen under ONE hold of client_list. If the lock were released
    // between the check and the assignment, two clients joining the same name
    // at once could both pass the check and both get OK.
    pthread_mutex_lock(&client_list);

    // already joined?
    if (sender->username != NULL) {
        // this client already joined
        pthread_mutex_unlock(&client_list);
        free (newname);
        return send_to_client (sender, "BADNAME");
    }

    for (client_t *c = clients->next; c != NULL; c = c->next) {
        // skip self and users that didn't join yet
        if (c == sender || c->username == NULL) continue;

        // name taken?
        if (strcmp (newname, c->username) == 0) {
            pthread_mutex_unlock(&client_list);
            free (newname);
            return send_to_client (sender, "BADNAME");
        }
    }
    
    // this is free, claim it before anyone else can check
    // assignment
    // fixed race condition 1
    sender->username = strdup (usrname);

    pthread_mutex_unlock(&client_list);

    int replylen = 6 + strlen (usrname);
    char *broadcast = calloc(replylen, sizeof(char));
    snprintf (broadcast, replylen, "JOIN %s", usrname);

    send_to_client (sender, "OK");

    broadcast_message(sender, broadcast);

    free (broadcast);
    return 0;
}

// when a user leaves, returns 0 on success
int
leave (client_t *sender)
{
    // build reply buffer
    int replylen = 7 + strlen (sender->username);
    char *broadcast = calloc(replylen, sizeof(char));
    snprintf (broadcast, replylen, "LEAVE %s", sender->username);

    // send to client
    send_to_client (sender, "OK");

    // broadcast they left to all users
    broadcast_message(sender, broadcast);
    free (broadcast);

    // remove them from actively being joined by unsetting their name
    // use-after-free race condition, added mutex lock
    // B (who):    lock(client_list)
    // B (who):    c = A's struct; c->username != NULL?  yes
    // A (leave):  free(sender->username)          <-- no lock, runs freely
    // B (who):    strlen(c->username)             <-- reads freed memory
    // A (leave):  sender->username = NULL
    // fixed raced condition 2
    pthread_mutex_lock(&client_list);
    free(sender->username);
    sender->username = NULL;
    pthread_mutex_unlock(&client_list);

    return 0;
}

// when a user queries the user list, returns 0 on success
int
who (client_t *sender)
{
    // dynamically allocate reply buffer length
    pthread_mutex_lock(&client_list);
    int replylen = 7;

    // Clients that havent joined yet are NULL
    // If there was a case where multiple clients connect but some dont join, issues could arise
    for (client_t *c = clients->next; c != NULL; c = c->next) {
        if (c->username == NULL) continue;  // instead of passing NULL and later segfaulting
        replylen += strlen (c->username) + 1;   // separator after each name
    } 

    // If reply is null somehow
    char *reply = calloc(replylen, sizeof(char));
    if (reply == NULL) {
        pthread_mutex_unlock(&client_list);
        return 1;
    }
    
    // build reply
    strcpy (reply, "GROUP ");
    int first = 1;
    for (client_t *c = clients->next; c != NULL; c = c->next) {
        if (c->username == NULL) continue;
        if (!first) {
            strcat (reply, " ");
        }
        strcat (reply, c->username);
        first = 0;
    }
    pthread_mutex_unlock(&client_list);

    // send the client who is in the room
    int ret = send_to_client (sender, reply);
    free (reply);
    return ret;
}

// when a user sends a message, returns 0 on success
int
msg (client_t *sender, char *msg)
{
    // build broadcast buffer
    int replylen = 6 + strlen (sender->username) + strlen (msg);
    char *broadcast = calloc(replylen, sizeof(char));
    snprintf (broadcast, replylen, "MSG %s %s", sender->username, msg);

    // send the client the OK
    send_to_client (sender, "OK");

    // broadcast the message to all users
    broadcast_message(sender, broadcast);

    free (broadcast);
    return 0;
}

// when a user sends a private message, returns 0 on success
int
whisper (client_t *sender, char *recipient, char *msg)
{
    // build the private message first
    // since this is the senders own username
    // only this thread writes this
    int replylen = 10 + strlen (sender->username) + strlen (msg);
    char *whisper = calloc(replylen, sizeof(char));
    snprintf (whisper, replylen, "PRIVATE %s %s", sender->username, msg);

    // Lock order client_list -> client->lock is the same as broadcast_message,
    // and nothing takes them the other way round, so this can't deadlock.
    pthread_mutex_lock(&client_list);

    client_t *c_reciever = NULL;
    for (client_t *c = clients->next; c != NULL; c = c->next) {
        if (c->username == NULL) continue;
        if (strcmp(recipient, c->username) == 0) {
            c_reciever = c;
            break;
        }
    }

    if (c_reciever == NULL) {
        pthread_mutex_unlock(&client_list);
        free (whisper);
        return send_to_client (sender, "BADNAME");
    }

    // send the client the OK
    send_to_client (sender, "OK");

    // forward the message only to the named recipient
    int ret = send_to_client (c_reciever, whisper);

    pthread_mutex_unlock(&client_list);

    free (whisper);
    return ret;
}