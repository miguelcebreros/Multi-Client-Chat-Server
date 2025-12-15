#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>
#include "sock.h"

typedef struct
{
    int sockfd;
    char username[BuffSize];
    bool active;
} client;

pthread_mutex_t mutex_chatlog = PTHREAD_MUTEX_INITIALIZER; // prevent race condition for chat_history
pthread_mutex_t mutex_clients = PTHREAD_MUTEX_INITIALIZER; // prevent race condition for clients struct-array (many of the functions use this array)

client clients[MaxConnects] = {0}; // array of clients (initialized to 0 so .active = false)
int client_count = 0;

void add_client(int client_fd, const char* username)
{
    pthread_mutex_lock(&mutex_clients);
    for (int i = 0; i < MaxConnects; i++)
    {
        if (!clients[i].active)
        {
            // find inactive slot
            clients[i].sockfd = client_fd;
            strncpy(clients[i].username, username, BuffSize);
            clients[i].active = true;
            break;
        }
    }
    client_count++;
    pthread_mutex_unlock(&mutex_clients);
}

void remove_client(int client_fd)
{
    pthread_mutex_lock(&mutex_clients);
    for (int i = 0; i < MaxConnects; i++)
    {
        if (clients[i].active && clients[i].sockfd == client_fd)
        {
            clients[i].active = false;
            close(clients[i].sockfd);
            break;
        }
    }
    client_count--;
    pthread_mutex_unlock(&mutex_clients);
}

FILE* chat_log = NULL; // file pointer for chat_history

void save_message(const char* username, const char* message)
{
    pthread_mutex_lock(&mutex_chatlog);
    fprintf(chat_log, "%s: %s", username, message);
    fflush(chat_log); // force write to file while server is running
    pthread_mutex_unlock(&mutex_chatlog);
}

void broadcast_message(const char* username, const char* message, int exclude_fd)
{
    char full_message[BuffSize * 2]; // username + message
    snprintf(full_message, sizeof(full_message), "%s: %s", username, message);
    pthread_mutex_lock(&mutex_clients);
    for (int i = 0; i < MaxConnects; i++)
    {
        if (clients[i].active && clients[i].sockfd != exclude_fd)
        {
            write(clients[i].sockfd, full_message, strlen(full_message));
        }
    }
    pthread_mutex_unlock(&mutex_clients);
}

void broadcast_connect(const char* username, int connect_or_disconnect) // 1 = connect, not 1 = disconnect
{
    char connect_message[BuffSize * 2]; // username + " has connected"
    if (connect_or_disconnect == 1)
    {
        snprintf(connect_message, sizeof(connect_message), "%s has connected to the server.\n", username);
    }
    else
    {
        snprintf(connect_message, sizeof(connect_message), "%s has disconnected from the server.\n", username);
    }

    pthread_mutex_lock(&mutex_clients);
    for (int i = 0; i < MaxConnects; i++)
    {
        if (clients[i].active) // only write to clients who are in active slot (connected)
        {
            write(clients[i].sockfd, connect_message, strlen(connect_message));
        }
    }
    pthread_mutex_unlock(&mutex_clients);
}

int server_fd = -1;
bool run_server = true; // Used to break out of main thread while loop
void shutdown_server(const char* username, const char* shutdown_message, int exclude_fd)
{
    run_server = false;

    // Write shutdown for all clients except for the original sender of the SHUTDOWN command
    broadcast_message(username, shutdown_message, exclude_fd);

    // Close all client connections
    pthread_mutex_lock(&mutex_clients);
    for (int i = 0; i < MaxConnects; i++)
    {
        if (clients[i].active)
        {
            close(clients[i].sockfd);
            clients[i].active = false;
        }
    }
    pthread_mutex_unlock(&mutex_clients);

    shutdown(server_fd, SHUT_RD);

    /*
    The shutdown call is needed so that:
    1. The server socket can continue past the accept(fd...) blocking call
    2. To continue through the while loop
    3. Exit the while loop upon seeing run_server = false
    4. Continue on to the return statement to exit the program
    */
}

