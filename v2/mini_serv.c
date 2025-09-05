#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <stdio.h>

int extract_message(char **buf, char **msg)
{
	char	*newbuf;
	int	i;

	*msg = 0;
	if (*buf == 0)
		return (0);
	i = 0;
	while ((*buf)[i])
	{
		if ((*buf)[i] == '\n')
		{
			newbuf = calloc(1, sizeof(*newbuf) * (strlen(*buf + i + 1) + 1));
			if (newbuf == 0)
				return (-1);
			strcpy(newbuf, *buf + i + 1);
			*msg = *buf;
			(*msg)[i + 1] = 0;
			*buf = newbuf;
			return (1);
		}
		i++;
	}
	return (0);
}

char *str_join(char *buf, char *add)
{
	char	*newbuf;
	int		len;

	if (buf == 0)
		len = 0;
	else
		len = strlen(buf);
	newbuf = malloc(sizeof(*newbuf) * (len + strlen(add) + 1));
	if (newbuf == 0)
		return (0);
	newbuf[0] = 0;
	if (buf != 0)
		strcat(newbuf, buf);
	free(buf);
	strcat(newbuf, add);
	return (newbuf);
}

void print_error(char * msg)
{
    write(2, msg, strlen(msg));
    write(2, "\n", 1);
}

void fatal_error()
{
    print_error("Fatal error");
    exit(1);
}

int socket_create(int port) {
	int sockfd;
	struct sockaddr_in servaddr; 

	// socket create and verification 
	sockfd = socket(AF_INET, SOCK_STREAM, 0); 
	if (sockfd == -1)
        fatal_error();
	else
		printf("Socket successfully created..\n"); 
	bzero(&servaddr, sizeof(servaddr)); 

	// assign IP, PORT 
	servaddr.sin_family = AF_INET; 
	servaddr.sin_addr.s_addr = htonl(2130706433); //127.0.0.1
	servaddr.sin_port = htons(port); 
  
	// Binding newly created socket to given IP and verification 
	if ((bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr))) != 0)
    {
        close(sockfd);
        fatal_error();
    }
	else
		printf("Socket successfully binded..\n");

	if (listen(sockfd, 10) != 0)
    {
        close(sockfd);
        fatal_error();
    }
    return sockfd;
}

void close_all(fd_set * allrfds, int max_fd)
{
    for (int fd = 0; fd <= max_fd; ++fd)
    {
        if (FD_ISSET(fd, allrfds))
            close(fd);
    }
}

typedef struct s_client {
    int id;
    char * buf;
} t_client;

void broadcast(int exp_fd, int max_fd, fd_set *wfds, char * msg)
{
    for (int fd = 0; fd <= max_fd; ++fd)
    {
        if (FD_ISSET(fd, wfds) && fd != exp_fd)
            send(fd, msg, strlen(msg), 0);
    }
}

void run(int socket_fd)
{
    printf("run on socket fd: %i \n", socket_fd);

    fd_set rfds;
    fd_set wfds;
    fd_set allrfds;
    int max_fd = socket_fd;
    t_client clients[1024];
    bzero(clients, sizeof(clients));
    int next_id = 0;
    char buf_write[40];

    FD_ZERO(&allrfds);
    FD_SET(socket_fd, &allrfds);
    while (1)
    {
        // printf("waiting for data ...\n");
        FD_ZERO(&rfds);
        FD_ZERO(&wfds);
        rfds = allrfds;
        wfds = allrfds;
        FD_CLR(socket_fd, &wfds);

        if (select(max_fd + 1, &rfds, &wfds, NULL, NULL) == -1)
        {
            close_all(&allrfds, max_fd);
            fatal_error();
        }
        // printf("data incoming\n");
        for (int fd = 0; fd <= max_fd; ++fd)
        {
            if (!FD_ISSET(fd, &rfds))
                continue;

            // printf("on fd: %i\n", fd);
            if (fd == socket_fd)
            {
                int client_fd;
                struct sockaddr_in cli;
                socklen_t len = sizeof(cli);
                client_fd = accept(socket_fd, (struct sockaddr *)&cli, &len);
                // printf("add client fd: %i\n", client_fd);
                if (client_fd >= 0) { 
                    clients[client_fd].id = next_id++;
                    FD_SET(client_fd, &allrfds);
                    if (client_fd > max_fd)
                        max_fd = client_fd;
                    bzero(buf_write, sizeof(buf_write));
                    sprintf(buf_write, "server: client %d just arrived\n", clients[client_fd].id);
                    broadcast(fd, max_fd, &wfds, buf_write);
                }
            }
            else
            {
                int buf_read_size = 1024;
                char buf_read[1024];
                ssize_t len_read = 0;

                bzero(buf_read, sizeof(buf_read));
                len_read = recv(fd, buf_read, buf_read_size - 1, 0);
                if (len_read <= 0)
                {
                    // printf("remove client\n");
                    close(fd);
                    FD_CLR(fd, &allrfds);
                    free(clients[fd].buf);
                    clients[fd].buf = NULL;
                    bzero(buf_write, sizeof(buf_write));
                    sprintf(buf_write, "server: client %d just left\n", clients[fd].id);
                    broadcast(fd, max_fd, &wfds, buf_write);
                }
                else
                {
                    buf_read[len_read] = '\0';
                    // printf("receive message\n");
                    clients[fd].buf = str_join(clients[fd].buf, buf_read);
                    char * msg = NULL;
                    while (extract_message(&clients[fd].buf, &msg))
                    {
                        bzero(buf_write, sizeof(buf_write));
                        sprintf(buf_write, "client %d: ", clients[fd].id);
                        broadcast(fd, max_fd, &wfds, buf_write);
                        broadcast(fd, max_fd, &wfds, msg);
                        free(msg);
                        msg = NULL;
                    }
                }
            }
        }
    }
}

int main(int argc, char ** argv)
{
    if (argc != 2)
    {
        print_error("Wrong number of arguments");
        exit(1);
    }
    int port = atoi(argv[1]);
    int socket_fd = socket_create(port);
    run(socket_fd);
    close(socket_fd);
    return 0;
}