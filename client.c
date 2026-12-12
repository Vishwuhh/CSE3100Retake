#define _GNU_SOURCE // MUST BE LINE 1

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <netdb.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <time.h>

#define PORT "3119"
#define LINE_SIZE 100
#define CONNECT_ATTEMPTS 20

#include "socketio.c"

void *get_in_addr(struct sockaddr *sa)
{
    if (sa->sa_family == AF_INET)
        return &((struct sockaddr_in *)sa)->sin_addr;

    return &((struct sockaddr_in6 *)sa)->sin6_addr;
}

int send_int(int sid, int value)
{
    char buf[64];
    int n = snprintf(buf, sizeof buf, "%d\n", value);

    if (n < 0 || (size_t)n >= sizeof buf)
        return -1;

    return send_all(sid, buf, (size_t)n);
}

int main(int argc, char *argv[])
{
    struct addrinfo hints, *servinfo, *p = NULL;
    int sockfd = -1;
    int last_error = 0;
    char address[INET6_ADDRSTRLEN];
    char buf[LINE_SIZE];
    int status = EXIT_FAILURE;

    if (argc != 2) {
        fprintf(stderr, "usage: client hostname\n");
        return EXIT_FAILURE;
    }

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    int rv = getaddrinfo(argv[1], PORT, &hints, &servinfo);
    if (rv != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rv));
        return EXIT_FAILURE;
    }

    for (int attempt = 0; attempt < CONNECT_ATTEMPTS; attempt++) {
        for (p = servinfo; p != NULL; p = p->ai_next) {
            sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);

            if (sockfd == -1) {
                last_error = errno;
                continue;
            }

            if (connect(sockfd, p->ai_addr, p->ai_addrlen) == 0)
                break;

            last_error = errno;
            close(sockfd);
            sockfd = -1;
        }

        if (p != NULL)
            break;

        if (attempt + 1 < CONNECT_ATTEMPTS) {
            struct timespec delay = {0, 100000000L};

            while (nanosleep(&delay, &delay) == -1 && errno == EINTR)
                ;
        }
    }

    if (p == NULL) {
        errno = last_error;
        perror("client: connect");
        fprintf(stderr, "client: failed to connect\n");
        freeaddrinfo(servinfo);
        return 2;
    }

    inet_ntop(p->ai_family, get_in_addr(p->ai_addr),
              address, sizeof address);

    printf("client: connecting to %s\n", address);
    freeaddrinfo(servinfo);

    int min = 1;
    int max;

    if (recv_lines(sockfd, buf, sizeof buf) < 0)
        goto cleanup;

    if (sscanf(buf, "%d", &max) != 1 || max < min) {
        fprintf(stderr, "Invalid maximum value.\n");
        goto cleanup;
    }

    printf("%s", buf);

    while (min <= max) {
        int guess = min + (max - min) / 2;
        int result;

        printf("My guess: %d\n", guess);

        if (send_int(sockfd, guess) < 0)
            goto cleanup;

        if (recv_lines(sockfd, buf, sizeof buf) < 0)
            goto cleanup;

        if (sscanf(buf, "%d", &result) != 1) {
            fprintf(stderr, "Invalid server response.\n");
            goto cleanup;
        }

        if (result == 0) {
            char *message = buf + 1;

            printf("0\n");

            if (*message == '\n')
                message++;

            if (*message == '\0') {
                if (recv_lines(sockfd, buf, sizeof buf) < 0)
                    goto cleanup;

                message = buf;
            }

            printf("%s", message);
            status = EXIT_SUCCESS;
            goto cleanup;
        }

        printf("%s", buf);

        if (result == 1 && guess < max)
            min = guess + 1;
        else if (result == -1 && guess > min)
            max = guess - 1;
        else {
            fprintf(stderr,
                    "Invalid server response or inconsistent range.\n");
            goto cleanup;
        }
    }

cleanup:
    close(sockfd);
    return status;
}