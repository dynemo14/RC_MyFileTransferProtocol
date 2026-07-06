#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <string.h>
#include <wait.h>

int main() {
    int sv[2];
    pid_t pid;
    char buffer[256];
    struct timeval start, end;

    socketpair(AF_UNIX, SOCK_STREAM, 0, sv);
    pid = fork();
    if(pid < 0) {
        perror("Eroare la fork");
        exit(EXIT_FAILURE);
    }
    else if(pid == 0){
        close(sv[0]);
        for(int i = 1; i <= 4; i++){
            read(sv[1], buffer, sizeof(buffer));
            printf("Child: received '%s\n", buffer);

            sleep(1);
            snprintf(buffer, sizeof(buffer), "echo reply");
            write(sv[1], buffer, strlen(buffer) + 1);
        }
    }
    else{
        close(sv[1]);

        for(int i = 1; i<=4; i++){
            snprintf(buffer, sizeof(buffer), "ping %d", i);
            gettimeofday(&start, NULL);
            write(sv[0], buffer, strlen(buffer) + 1);

            read(sv[0], buffer, sizeof(buffer));
            gettimeofday(&end, NULL);

            double rtt = (end.tv_sec - start.tv_sec) * 1000.0;
            rtt += (end.tv_usec - start.tv_usec) / 1000.0;

            printf("Parent: received '%s' from child | RTT = %.2f ms\n", buffer, rtt);
        }

        close(sv[0]);
        wait(NULL);
    }

}
