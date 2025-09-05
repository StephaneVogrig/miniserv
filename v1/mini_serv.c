#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/select.h>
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

void fatal_error(void)
{
    print_error("Fatal error");
    exit (1);
}

int socket_create(int port)
{
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
	if (sockfd == -1)
		fatal_error();

	// assign IP, PORT 
    struct sockaddr_in servaddr;
	bzero(&servaddr, sizeof(servaddr));
	servaddr.sin_family = AF_INET; 
	servaddr.sin_addr.s_addr = htonl(2130706433); //127.0.0.1
	servaddr.sin_port = htons(port); 
  
	// Binding newly created socket to given IP and verification 
	if ((bind(sockfd, (const struct sockaddr *)&servaddr, sizeof(servaddr))) != 0)
    {
        close(sockfd);
		fatal_error();
    }

	if (listen(sockfd, 10) != 0)
    {
        close(sockfd);
		fatal_error();
    }

    return sockfd;
}

void notify_other(int exp_fd, int max_fd, char * msg, fd_set *allfds)
{
    // printf("notify other exp_fd: %i max_fd: %i msg: %s\n", exp_fd, max_fd, msg);
    for (int fd = 0; fd <= max_fd; ++fd)
    {
        if (FD_ISSET(fd, allfds) && fd != exp_fd)
        {
            // printf("send exp_fd: %i fd: %i msg: %s\n", exp_fd, fd, msg);
            send(fd, msg, strlen(msg), 0);
        }
    }
}

int run(int port)
{
    int sockfd = socket_create(port);

    fd_set rfds;
    fd_set wfds;
    fd_set allfds;
    FD_ZERO(&allfds);
    FD_SET(sockfd, &allfds);
    int retval;
    int max_fd = sockfd;
    struct sockaddr_in cli;
    socklen_t len_cli = sizeof(cli);
    int client_id[65000];
    char * client_msg[65000];
    int next_id = 0;
    char buff[1024];
    char buff_write[1064];
    int fd;
    int clientfd;

    while (1)
    {
        FD_ZERO(&rfds);
        FD_ZERO(&wfds);
        rfds = allfds;
        wfds = allfds;
        FD_CLR(sockfd, &wfds);

        retval = select(max_fd + 1 , &rfds, &wfds, NULL, NULL);
        if (retval == -1)
            fatal_error();

        // printf("retval: %i\n",retval);

        for (fd = 0; fd <= max_fd; ++fd)
        {
            if (!FD_ISSET(fd, &rfds))
                continue;

            if (fd == sockfd)
            {
                clientfd = accept(sockfd, (struct sockaddr *)&cli, &len_cli);
                if (clientfd >= 0)
                {
                    // register client
                    FD_SET(clientfd, &allfds);
                    if (max_fd < clientfd)
                        max_fd = clientfd;
                    client_id[clientfd] = next_id++;
                    client_msg[clientfd] = NULL;
                    sprintf(buff_write, "server: client %d just arrived\n", client_id[clientfd]);
                    notify_other(clientfd, max_fd, buff_write, &wfds);
                }
            }
            else
            {
                int len_read = recv(fd, buff, 1023, 0);
                if (len_read <= 0)
                {
                    //remove client
                    FD_CLR(fd, &allfds);
                    sprintf(buff_write, "server: client %d just left\n", client_id[fd]);
                    notify_other(fd, max_fd, buff_write, &wfds);
                    free(client_msg[fd]);
                    close(fd);
                }
                else
                {
                    // send msg
                    buff[len_read] = '\0';
                    client_msg[fd] = str_join(client_msg[fd], buff);
                    char * msg;
                    while (extract_message(&client_msg[fd], &msg))
                    {
                        sprintf(buff_write, "client %d: ", client_id[fd]);
                        notify_other(fd, max_fd, buff_write, &wfds);
                        notify_other(fd, max_fd, msg, &wfds);
                        free(msg);
                    }
                }
            }        
        }
    }
    close(sockfd);
    return 0;
}

int main(int argc, char ** argv)
{
    if (argc != 2)
    {
        print_error("Wrong number of arguments");
        return 1;
    }
    return run(atoi(argv[1]));
}
