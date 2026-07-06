Mapare nepersistenta cu nume:

int shm_fd = shm_open("/dev/my_shm",O_CREAT| O_RDWR , 0666);
    if(shm_fd == -1){
        perror("Eroare la shm_open");
        exit(EXIT_FAILURE);
    }

    if(ftruncate(shm_fd, sizeof(shared_data)) == -1){
        perror("Eroare la truncate");
        exit(EXIT_FAILURE);
    }

    shared_data *shm;
    shm = mmap(NULL, sizeof(shared_data), PROT_READ|PROT_WRITE, MAP_SHARED,shm_fd, 0);
    if(shm == MAP_FAILED){
        perror("Eroare la mmap supervisor");
        exit(EXIT_FAILURE);
    }
    shm->(supervisor)_ready = 0;
    shm->(worker_ready) = 0;


void receive_from_worker1(shared_data *shm){
    while(shm->supervisor_ready == 0){
        usleep(1000);
    }

    ...
}

Fifo:

 if(mkfifo("/tmp/my_fifo", 0666) == -1){
        perror("Eroare la mkfifo");
        exit(EXIT_FAILURE);
    }

    int fifo_fd = open("/tmp/my_fifo", O_WRONLY);
    if(fifo_fd == -1){
        perror("Eroare la deschidere fifo");
        exit(EXIT_FAILURE);
    }

Receive from fifo:
read(STDIN_FILENO, &c, 1);
write(fifo_fd, &c, 1);
Send to fifo:

void receive_from_worker1(int fifo_fd, int pipe_fd){

    char c;
    while(read(fifo_fd, &c, 1))
    write(pipe_fd, &transform_count, sizeof(int));
    close(pipe_fd);
    close(fifo_fd);

    read(STDIN_FILENO, &c, 1);
    read(STDIN_FILENO, &transform_count, sizeof(int));
}


Fifo proces:
pid_t pid;
    pid = fork();
    if(pid == -1){
        perror("Eroare la fork");
        exit(EXIT_FAILURE);
    }
    else if(pid == 0){
        close(pipe_fd[1]);

        if(dup2(pipe_fd[0], STDIN_FILENO) == -1){
            perror("Eroare la dup2");
            exit(EXIT_FAILURE);
        }

        if(dup2(fifo_fd, STDOUT_FILENO) == -1){
            perror("Eroare la dup2 stdout");
            exit(EXIT_FAILURE);
        }

        close(fifo_fd);
        execl("/worker1", "worker1", NULL);
        perror("Eroare la execl");
        exit(EXIT_FAILURE);
    }
    else{
        close(pipe_fd[0]);

        if(dup2(fifo_fd, STDIN_FILENO) == -1){
            perror("Eroare la dup2");
            exit(EXIT_FAILURE);
        }
        receive_from_worker1(fifo_fd, pipe_fd[1]);
        wait(NULL);
    }
