#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <time.h>

void EncryptDecrypt(char *inpString) {
  char xorKey = 'P';
  int len = strlen(inpString);
  int i;
  for (i = 0; i < len; i++) {
    if (inpString[i] != '\n')
      inpString[i] = inpString[i] ^ xorKey;
  }
}

bool logged = false;

void handle_client(int cl, int client_id) {
  char msg[1024], response[1024];
  char *command, *argument;
  bool waiting_password = false;
  char pending_user[50];
  char current_user[50];

  while (1) {
    bzero(msg, 1024);
    bzero(response, 1024);

    if (read(cl, msg, 1023) <= 0) {
      printf("[server child %d] The client disconnected.\n", client_id);
      break;
    }

    msg[strcspn(msg, "\n")] = 0;
    if (strlen(msg) == 0)
      continue;
    printf("[server child %d] Received command: %s\n", client_id, msg);

    if (waiting_password) {
      EncryptDecrypt(msg);
      FILE *f = fopen("users.txt", "a");
      if (f) {
        fprintf(f, "%s:%s:W\n", pending_user, msg);
        fclose(f);
        strcpy(response, "200 : User registered successfully\n");
      } else {
        strcpy(response, "500 : Error opening file\n");
      }
      write(cl, response, strlen(response));
      waiting_password = false;
      continue;
    }

    command = strtok(msg, " :");
    argument = strtok(NULL, " :");

    if (command == NULL) {
      strcpy(response, "500 : Empty command received\n");
    } else if (strcmp(command, "QUIT") == 0) {
      strcpy(response, "200 : Disconnected from server.\n");
      write(cl, response, strlen(response));
      break;
    } else if (strcmp(command, "LOGIN") == 0) {
      if (logged) {
        strcpy(response,
               "400 : You are already logged in. Please LOGOUT first.\n");
      } else if (argument) {
        FILE *f = fopen("users.txt", "r");
        if (!f) {
          strcpy(response, "400 : Couldn't open users file");
        } else {
          char line[256];
          char file_pass[100];
          char file_flag[10] = "W";
          bool found = false;
          while (fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\n")] = 0;
            char *p_user = strtok(line, ":");
            char *p_pass = strtok(NULL, ":");
            char *p_flag = strtok(NULL, ":");

            if (p_user && strcmp(p_user, argument) == 0) {
              found = true;
              if (p_pass)
                strcpy(file_pass, p_pass);
              else
                strcpy(file_pass, "");
              if (p_flag)
                strcpy(file_flag, p_flag);
              break;
            }
          }
          fclose(f);
          if (found) {
            if (strcmp(file_flag, "B") == 0) {
              sprintf(response, "403 : User %s is blacklisted. Access denied.\n",
                      argument);
            } else {
              char password[100];
              sprintf(response, "200 : User %s found. Enter the password:\n",
                      argument);
              write(cl, response, strlen(response));
              int n = read(cl, password, sizeof(password) - 1);
              if (n > 0) {
                password[n] = 0;
                password[strcspn(password, "\n")] = 0;
                EncryptDecrypt(password);
                if (strcmp(password, file_pass) == 0) {
                  logged = true;
                  strcpy(current_user, argument);
                  sprintf(response, "200 : Connected successfully.\n");
                } else {
                  sprintf(response, "400 : Incorrect password.\n");
                }
              }
            }
          } else {
            sprintf(response, "400 : User %s not found\n", argument);
          }
        }
      } else
        strcpy(response, "400 : Missing username\n");
    } else if (strcmp(command, "LOGOUT") == 0) {
      if (logged) {
        logged = false;
        current_user[0] = 0;
        strcpy(response, "200 : You have logged out. You can login again.\n");
      } else {
        strcpy(response, "400 : You are not logged in.\n");
      }
    } else if (strcmp(command, "REGISTER") == 0) {
      if (logged) {
        strcpy(response,
               "400 : You are logged in. Logout to register a new user.\n");
      } else if (argument) {
        FILE *f = fopen("users.txt", "a+");
        if (!f) {
          perror("Error at fopen users file");
          return;
        }

        char line[256];
        bool found = false;
        rewind(f);
        while (fgets(line, sizeof(line), f)) {
          line[strcspn(line, "\n")] = 0;
          char *p_user = strtok(line, ":");
          if (p_user && strcmp(p_user, argument) == 0) {
            found = true;
            break;
          }
        }
        if (!found) {
          sprintf(response, "200: Registering user %s. Enter a password:\n", argument);
          waiting_password = true;
          strcpy(pending_user, argument);
        } else {
          strcpy(response, "400 : User already exists. Please LOGIN\n");
        }
        fclose(f);
      } else {
        strcpy(response, "400 : Missing username\n");
      }
    } else if (strcmp(command, "DEL") == 0) {
      if (logged && strcmp(current_user, "admin") == 0) {
        if (argument) {
          FILE *f = fopen("users.txt", "r");
          FILE *temp = fopen("temp.txt", "w");
          bool found = false;
          if (!f || !temp) {
            strcpy(response, "500 : Server error opening files");
          } else {
            char line[256];
            found = false;
            while (fgets(line, sizeof(line), f)) {
              char line_copy[256];
              strcpy(line_copy, line);
              char *p_user = strtok(line_copy, ":");
              if (p_user && strcmp(p_user, argument) == 0) {
                found = true;
              } else {
                fputs(line, temp);
              }
            }
          }
          if (f)
            fclose(f);
          if (temp)
            fclose(temp);
          if (found) {
            remove("users.txt");
            rename("temp.txt", "users.txt");
            sprintf(response, "200 : User %s deleted successfully.\n",
                    argument);
          } else {
            remove("temp.txt");
            sprintf(response, "400 : User %s not found\n", argument);
          }
        } else
          strcpy(response, "400 : Missing username\n");
      } else {
        strcpy(response, "403: You are not logged in as administrator!");
      }
    } else if (strcmp(command, "BLACKLIST") == 0) {
      if (logged && strcmp(current_user, "admin") == 0) {
        if (argument) {
          FILE *f = fopen("users.txt", "r");
          FILE *temp = fopen("temp.txt", "w");
          bool found = false;
          bool already_blacklisted = false;
          char line[100];
          if (!f || !temp) {
            strcpy(response, "500 : Server error opening files");
            if (f)
              fclose(f);
            if (temp)
              fclose(temp);
          } else {
            while (fgets(line, sizeof(line), f)) {
              char line_copy[100];
              strcpy(line_copy, line);
              line_copy[strcspn(line_copy, "\n")] = 0;
              char *p_user = strtok(line_copy, ":");
              char *p_pass = strtok(NULL, ":");
              char *p_flag = strtok(NULL, ":");

              if (p_user && strcmp(p_user, argument) == 0) {
                found = true;
                if (p_flag && strcmp(p_flag, "B") == 0) {
                  already_blacklisted = true;
                  fputs(line, temp);
                } else {
                  fprintf(temp, "%s:%s:B\n", p_user, p_pass ? p_pass : "");
                }
              } else {
                fputs(line, temp);
              }
            }
            fclose(f);
            fclose(temp);
            if (found) {
              if (already_blacklisted) {
                remove("temp.txt");
                sprintf(response, "400 : User %s is already blacklisted.\n", argument);
              } else {
                remove("users.txt");
                rename("temp.txt", "users.txt");
                sprintf(response, "200 : User %s has been blacklisted.\n", argument);
              }
            } else {
              remove("temp.txt");
              sprintf(response, "404 : User %s not found.\n", argument);
            }
          }
        } else {
          strcpy(response, "400 : Username missing. Usage: BLACKLIST : \n");
        }
      } else {
        strcpy(response,"403 : Access denied. Only 'admin' can use this command.\n");
      }
    } else if (strcmp(command, "DOWNLOAD") == 0) {
      if (logged) {
        if (argument) {
          FILE *f = fopen(argument, "rb");
          if (!f) {
            sprintf(response, "404 : File not found\n");
          } else {
            fseek(f, 0L, SEEK_END);
            long file_size = ftell(f);
            rewind(f);
            sprintf(response, "200 : SIZE : %ld\n", file_size);
            write(cl, response, strlen(response));
            char ack[3];
            read(cl, ack, sizeof(ack));
            char buffer[1024];
            int bytes_read;
            while ((bytes_read = fread(buffer, 1, sizeof(buffer), f)) > 0) {
              write(cl, buffer, bytes_read);
            }
            fclose(f);
            continue;
          }
        } else
          strcpy(response, "400 : Filename missing\n");
      } else {
        strcpy(response, "403 : Please login first\n");
      }
    } else if (strcmp(command, "UPLOAD") == 0) {
      if (logged) {
        if (argument) {
          sprintf(response, "200 : READY for upload");
          write(cl, response, strlen(response));
          char size_msg[100];
          bzero(size_msg, 100);

          if (read(cl, size_msg, sizeof(size_msg)) <= 0) {
            break;
          }
          long file_size = 0;
          if (sscanf(size_msg, "SIZE : %ld", &file_size) == 1) {
            write(cl, "ACK", 3);
            FILE *f = fopen(argument, "wb");
            if (!f) {
              perror("[server] File open error");
            }

            char buffer[1024];
            long total_received = 0;
            int bytes_read;

            while (total_received < file_size) {
              bytes_read = read(cl, buffer, sizeof(buffer));
              if (bytes_read <= 0)
                break;
              if (f)
                fwrite(buffer, 1, bytes_read, f);
              total_received += bytes_read;
            }
            if (f)
              fclose(f);
            continue;
          }
        } else
          strcpy(response, "400 : Filename missing\n");
      } else {
        strcpy(response, "403 : Please login first\n");
      }
    } else if (strcmp(command, "DELETE") == 0) {
      if (logged) {
        if (argument) {
          struct stat path_stat;
          if (stat(argument, &path_stat) == 0) {
            if (S_ISDIR(path_stat.st_mode)) {
              if (rmdir(argument) == 0)
                strcpy(response, "200 : Directory deleted");
              else
                sprintf(response, "500 : Error deleting directory");
            } else {
              if (unlink(argument) == 0)
                strcpy(response, "200 : File deleted");
              else
                strcpy(response, "500 : Error deleting file");
            }
          } else {
            strcpy(response, "404 : File/Directory not found");
          }
        } else {
          strcpy(response, "400 : Filename missing\n");
        }
      } else {
        strcpy(response, "403 : Please login first\n");
      }
    } else if (strcmp(command, "INFO") == 0) {
      if (logged) {
        if (argument) {
          struct stat file_stat;
          if (stat(argument, &file_stat) < 0) {
            sprintf(response, "404 : File %s not found or access denied\n",
                    argument);
          } else {
            char *time_str = ctime(&file_stat.st_mtime);
            if (time_str[strlen(time_str) - 1] == '\n') {
              time_str[strlen(time_str) - 1] = '\0';
            }
            sprintf(response,
                    "200 : Metadata for '%s':\n"
                    " - Size: %ld bytes\n"
                    " - Permissions: %o (Octal)\n"
                    " - Last Modified: %s\n",
                    argument, file_stat.st_size, file_stat.st_mode & 0777,
                    time_str);
          }
        } else
          strcpy(response, "400 : Filename missing\n");
      } else {
        strcpy(response, "403 : Please login first\n");
      }
    } else if (strcmp(command, "MKDIR") == 0) {
      if (logged) {
        if (argument) {
          if (mkdir(argument, 0755) == 0) {
            sprintf(response, "200 : Directory %s created successfully\n",
                    argument);
          } else {
            if (errno == EEXIST) {
              sprintf(response, "400 : Directory %s already exists\n",
                      argument);
            } else {
              sprintf(response, "500 : Error creating directory : %d\n", errno);
            }
          }
        } else
          strcpy(response, "400 : Directory name missing\n");
      } else {
        strcpy(response, "403 : Please login first\n");
      }
    } else if (strcmp(command, "LIST") == 0) {
      if (logged) {
        DIR *d;
        struct dirent *dir;
        d = opendir(".");
        if (d) {
          strcpy(response, "200 : \n");
          while ((dir = readdir(d)) != NULL) {
            if (strlen(response) + strlen(dir->d_name) + 2 < 1024) {
              strcat(response, dir->d_name);
              strcat(response, "\n");
            }
          }
          closedir(d);
        } else {
          strcpy(response, "500 : Error listing directory\n");
        }
      } else {
        strcpy(response, "403 : Please login first\n");
      }
    } else if (strcmp(command, "CD") == 0) {
      if (logged) {
        if (argument) {
          if (chdir(argument) == 0) {
            char cwd[100];
            if (getcwd(cwd, sizeof(cwd)) != NULL) {
              sprintf(response, "200 : Changed directory to: %s\n", cwd);
            } else {
              sprintf(response, "200 : Changed directory to %s\n", argument);
            }
          } else {
            sprintf(response, "404 : Directory not found/access denied\n");
          }
        } else
          strcpy(response, "400 : Directory missing\n");
      } else {
        strcpy(response, "403 : Please login first\n");
      }
    } else if (strcmp(command, "HELP") == 0) {
      strcpy(response, "200 : Available commands: LOGIN, LOGOUT, BLACKLIST, REGISTER, DEL, MKDIR, LIST, CD, DOWNLOAD, UPLOAD, DELETE, INFO, HELP, QUIT");
    } else {
      sprintf(response, "404 : Command %s not recognized\n", command);
    }

    write(cl, response, strlen(response));
  }

  close(cl);
  exit(0);
}

