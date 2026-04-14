#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>

#define MAX_CLIENTS 100
#define BUFFER_SIZE 1024
#define MAX_GROUPS 50
#define MAX_GROUP_MEMBERS 50

typedef struct
{
    int sockfd;
    char ip[INET_ADDRSTRLEN];
    int port;
    int id;
    int active; // 1 -> connected, 0 -> disconnected
    char name[50];
} client_t;

typedef struct
{
    int id;
    char name[50];
    int member_ids[MAX_GROUP_MEMBERS];
    int member_count;
    int created_by_cid;
} group_t;

client_t clients[MAX_CLIENTS];

int client_count = 0;
int next_client_id = 0; 

group_t groups[MAX_GROUPS];
int group_count = 0;
int next_group_id = 0; 

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

// Get client by id
client_t *get_client_by_id(int cid)
{
    for (int i = 0; i < client_count; i++)
    {
        if (clients[i].id == cid && clients[i].active)
            return &clients[i];
    }
    return NULL;
}

// Send connected clients list to a client
void send_client_list(int sockfd, int my_id)
{
    char buffer[BUFFER_SIZE] = "Connected clients:\n";
    pthread_mutex_lock(&lock);
    for (int i = 0; i < client_count; i++)
    {
        if (!clients[i].active)
            continue;
        char line[64];
        if (clients[i].id == my_id)
            snprintf(line, sizeof(line), "[%d] %s (%s:%d) (me)\n",
                     clients[i].id, clients[i].name,
                     clients[i].ip, clients[i].port);
        else
            snprintf(line, sizeof(line), "[%d] %s (%s:%d)\n",
                     clients[i].id, clients[i].name,
                     clients[i].ip, clients[i].port);
        strcat(buffer, line);
    }
    printf("%s", buffer);
    pthread_mutex_unlock(&lock);
    write(sockfd, buffer, strlen(buffer));
}

// Remove (disconnect) client
void remove_client(int cid)
{
    for (int i = 0; i < client_count; i++)
    {
        if (clients[i].id == cid)
        {
            close(clients[i].sockfd);
            for(int j = i; j < client_count-1; j++)
            {
                clients[j] = clients[j+1];
            }
            client_count--;
            break;
        }
    }
}

void remove_client_from_groups(int cid)
{
    for (int i = 0; i < group_count; i++)
    {
        group_t *g = &groups[i];

        for (int j = 0; j < g->member_count; j++)
        {
            if (g->member_ids[j] == cid)
            {
                // Remove member
                for (int k = j; k < g->member_count - 1; k++)
                {
                    g->member_ids[k] = g->member_ids[k + 1];
                }
                g->member_count--;
                j--;
            }
        }

        //  DELETE EMPTY GROUP
        if (g->member_count == 0)
        {
            printf("Deleting empty group: %s (ID %d)\n", g->name, g->id);

            for (int k = i; k < group_count - 1; k++)
            {
                groups[k] = groups[k + 1];
            }

            group_count--;
            i--;
        }
    }
}

int is_member_exists(group_t *g, int id)
{
    for (int i = 0; i < g->member_count; i++)
    {
        if (g->member_ids[i] == id)
            return 1;
    }
    return 0;
}

