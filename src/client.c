#include <arpa/inet.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define handle_error(msg)                                                                          \
  do {                                                                                             \
    perror(msg);                                                                                   \
    exit(EXIT_FAILURE);                                                                            \
  } while (0)

#define MAX_MSG 1024

struct client_info {
  int fd;
  int num_msgs;
  FILE *log;
};

int convert(uint8_t *buf, ssize_t buf_size, char *str, ssize_t str_size) {
  if (buf == NULL || str == NULL || buf_size <= 0 || str_size < (buf_size * 2 + 1)) {
    return -1;
  }

  for (int i = 0; i < buf_size; i++)
    sprintf(str + i * 2, "%02X", buf[i]);
  str[buf_size * 2] = '\0';

  return 0;
}

void *sender_thread(void *arg) {
  struct client_info *info = (struct client_info *)arg;

  for (int i = 0; i < info->num_msgs; i++) {
    uint8_t random_bytes[16];
    char hex[33];    // 16 * 2 + 1,
    uint8_t out[34]; // 16* 2 + 1 + 1, for newline and type.

    getentropy(random_bytes, sizeof(random_bytes));
    if (convert(random_bytes, sizeof(random_bytes), hex, sizeof(hex)) != 0) {
      exit(EXIT_FAILURE);
    }

    out[0] = 0;
    memcpy(out + 1, hex, 32);
    out[33] = '\n';

    size_t sent = 0;
    while (sent < sizeof(out)) {
      ssize_t sent_bytes = send(info->fd, out + sent, sizeof(out) - sent, MSG_NOSIGNAL);
      if (sent_bytes <= 0) {
        exit(EXIT_FAILURE);
      }
      sent += (size_t)sent_bytes;
    }
  }

  uint8_t kill_msg[2] = {1, '\n'};
  size_t end_sent = 0;
  while (end_sent < sizeof(kill_msg)) {
    ssize_t sent_bytes =
        send(info->fd, kill_msg + end_sent, sizeof(kill_msg) - end_sent, MSG_NOSIGNAL);
    end_sent += (size_t)sent_bytes;
  }
  return 0;
}

void *receiver_thread(void *arg) {
  struct client_info *info = (struct client_info *)arg;

  uint8_t buf[MAX_MSG + 6];
  size_t filled = 0;

  for (;;) {
    if (filled >= 1 && buf[0] == 1) {
      if (filled >= 2) {
        return 0;
      }
    }

    if (filled > 7 && buf[0] == 0) {
      uint8_t *newline = memchr(buf + 7, '\n', filled - 7);

      if (newline != NULL) {
        size_t msg_len = (size_t)(newline - buf) + 1;

        uint32_t ip;
        uint16_t port;
        memcpy(&ip, buf + 1, 4);
        memcpy(&port, buf + 5, 2);

        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &ip, ip_str, sizeof(ip_str));

        size_t payload_len = msg_len - 8; // 7 for header and 1 for \n
        char payload[MAX_MSG];
        memcpy(payload, buf + 7, payload_len);
        payload[payload_len] = '\0';
        fprintf(info->log, "%-15s%-10u%s\n", ip_str, ntohs(port), payload);
        printf("%-15s%-10u%s\n", ip_str, ntohs(port), payload);

        memmove(buf, buf + msg_len, filled - msg_len);
        filled -= msg_len;
        continue;
      }
    }

    if (filled == sizeof(buf)) {
      return 0;
    }

    ssize_t bytes_read = read(info->fd, buf + filled, sizeof(buf) - filled);
    if (bytes_read <= 0) {
      return 0;
    }
    filled += (size_t)bytes_read;
  }
  return 0;
}

int main(int argc, char *argv[]) {

  if (argc != 5) {
    fprintf(stderr, "tma, argc");
    exit(EXIT_FAILURE);
  }

  struct sockaddr_in addr;
  int sfd;
  char *ADDR = argv[1];
  int PORT = atoi(argv[2]);
  int msgs = atoi(argv[3]);
  char *file_path = argv[4];

  sfd = socket(AF_INET, SOCK_STREAM, 0);

  if (sfd == -1) {
    handle_error("socket");
  }

  memset(&addr, 0, sizeof(struct sockaddr_in));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(PORT);

  if (inet_pton(AF_INET, ADDR, &addr.sin_addr) <= 0) {
    handle_error("inet_pton");
  }

  int res = connect(sfd, (struct sockaddr *)&addr, sizeof(struct sockaddr_in));
  if (res == -1) {
    handle_error("connect");
  }

  FILE *log = fopen(file_path, "w");
  if (log == NULL) {
    handle_error("fopen");
  }

  struct client_info info;
  info.fd = sfd;
  info.num_msgs = msgs;
  info.log = log;
  pthread_t sender_tid, receiver_tid;

  pthread_create(&sender_tid, NULL, sender_thread, &info);
  pthread_create(&receiver_tid, NULL, receiver_thread, &info);

  pthread_join(sender_tid, NULL);
  pthread_join(receiver_tid, NULL);

  fclose(log);
  close(sfd);
  return 0;
}
