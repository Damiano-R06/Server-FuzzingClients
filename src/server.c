#include <arpa/inet.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_CLIENTS 128
#define MAX_MSG 1024
#define LISTEN_BACKLOG 32

#define handle_error(msg)                                                                          \
  do {                                                                                             \
    perror(msg);                                                                                   \
    exit(EXIT_FAILURE);                                                                            \
  } while (0)

struct client_info {
  int cfd;
  int c_id;
  struct sockaddr_in addr;
};

int c_id_counter = 1;
static pthread_mutex_t c_id_mutex = PTHREAD_MUTEX_INITIALIZER;

int num_clients;
int done_count = 0;
static pthread_mutex_t done_mutex = PTHREAD_MUTEX_INITIALIZER;

static void *handle_client(void *arg) {
  struct client_info *client = (struct client_info *)arg;

  uint8_t buf[MAX_MSG];
  size_t filled = 0;

  printf("New client: ID %d on socket FD %d\n", client->c_id, client->cfd);

  for (;;) {
    uint8_t *newline = memchr(buf, '\n', filled);

    if (newline != NULL) {
      size_t msg_len = (size_t)(newline - buf) + 1;

      printf("Client %d: type %u, length %zu\n", client->c_id, buf[0], msg_len);
      // echo type 0 msg
      if (buf[0] == 0 && msg_len >= 2) {
        uint8_t out[MAX_MSG + 6];
        out[0] = 0;
        memcpy(out + 1, &client->addr.sin_addr.s_addr, 4);
        memcpy(out + 5, &client->addr.sin_port, 2);
        memcpy(out + 7, buf + 1, msg_len - 1);

        ssize_t bytes_sent = send(client->cfd, out, msg_len + 6, MSG_NOSIGNAL);
        if (bytes_sent == -1) {
          break;
        }
      }

      // catch type 1 msg
      if (buf[0] == 1 && msg_len == 2) {
        pthread_mutex_lock(&done_mutex);
        done_count++;
        if (done_count == num_clients) {
          uint8_t kill_msg[2] = {1, '\n'};
          send(client->cfd, kill_msg, sizeof(kill_msg), MSG_NOSIGNAL);

          exit(EXIT_SUCCESS);
        }
        pthread_mutex_unlock(&done_mutex);
      }

      memmove(buf, buf + msg_len, filled - msg_len);
      filled -= msg_len;
      continue;
    }

    if (filled == MAX_MSG) {
      break;
    }

    ssize_t bytes_r = read(client->cfd, buf + filled, MAX_MSG - filled);
    if (bytes_r <= 0) {
      break;
    }

    filled += (size_t)bytes_r;
  }

  printf("Ending thread for client %d\n", client->c_id);
  close(client->cfd);
  free(client);
  return NULL;
}

int main(int argc, char *argv[]) {

  if (argc != 3) {
    fprintf(stderr, "tma, argc");
    exit(EXIT_FAILURE);
  }

  int PORT = atoi(argv[1]);
  num_clients = atoi(argv[2]);
  struct sockaddr_in addr;
  int sfd;

  sfd = socket(AF_INET, SOCK_STREAM, 0);

  if (sfd == -1) {
    handle_error("socket");
  }

  memset(&addr, 0, sizeof(struct sockaddr_in));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(PORT);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);

  int opt = 1;
  if (setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
    handle_error("setsockopt");
  }

  if (bind(sfd, (struct sockaddr *)&addr, sizeof(struct sockaddr_in)) == -1) {
    handle_error("bind");
  }

  if (listen(sfd, LISTEN_BACKLOG) == -1) {
    handle_error("listen");
  }

  for (;;) {
    struct sockaddr_in client_addr;
    socklen_t client_addr_len = sizeof(client_addr);

    int file_descriptor = accept(sfd, (struct sockaddr *)&client_addr, &client_addr_len);

    if (file_descriptor == -1) {
      handle_error("accept");
    }
    struct client_info *client = malloc(sizeof(struct client_info));

    client->cfd = file_descriptor;
    client->addr = client_addr;
    pthread_mutex_lock(&c_id_mutex);
    client->c_id = c_id_counter++;
    pthread_mutex_unlock(&c_id_mutex);

    pthread_t tid;
    pthread_create(&tid, NULL, handle_client, client);
    pthread_detach(tid);
  }

  if (close(sfd) == -1) {
    handle_error("close");
  }

  return 0;
}
