#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <pthread.h>
#include "sock.h"

void report(const char* msg, int terminate)
{
    perror(msg);
    if (terminate) exit(-1);
}

int sockfd = 0;

void* receive_message(void* ptr) // read messages sent from the server
{
    char buffer[BuffSize];
    int n;
    while ((n = read(sockfd, buffer, sizeof(buffer) - 1)) > 0)
    {
        buffer[n] = '\0'; // add null terminator (read doesn't include one)
        printf("%s", buffer);
    }
    return NULL;
}

/*  layout
    main thread -> read input from fgets then writes to server
    receive thread -> read message from server then prints to terminal
*/

int main()
{
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) report("socket", 1);

    struct hostent* hptr = gethostbyname(Host);
    if (!hptr) report("gethostbyname", 1);
    if (hptr->h_addrtype != AF_INET)
        report("bad address family", 1);

    struct sockaddr_in saddr;
    memset(&saddr, 0, sizeof(saddr));
    saddr.sin_family = AF_INET;
    saddr.sin_addr.s_addr = ((struct in_addr*)hptr->h_addr_list[0])->s_addr;
    saddr.sin_port = htons(PortNumber);

    if (connect(sockfd, (struct sockaddr*)&saddr, sizeof(saddr)) < 0)
        report("connect", 1);

    char username[BuffSize];
    printf("Enter username: ");
    fgets(username, sizeof(username), stdin); // username
    username[strcspn(username, "\n")] = '\0'; // remove newline from fgets
    write(sockfd, username, strlen(username)); // send username to server file descriptor (strlen doesn't send null terminator from fgets)

    pthread_t receive_thread;
    pthread_create(&receive_thread, NULL, receive_message, NULL); // spawn a new thread to receive server messages

    char message[BuffSize];

    while (fgets(message, sizeof(message), stdin)) //read input from user
    {
        write(sockfd, message, strlen(message)); // write message to server file descriptor

        // "exit" to quit message loop
        if (strcmp(message, "exit\n") == 0)
        {
            printf("Disconnected from the server.\n");
            break;
        }
        else if (strcmp(message, "SHUTDOWN\n") == 0)
        {
            printf("Disconnected from the server.\n");
            break;
        }
    }

    close(sockfd); // close socket before so read doesn't stall (prevents deadlock)
    pthread_join(receive_thread, NULL);
}