void *handle_client(void *arg)
{
    int sockfd = *(int *)arg;
    free(arg);
    char buffer[BUFFER_SIZE];

    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    getpeername(sockfd, (struct sockaddr *)&addr, &len);

    char ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
    int port = ntohs(addr.sin_port);

    // receive name from client
    char client_name[50];
    bzero(client_name, sizeof(client_name));
    int name_bytes = read(sockfd, client_name, sizeof(client_name));
    if (name_bytes <= 0)
    {
        close(sockfd);
        pthread_exit(NULL);
    }
    client_name[strcspn(client_name, "\n")] = 0; // clean newline

    int my_id;
    pthread_mutex_lock(&lock);
    if(client_count == MAX_CLIENTS){
        char cLimit[BUFFER_SIZE];
        snprintf(cLimit, sizeof(cLimit), "CLIMIT");
        write(sockfd, cLimit, strlen(cLimit));
        pthread_mutex_unlock(&lock);
        pthread_exit(NULL);
    }
    my_id = next_client_id++;
    clients[client_count].sockfd = sockfd;
    strcpy(clients[client_count].ip, ip);
    clients[client_count].port = port;
    clients[client_count].id = my_id;
    clients[client_count].active = 1;
    strcpy(clients[client_count].name, client_name);
    client_count++;
    pthread_mutex_unlock(&lock);

    printf("Client connected: %s [%s:%d][id %d]\n", client_name, ip, port, my_id);

    // Send welcome with id
    char welcome[BUFFER_SIZE];
    snprintf(welcome, sizeof(welcome), "WELCOME|%d", my_id);
    write(sockfd, welcome, strlen(welcome));

    while (1)
    {
        bzero(buffer, BUFFER_SIZE);
        int n = read(sockfd, buffer, BUFFER_SIZE - 1);
        if (n <= 0)
        {
            printf("Client disconnected: [%s:%d][id %d](%s)\n", ip, port, my_id, client_name);
            pthread_mutex_lock(&lock);
            remove_client_from_groups(my_id);
            remove_client(my_id);
            pthread_mutex_unlock(&lock);
            break;
        }
        buffer[n] = '\0';

        printf("Received from [%d] %s:%d -> %s\n", my_id, ip, port, buffer);

        // LIST
        if (strncmp(buffer, "LIST", 4) == 0)
        {
            send_client_list(sockfd, my_id);
        }
        // SERVER
        else if (strncmp(buffer, "SERVER|", 7) == 0)
        {
            char *msg = buffer + 7;
            char reply[BUFFER_SIZE];
        }
        // BROADCAST
        else if (strncmp(buffer, "BROADCAST|", 10) == 0)
        {
            char *msg = buffer + 10;
            pthread_mutex_lock(&lock);
            for (int i = 0; i < client_count; i++)
            {
                if (clients[i].active && clients[i].sockfd != sockfd)
                {
                    char formatted[BUFFER_SIZE];
                    snprintf(formatted, sizeof(formatted),
                             "*[%d][%s:%d][%s]: %s", my_id, ip, port, client_name, msg);
                    write(clients[i].sockfd, formatted, strlen(formatted));
                }
            }
            pthread_mutex_unlock(&lock);
        }
        // PRIVATE
        else if (strncmp(buffer, "PRIVATE|", 8) == 0)
        {
            int target_idx;
            char msg[BUFFER_SIZE];
            sscanf(buffer, "PRIVATE|%d|%[^\n]", &target_idx, msg);
            client_t *target_client = get_client_by_id(target_idx);
            if (target_client != NULL)
            {
                char formatted[BUFFER_SIZE];
                snprintf(formatted, sizeof(formatted),
                         "*[%d][%s:%d][%s]: %s", my_id, ip, port, client_name, msg);
                write(target_client->sockfd, formatted, strlen(formatted));
            }
            else
            {
                write(sockfd, "Client not found\n", 17);
            }
        }
        // CREATEGROUP
        else if(strncmp(buffer, "CREATEGROUP|", 12) == 0)
        {
            char gname[50];
            char members_str[BUFFER_SIZE];

            // Extract group name and members string
            if (sscanf(buffer, "CREATEGROUP|%[^|]|%[^\n]", gname, members_str) != 2)
            {
                write(sockfd, "Invalid format\n", 15);
                continue;
            }

            pthread_mutex_lock(&lock);

            if (group_count >= MAX_GROUPS)
            {
                pthread_mutex_unlock(&lock);
                write(sockfd, "Group limit reached\n", 20);
                continue;
            }

            // Create new group
            group_t *g = &groups[group_count];
            g->id = next_group_id++;
            strcpy(g->name, gname);
            g->created_by_cid = my_id;
            g->member_count = 0;

            // Parse member IDs
            char *token = strtok(members_str, ",");
            while (token != NULL)
            {
                int id = atoi(token);

                // Validate client exists
                client_t *c = get_client_by_id(id);
                if (c == NULL)
                {
                    pthread_mutex_unlock(&lock);
                    write(sockfd, "Invalid member ID\n", 18);
                    goto end_group_creation;
                }

                if (!is_member_exists(g, id))
                {
                    if (g->member_count < MAX_GROUP_MEMBERS)
                        g->member_ids[g->member_count++] = id;
                }

                token = strtok(NULL, ",");

                if (g->member_count >= MAX_GROUP_MEMBERS)
                    break;
            }

            if(!is_member_exists(g,my_id))
                g->member_ids[g->member_count++] = my_id;

            group_count++;

            pthread_mutex_unlock(&lock);

            write(sockfd, "Group created successfully\n", 27);

        end_group_creation:
            ;
        }
        // VIEWGROUPS
        else if (strncmp(buffer, "VIEWGROUPS", 10) == 0)
        {
            char reply[BUFFER_SIZE];
            bzero(reply, BUFFER_SIZE);

            strcat(reply, "Groups you are part of:\n");

            pthread_mutex_lock(&lock);
            for (int i = 0; i < group_count; i++)
            {
                group_t *g = &groups[i];

                // Check if current client is a member
                for (int j = 0; j < g->member_count; j++)
                {
                    if (g->member_ids[j] == my_id)
                    {
                        char line[100];
                        snprintf(line, sizeof(line),
                                "Group ID: %d | Name: %s\n",i, g->name);

                        strcat(reply, line);
                        break;
                    }
                }
            }
            pthread_mutex_unlock(&lock);
            write(sockfd, reply, strlen(reply));
        }
        // GROUP MESSAGE
        else if (strncmp(buffer, "GROUPMSG|", 9) == 0)
        {
            int gid;
            char msg[BUFFER_SIZE];

            if (sscanf(buffer, "GROUPMSG|%d|%[^\n]", &gid, msg) != 2)
            {
                write(sockfd, "Invalid format\n", 15);
                continue;
            }

            pthread_mutex_lock(&lock);

            // Check valid group
            if (gid < 0 || gid >= group_count)
            {
                pthread_mutex_unlock(&lock);
                write(sockfd, "Invalid group ID\n", 17);
                continue;
            }

            group_t *g = &groups[gid];

            // Check if sender is a member
            if (!is_member_exists(g, my_id))
            {
                pthread_mutex_unlock(&lock);
                write(sockfd, "You are not a member of this group\n", 35);
                continue;
            }

            // Send message to all group members
            for (int i = 0; i < g->member_count; i++)
            {
                int member_id = g->member_ids[i];
                client_t *c = get_client_by_id(member_id);

                if (c != NULL && c->sockfd != sockfd) // don't send back to sender
                {
                    char formatted[BUFFER_SIZE];
                    snprintf(formatted, sizeof(formatted),
                            "[GROUP %d(%s)][%s][%d]: %s",
                            gid,g->name, client_name, my_id, msg);

                    write(c->sockfd, formatted, strlen(formatted));
                }
            }

            pthread_mutex_unlock(&lock);
        }
    }

    pthread_exit(NULL);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        printf("Usage: %s port\n", argv[0]);
        exit(1);
    }

    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("Socket error");
        exit(1);
    }

    struct sockaddr_in serv_addr;
    bzero(&serv_addr, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = INADDR_ANY;
    serv_addr.sin_port = htons(atoi(argv[1]));

    if (bind(sockfd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
    {
        perror("Bind error");
        exit(1);
    }

    listen(sockfd, 10);
    printf("Server started on port %s...\n",argv[1]);

    while (1)
    {
        int *newsockfd = malloc(sizeof(int));
        *newsockfd = accept(sockfd, NULL, NULL);
        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, newsockfd);
        pthread_detach(tid);
    }
}