int main() {
  int sockfd;
  struct sockaddr_in servaddr, client;
  int client_counter = 0;

  sockfd = socket(AF_INET, SOCK_STREAM, 0);
  if (sockfd == -1) {
    perror("Eroare la socket");
    exit(1);
  }

  int opt = 1;
  setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
  bzero(&servaddr, sizeof(servaddr));
  bzero(&client, sizeof(client));

  servaddr.sin_family = AF_INET;
  servaddr.sin_addr.s_addr = htonl(INADDR_ANY);
  servaddr.sin_port = htons(15555);

  if (bind(sockfd, (struct sockaddr *)&servaddr, sizeof(struct sockaddr)) == -1) {
    perror("Bind error");
    exit(1);
  }

  if (listen(sockfd, 5) == -1) {
    perror("Listen error");
    exit(1);
  }

  printf("[server] Waiting for connections at port %d...\n", 15555);

  while (1) {
    int cl;
    socklen_t length = sizeof(client);

    while (waitpid(-1, NULL, WNOHANG) > 0);

    cl = accept(sockfd, (struct sockaddr *)&client, &length);
    if (cl < 0) {
      perror("[server] Accept error");
      continue;
    }

    client_counter++;
    printf("[server] Client %d has connected.\n", client_counter);

    pid_t pid = fork();
    if (pid < 0) {
      perror("[server] Fork error");
      close(cl);
      continue;
    }

    if (pid == 0) {
      close(sockfd);
      handle_client(cl, client_counter);
    } else {
      close(cl);
    }
  }

  close(sockfd);
  return 0;
}
