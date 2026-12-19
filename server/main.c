#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

int main()
{
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0)
  {
    perror("socket");
    exit(1);
  }

  int opt = 1;

  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(9000);       // htons = host-to-network byte order
  addr.sin_addr.s_addr = INADDR_ANY; // accept connections on any interface

  if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
  {
    perror("setsocketopt");
    exit(1);
  }

  if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
  {
    perror("bind");
    exit(1);
  }

  if (listen(fd, 10) < 0)
  {
    perror("listen");
    exit(1);
  }

  struct pollfd fds[100];

  fds[0].fd = fd;
  fds[0].events = POLLIN;

  // make a counter how many slots  r used
  int count = 1;

  while (1)
  {
    int poll_fd = poll(fds, count, -1);
    if (poll_fd < 0)
    {
      perror("poll");
      exit(1);
    }
    if (fds[0].revents & POLLIN)
    {
      int client_fd = accept(fd, NULL, NULL);
      if (client_fd < 0)
      {
        perror("accept");
        exit(1);
      }

      printf("client connected! fd = %d\n", client_fd);

      fds[count].fd = client_fd;
      fds[count].events = POLLIN;
      count++;
    }

    for (int i = 1; i < count; i++)
    {
      if (fds[i].revents & POLLIN)
      {
        char buf[1024];
        ssize_t n = recv(fds[i].fd, buf, sizeof(buf), 0); // the fd in slot i

        if (n > 0)
        {
          printf("%.*s", (int)n, buf);

          for (int j = 1; j < count; j++) // j = who RECEIVES it
          {
            if (j == i)
              continue;                 // skip the sender
            send(fds[j].fd, buf, n, 0); // the fd in slot j
          }
        }
        else if (n == 0)
        {
          printf("Client disconnected\n");
        }
      }
    }

    // int client_fd = accept(fd, NULL, NULL);
    // if (client_fd < 0)
    // {
    //   perror("accept");
    //   exit(1);
    // }

    // printf("client connected! fd = %d\n", client_fd);

    // char buf[1024];

    // while (1)
    // {
    //   ssize_t n = recv(client_fd, buf, sizeof(buf), 0);

    //   if (n > 0)
    //   {
    //     printf("%.*s", (int)n, buf);
    //     send(client_fd, buf, n, 0);
    //   }
    //   else if (n == 0)
    //   {
    //     printf("Client disconnected\n");
    //     break;
    //   }
    //   else
    //   {
    //     perror("recv");
    //     break;
    //   }
    // }
  }
  close(fd);
}