#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT 9090
#define BUF_SIZE 512

int sock;

// thread qui ecoute les messages entrants
void *recevoir(void *arg) {
    char buf[BUF_SIZE];
    int n;
    while ((n = read(sock, buf, sizeof(buf) - 1)) > 0) {
        buf[n] = '\0';
        printf("%s", buf);
        fflush(stdout);
    }
    printf("connexion perdue\n");
    exit(0);
    return NULL;
}

int main(int argc, char *argv[]) {
    const char *ip = argc > 1 ? argv[1] : "127.0.0.1";

    sock = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    inet_pton(AF_INET, ip, &addr.sin_addr);

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        return 1;
    }

    // demander le pseudo
    char pseudo[32];
    printf("votre pseudo: ");
    fgets(pseudo, sizeof(pseudo), stdin);
    write(sock, pseudo, strlen(pseudo));

    printf("connecte! tapez vos messages (/msg <pseudo> <texte> pour un message prive)\n\n");

    // lancer le thread de reception
    pthread_t tid;
    pthread_create(&tid, NULL, recevoir, NULL);
    pthread_detach(tid);

    // boucle d'envoi (thread principal)
    char msg[BUF_SIZE];
    while (fgets(msg, sizeof(msg), stdin)) {
        write(sock, msg, strlen(msg));
    }

    close(sock);
    return 0;
}
