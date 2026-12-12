#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#include <pthread.h>

#define PORT "3119"
#define BACKLOG 10

void *get_in_addr(struct sockaddr *sa)
{
    if (sa->sa_family == AF_INET) {
        return &(((struct sockaddr_in *)sa)->sin_addr);
    }

    return &(((struct sockaddr_in6 *)sa)->sin6_addr);
}

int create_handler(int new_fd, int r);

int main(void)
{
    int sockfd, new_fd;
    struct addrinfo hints, *servinfo, *p;
    struct sockaddr_storage their_addr;
    socklen_t sin_size;
    int yes = 1;
    char s[INET6_ADDRSTRLEN];
    int rv;

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    if ((rv = getaddrinfo(NULL, PORT, &hints, &servinfo)) != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rv));
        return 1;
    }

    for (p = servinfo; p != NULL; p = p->ai_next) {
        if ((sockfd = socket(p->ai_family, p->ai_socktype,
                             p->ai_protocol)) == -1) {
            perror("server: socket");
            continue;
        }

        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes,
                       sizeof(int)) == -1) {
            perror("setsockopt");
            exit(1);
        }

        if (bind(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
            close(sockfd);
            perror("server: bind");
            continue;
        }

        break;
    }

    if (p == NULL) {
        freeaddrinfo(servinfo);
        fprintf(stderr, "server: failed to bind\n");
        exit(1);
    }

    freeaddrinfo(servinfo);

    if (listen(sockfd, BACKLOG) == -1) {
        perror("listen");
        exit(1);
    }

    printf("server: waiting for connections...\n");

    srand(3100);

    while (1) {
        sin_size = sizeof their_addr;
        new_fd = accept(sockfd, (struct sockaddr *)&their_addr, &sin_size);

        if (new_fd == -1) {
            perror("accept");
            continue;
        }

        inet_ntop(their_addr.ss_family,
                  get_in_addr((struct sockaddr *)&their_addr),
                  s, sizeof s);

        int r = rand();

        fprintf(stderr,
                "server: got connection from %s. random value is %d\n",
                s, r);

        if (create_handler(new_fd, r) < 0)
            close(new_fd);
    }

    return 0;
}

#define MAX_VALUE 1000
#define MSG_BUF_SIZE 100

typedef struct {
    int v;
    int num_attempts;
    char message[MSG_BUF_SIZE];
} gmn_t;

void gmn_init(gmn_t *pg, int seed)
{
    pg->v = seed % MAX_VALUE + 1;
    pg->num_attempts = 0;
    strcpy(pg->message, "You have not got the right number yet.\n");
}

int gmn_check(gmn_t *pg, int guess)
{
    pg->num_attempts++;

    if (pg->v == guess) {
        snprintf(pg->message, MSG_BUF_SIZE,
                 "It took you %d attempt(s) to guess the number %d.\n",
                 pg->num_attempts, pg->v);
        return 0;
    }

    if (pg->v > guess)
        return 1;

    return -1;
}

char *gmn_get_message(gmn_t *pg)
{
    return pg->message;
}

int gmn_get_max()
{
    return MAX_VALUE;
}

#include "socketio.c"

typedef struct thread_arg_tag {
    int sockfd;
    int random_value;
} thread_arg_t;

void *thread_main(void *arg_in)
{
    thread_arg_t *arg = arg_in;
    int sockfd = arg->sockfd;
    gmn_t gmn;
    char buf[MSG_BUF_SIZE];
    int guess, result, n;

    gmn_init(&gmn, arg->random_value);

    n = snprintf(buf, sizeof buf, "%d\n", gmn_get_max());

    if (n < 0 || (size_t)n >= sizeof buf ||
        send_all(sockfd, buf, (size_t)n) < 0)
        goto cleanup;

    while (1) {
        if (recv_lines(sockfd, buf, sizeof buf) < 0)
            break;

        if (sscanf(buf, "%d", &guess) != 1)
            break;

        result = gmn_check(&gmn, guess);

        if (result == 0)
            n = snprintf(buf, sizeof buf, "0%s", gmn_get_message(&gmn));
        else
            n = snprintf(buf, sizeof buf, "%d\n", result);

        if (n < 0 || (size_t)n >= sizeof buf ||
            send_all(sockfd, buf, (size_t)n) < 0)
            break;

        if (result == 0)
            break;
    }

cleanup:
    close(sockfd);
    free(arg);
    return NULL;
}

int create_handler(int new_fd, int r)
{
    pthread_t tid;
    int rv;

    thread_arg_t *arg = malloc(sizeof(thread_arg_t));

    if (arg == NULL)
        return -1;

    arg->sockfd = new_fd;
    arg->random_value = r;

    rv = pthread_create(&tid, NULL, thread_main, arg);

    if (rv) {
        free(arg);
        return -1;
    }

    pthread_detach(tid);
    return 0;
}
