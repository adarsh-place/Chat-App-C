#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <sys/wait.h>

#define BUFFER_SIZE 1024
int sockfd;
int my_index = -1;

void error(char *msg)
{
    perror(msg);
    exit(1);
}

// Thread to receive messages asynchronously
void *receive_messages(void *arg)
{
    char buffer[BUFFER_SIZE];
    while (1)
    {
        bzero(buffer, BUFFER_SIZE);
        int n = read(sockfd, buffer, BUFFER_SIZE - 1);
        if (n <= 0)
        {
            printf("\nDisconnected from server.\n");
            exit(0);
        }
        buffer[n] = '\0';

        // Welcome message with client index
        if (strncmp(buffer, "WELCOME|", 8) == 0)
        {
            sscanf(buffer, "WELCOME|%d", &my_index);
            printf("\n[Info] Your client index is %d\n", my_index);
        }
        else if (strncmp(buffer, "CLIMIT", 6) == 0)
        {
            printf("\nError: Maximum clients connected to server.\n");
            exit(1);
        }
        else
        {
            if(buffer[0]!='*')
            printf("\n%s\n", buffer);
            else
            {
                printf("\n%s\n", buffer+1);
                printf("Choice: ");
            }
        }

        fflush(stdout);
    }
}

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        printf("Usage: ./<Filename> <IP> <PORT>\n");
        exit(1);
    }

    char my_name[50];
    printf("\nEnter your name: ");
    fgets(my_name, sizeof(my_name), stdin);
    my_name[strcspn(my_name, "\n")] = 0;

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
        error("Socket error");

    struct sockaddr_in serv_addr;
    bzero(&serv_addr, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(atoi(argv[2]));
    inet_pton(AF_INET, argv[1], &serv_addr.sin_addr);

    if (connect(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
        error("Connection failed");

    send(sockfd, my_name, sizeof(my_name), 0);

    pthread_t recv_thread;
    pthread_create(&recv_thread, NULL, receive_messages, NULL);
    pthread_detach(recv_thread);

    char buffer[BUFFER_SIZE];
    while (1)
    {
        sleep(1);
        printf("\n1.LIST 2.BROADCAST 3.PRIVATE 4.SERVER 5.EXIT 6.CREATE GROUP 7.VIEW GROUPS 8.GROUP MESSAGE\nChoice: ");
        int choice;
        scanf("%d", &choice);
        getchar();
        bzero(buffer, BUFFER_SIZE);

        if (choice == 1)
        {
            strcpy(buffer, "LIST");
            write(sockfd, buffer, strlen(buffer));
        }
        else if (choice == 2)
        {
            char msg[400];
            printf("Enter message: ");
            fgets(msg, sizeof(msg), stdin);
            msg[strcspn(msg, "\n")] = 0;
            snprintf(buffer, BUFFER_SIZE, "BROADCAST|%s", msg);
            write(sockfd, buffer, strlen(buffer));
        }
        else if (choice == 3)
        {
            int idx;
            char msg[400];
            printf("Enter target client id (from LIST): ");
            scanf("%d", &idx);
            getchar();
            printf("Enter message: ");
            fgets(msg, sizeof(msg), stdin);
            msg[strcspn(msg, "\n")] = 0;
            snprintf(buffer, BUFFER_SIZE, "PRIVATE|%d|%s", idx, msg);
            write(sockfd, buffer, strlen(buffer));
        }
        else if (choice == 4)
        {
            char msg[400];
            printf("Enter message to server: ");
            fgets(msg, sizeof(msg), stdin);
            msg[strcspn(msg, "\n")] = 0;
            snprintf(buffer, BUFFER_SIZE, "SERVER|%s", msg);
            write(sockfd, buffer, strlen(buffer));
        }
        else if (choice == 5)
            break;
        else  if(choice == 6)
        {
            char gname[100];
            char members[200] = "";
            char temp[20];
            int n,id;

            printf("Enter Group Name: ");
            fgets(gname, sizeof(gname), stdin);
            gname[strcspn(gname, "\n")] = 0;

            // Validate group name
            if (strlen(gname) == 0)
            {
                printf("Error: Group name cannot be empty\n");
                continue;
            }

            printf("Enter number of members: ");
            scanf("%d", &n);

            if (n <= 0)
            {
                printf("Error: Invalid number of members\n");
                getchar(); // clear newline
                continue;
            }

            for (int i = 0; i < n; i++)
            {
                printf("Enter member ID %d: ", i + 1);
                scanf("%d", &id);

                if (id < 0)
                {
                    printf("Error: Invalid ID\n");
                    i--;
                    continue;
                }

                snprintf(temp, sizeof(temp), "%d", id);
                if (i > 0) strcat(members, ",");

                strcat(members, temp);
            }

            getchar(); // clear leftover newline

            snprintf(buffer, BUFFER_SIZE, "CREATEGROUP|%s|%s", gname, members);
            write(sockfd, buffer, strlen(buffer));

        }
        else if (choice == 7)
        {
            strcpy(buffer, "VIEWGROUPS");   
            write(sockfd, buffer, strlen(buffer));
        }
        else if (choice == 8)
        {
            int gid;
            char msg[400];

            printf("Enter Group ID: ");
            scanf("%d", &gid);
            getchar();

            printf("Enter message: ");
            fgets(msg, sizeof(msg), stdin);
            msg[strcspn(msg, "\n")] = 0;

            snprintf(buffer, BUFFER_SIZE, "GROUPMSG|%d|%s", gid, msg);
            write(sockfd, buffer, strlen(buffer));
        }
        else    
        {
            printf("Invalid choice\n");
            continue;
        }
    }

    close(sockfd);
    return 0;
}