void* handle_client(void* ptr)
{
    const int client_fd = *(int*)ptr; // cast void pointer to integer pointer then dereference it
    free(ptr); // memory should be freed after dereferencing

    char username[BuffSize]; // buffer for username (max 256 bytes)
    int username_len = read(client_fd, username, sizeof(username) - 1); // read buffer (username) then prevent overflow incase username is super loooong!
    username[username_len] = '\0'; // add null terminator (strlen & read don't include one)

    add_client(client_fd, username); // add client to clients array

    printf("%s has connected.\n", username); // on server
    broadcast_connect(username, 1); // connect noti to clients

    // message handling loop
    char buffer[BuffSize];
    int i;
    while ((i = read(client_fd, buffer, sizeof(buffer) - 1)) > 0) // message
    {
        char keyword[BuffSize];

        buffer[i] = '\0';
        // message to send
        printf("%s: %s", username, buffer); // "miguel: Hello!"

        save_message(username, buffer); // save message to chat_history
        broadcast_message(username, buffer, client_fd); // send message to all clients excpet client_fd (who is the sender)

        //client exit
        if (strcmp(buffer, "exit\n") == 0)
        {
            remove_client(client_fd);
            printf("%s has disconnected.\n", username); // on server
            broadcast_connect(username, 0); // disconnect noti to clients
            break;
        }

        //server shutdown keyword
        else if (strcmp(buffer, "SHUTDOWN\n") == 0)
        {
            printf("Shutting down the server...\n");
            char shutdown_message[BuffSize];
            snprintf(shutdown_message, sizeof(shutdown_message), "initiated server shutdown");
            shutdown_server(username, shutdown_message, client_fd);
            break;
        }
    }

    if (!run_server) //If server is shutting down --> client removal not needed (already handled in shutdown_server)
        return NULL;

    // If server is still running --> operate as normal (remove client)
    remove_client(client_fd);
    return NULL;
}

void report(const char* message, int terminate)
{
    perror(message);
    if (terminate) exit(-1);
}

int main()
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    server_fd = fd;
    if (fd < 0) report("socket", 1);

    struct sockaddr_in saddr;
    memset(&saddr, 0, sizeof(saddr));
    saddr.sin_family = AF_INET;
    saddr.sin_addr.s_addr = htonl(INADDR_ANY);
    saddr.sin_port = htons(PortNumber);

    if (bind(fd, (struct sockaddr*)&saddr, sizeof(saddr)) < 0)
        report("build", 1);

    if (listen(fd, MaxConnects) < 0)
        report("listen", 1);

    // Create and open chat_history file
    chat_log = fopen("chat_history", "a"); // append
    if (!chat_log)
        report("fopen chat_history", 1);

    fprintf(stderr, "Listening on port %i for clients...\n", PortNumber);

    while (run_server)
    {
        struct sockaddr_in caddr; // client address
        socklen_t len = sizeof(caddr);

        int client_fd = accept(server_fd, (struct sockaddr*)&caddr, &len);
        if (client_fd < 0)
        {
            if (!run_server)
            /*
            An accept error should be reported if the server is still running
            However, in the case of the server closing, the accept error should not be reported (client_fd < 0)
            */
                break;
            else
            {
                report("accept", 0);
                continue;
            }
        }

        // allocate memory for client fd to pass to thread
        int* ptr_client_fd = malloc(sizeof(int));
        if (!ptr_client_fd)
        {
            report("malloc", 0);
            close(client_fd);
            continue;
        }
        *ptr_client_fd = client_fd; // cannot pass stack variable (client_fd) to thread (need to use heap memory --> ptr for client_fd)

        pthread_t thread;
        pthread_create(&thread, NULL, handle_client, ptr_client_fd); // handle_client(ptr_client_fd);
        pthread_detach(thread); // keep running (prevent the main thread from blocking)
    }

    // close(fd); not needed since handle_shutdown already addresses this (as well as when to shutdown)
    printf("Server closed\n");

    fclose(chat_log); //close chat_history file
    printf("Chat stored in chat_history\n");

    return 0;
}
