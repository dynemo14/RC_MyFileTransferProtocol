#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

extern int errno;
int port;

void EncryptDecrypt(char *inpString)
{
    char xorKey = 'P';
    int len = strlen(inpString);

    for (int i = 0; i < len; i++)
    {
      if(inpString[i] != '\n')
        inpString[i] = inpString[i] ^ xorKey;
    }
}

int main(int argc, char *argv[]) {
  int sockfd;
  struct sockaddr_in server;
  char msg[1024], response[1024];

  if (argc != 3) {
    printf("Syntax: %s <server_adress> <port>\n", argv[0]);
    return -1;
  }

  port = atoi(argv[2]);

  if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) == -1) {
    perror("[client] Error at socket()\n");
    return errno;
  }

  server.sin_family = AF_INET;
  server.sin_addr.s_addr = inet_addr(argv[1]);
  server.sin_port = htons(port);

  if (connect(sockfd, (struct sockaddr *)&server, sizeof(struct sockaddr)) ==
      -1) {
    perror("[client] Erorr at connect()\n");
    return errno;
  }

  printf("[client] Connected to server. Type 'HELP' for commands list\n");

  int encrypt_next = 0;

  while (1) {
    bzero(msg, 1024);
    bzero(response, 1024);

    printf("[client] Command >>");
    fflush(stdout);

    if (read(0, msg, 1024) <= 0) {
      printf("[client] Server disconnected/sent empty response\n");
      break;
    }

    msg[strcspn(msg, "\n")] = 0;

    if (strlen(msg) == 0) {
      continue;
    }

    if (encrypt_next) {
      EncryptDecrypt(msg);
      encrypt_next = 0;
    }

    if (write(sockfd, msg, strlen(msg)) <= 0) {
      perror("[client] Error at write() to server\n");
      break;
    }

    if (read(sockfd, response, 1024) <= 0) {
      perror("[client] Error at read() from server\n");
      break;
    }

    if (strstr(response, "Enter the password") || strstr(response, "Enter a password")) {
            encrypt_next = 1;
    }

    if (strncmp(msg, "DOWNLOAD", 8) == 0 && strstr(response, "200 : SIZE")) {
      long file_size = 0;
      sscanf(response, "200 : SIZE : %ld", &file_size);

      char *filename = strchr(msg, ':');
      if (filename) {
        filename++;
        while (*filename == ' ')
          filename++;

        FILE *f = fopen(filename, "wb");
        if (!f) {
          printf("Error at fopen in client");
        }

        write(sockfd, "ACK", 3);

        char buffer[1024];
        long total_received = 0;
        int bytes_received;
        printf("[client] Downloading %ld bytes...\n", file_size);

        while (total_received < file_size) {
          bytes_received = read(sockfd, buffer, 1024);
          if (bytes_received <= 0)
            break;
          fwrite(buffer, 1, bytes_received, f);
          total_received += bytes_received;
        }
        if (f)
          fclose(f);
        printf("[client] Download complete.\n");
        continue;
      }
    }

    if (strncmp(msg, "UPLOAD", 6) == 0 && strstr(response, "200 : READY")) {
      char *filename = strchr(msg, ':');
      if (filename) {
        filename += 1;
        while (*filename == ' ')
          filename++;

        FILE *f = fopen(filename, "rb");
        if (!f) {
          printf("[client] Error: File not found locally.\n");
          continue;
        }

        fseek(f, 0L, SEEK_END);
        long file_size = ftell(f);
        rewind(f);

        char size_msg[100];
        sprintf(size_msg, "SIZE : %ld", file_size);
        write(sockfd, size_msg, strlen(size_msg));


        char ack[4];
        bzero(ack, 4);

        if (read(sockfd, ack, 3) <= 0) {
          perror("[client] Error ACK");
          break;
        }

        if (strncmp(ack, "ACK", 3) != 0) {
            printf("[client] Server refused upload. Message: %s\n", ack);
            char error_buffer[100];
            read(sockfd, error_buffer, 100);
            printf("%s\n", error_buffer);

            fclose(f);
            continue;
        }

        printf("[client] Uploading %ld bytes...\n", file_size);
        char buffer[1024];
        int bytes_read;

        while ((bytes_read = fread(buffer, 1, sizeof(buffer), f)) > 0) {
          write(sockfd, buffer, bytes_read);
        }

        fclose(f);
        printf("[client] Upload complete.\n");
        continue;
      }
    }

    printf("[server] %s\n", response);

    if (strstr(response, "Disconnected")) {
      printf("[client] Disconnect initiated by server\n");
      break;
    }
  }

  close(sockfd);
  return 0;
}
