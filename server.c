#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 9090
#define MAX_CLIENTS 10
#define BUF_SIZE 512

typedef struct {
    int  fd;
    char pseudo[32];
} Client;

Client clients[MAX_CLIENTS];
int nb_clients = 0;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

// envoie un message a tous les clients sauf celui qui l'a envoye
void broadcaster(const char *msg, int expediteur_fd) {
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < nb_clients; i++) {
        if (clients[i].fd != expediteur_fd)
            write(clients[i].fd, msg, strlen(msg));
    }
    pthread_mutex_unlock(&mutex);
}

void supprimer_client(int fd) {
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < nb_clients; i++) {
        if (clients[i].fd == fd) {
            // on decale tout le tableau
            for (int j = i; j < nb_clients - 1; j++)
                clients[j] = clients[j + 1];
            nb_clients--;
            break;
        }
    }
    pthread_mutex_unlock(&mutex);
}

void *gerer_client(void *arg) {
    int fd = *(int *)arg;
    free(arg);

    char pseudo[32];
    char msg[BUF_SIZE];
    char notification[BUF_SIZE];

    // le premier message du client est son pseudo
    int n = read(fd, pseudo, sizeof(pseudo) - 1);
    if (n <= 0) { close(fd); return NULL; }
    pseudo[n] = '\0';
    // enlever le \n si present
    pseudo[strcspn(pseudo, "\n")] = '\0';

    // enregistrer le client
    pthread_mutex_lock(&mutex);
    clients[nb_clients].fd = fd;
    strncpy(clients[nb_clients].pseudo, pseudo, sizeof(pseudo) - 1);
    nb_clients++;
    pthread_mutex_unlock(&mutex);

    printf("%s a rejoint le chat\n", pseudo);
    snprintf(notification, sizeof(notification), "*** %s a rejoint le chat ***\n", pseudo);
    broadcaster(notification, fd);

    // boucle principale : recevoir et rediffuser les messages
    while ((n = read(fd, msg, sizeof(msg) - 1)) > 0) {
        msg[n] = '\0';
        msg[strcspn(msg, "\n")] = '\0';

        // message prive : /msg pseudo contenu
        if (strncmp(msg, "/msg ", 5) == 0) {
            char *dest = msg + 5;
            char *contenu = strchr(dest, ' ');
            if (!contenu) continue;
            *contenu = '\0';
            contenu++;

            char prive[BUF_SIZE];
            snprintf(prive, sizeof(prive), "[prive de %s] %s\n", pseudo, contenu);

            pthread_mutex_lock(&mutex);
            for (int i = 0; i < nb_clients; i++) {
                if (strcmp(clients[i].pseudo, dest) == 0) {
                    write(clients[i].fd, prive, strlen(prive));
                    break;
                }
            }
            pthread_mutex_unlock(&mutex);

        } else {
            // message normal dans le salon
            char formate[BUF_SIZE];
            snprintf(formate, sizeof(formate), "[%s] %s\n", pseudo, msg);
            printf("%s", formate);
            broadcaster(formate, fd);
        }
    }

    // deconnexion
    snprintf(notification, sizeof(notification), "*** %s a quitte le chat ***\n", pseudo);
    broadcaster(notification, fd);
    printf("%s a quitte le chat\n", pseudo);

    supprimer_client(fd);
    close(fd);
    return NULL;
}

int main(void) {
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    bind(srv, (struct sockaddr *)&addr, sizeof(addr));
    listen(srv, MAX_CLIENTS);

    printf("serveur chat demarre sur le port %d\n", PORT);

    while (1) {
        int *fd = malloc(sizeof(int));
        *fd = accept(srv, NULL, NULL);
        if (*fd < 0) { free(fd); continue; }

        pthread_t tid;
        pthread_create(&tid, NULL, gerer_client, fd);
        pthread_detach(tid);
    }

    close(srv);
    return 0;
}
