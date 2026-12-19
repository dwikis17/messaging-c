#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 9000
#define MAX_FDS 100 // slot 0 is the listener, so up to 99 clients
#define BUF_SIZE 1024

// Print what went wrong and stop the program.
static void die(const char *what)
{
  perror(what);
  exit(1);
}

// socket → setsockopt → bind → listen. Returns the listening fd.
static int create_listener(int port)
{
  int listener = socket(AF_INET, SOCK_STREAM, 0);
  if (listener < 0)
    die("socket");

  int opt = 1;
  if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
    die("setsockopt");

  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);       // htons = host-to-network byte order
  addr.sin_addr.s_addr = INADDR_ANY; // accept connections on any interface

  if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0)
    die("bind");

  if (listen(listener, 10) < 0)
    die("listen");

  return listener;
}

// Accept a new client and add it to the end of fds.
static void add_client(int listener, struct pollfd fds[], int *count)
{
  int client_fd = accept(listener, NULL, NULL);
  if (client_fd < 0)
  {
    perror("accept"); // one failed accept shouldn't kill the whole server
    return;
  }

  if (*count == MAX_FDS)
  {
    printf("server full, refusing fd = %d\n", client_fd);
    close(client_fd);
    return;
  }

  fds[*count].fd = client_fd;
  fds[*count].events = POLLIN;
  fds[*count].revents = 0; // poll hasn't looked at this slot yet
  (*count)++;

  printf("client connected! fd = %d\n", client_fd);
}

// Close the client in slot i and fill the gap with the last slot.
static void remove_client(struct pollfd fds[], int *count, int i)
{
  printf("client disconnected, fd = %d\n", fds[i].fd);

  close(fds[i].fd);           // close first, before slot i is overwritten
  fds[i] = fds[*count - 1];   // move the last client into the empty slot
  (*count)--;
}

// Send a message to every client except the sender.
static void broadcast(struct pollfd fds[], int count, int sender, const char *msg, ssize_t len)
{
  for (int j = 1; j < count; j++) // j = who RECEIVES it
  {
    if (j == sender)
      continue; // don't echo it back to the sender
    send(fds[j].fd, msg, len, 0);
  }
}

int main(void)
{
  int listener = create_listener(PORT);
  printf("listening on port %d\n", PORT);

  struct pollfd fds[MAX_FDS];
  int count = 1; // how many slots are in use

  fds[0].fd = listener;
  fds[0].events = POLLIN;

  while (1)
  {
    // The only place the server waits: until someone needs attention.
    if (poll(fds, count, -1) < 0)
      die("poll");

    // Slot 0 ready = someone new is waiting to connect.
    if (fds[0].revents & POLLIN)
      add_client(listener, fds, &count);

    // Slots 1+ ready = a client sent a message or hung up.
    for (int i = 1; i < count; i++)
    {
      if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR)))
        continue; // this client has nothing for us

      char buf[BUF_SIZE];
      ssize_t n = recv(fds[i].fd, buf, sizeof(buf), 0);

      if (n > 0)
      {
        printf("%.*s", (int)n, buf);
        broadcast(fds, count, i, buf, n);
      }
      else
      {
        if (n < 0)
          perror("recv");

        // n == 0 means they hung up. Either way, they're gone.
        remove_client(fds, &count, i);
        i--; // slot i now holds a different client, so check it too
      }
    }
  }

  close(listener);
}
