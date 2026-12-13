# How a Chat Server in C Works: From One Client to Many

This is a study guide for an iOS developer who knows Swift and is new to C and network programming. It explains a small chat server, one idea at a time. People connect to the server from a terminal using a tool called `nc`.

## 1. What we are building

A server is a program that waits for other programs to connect to it. A client is a program that connects.

In this project the server is written in C. The client is `nc` (netcat), a small terminal tool that connects to a server, sends whatever you type, and prints whatever comes back. Later, an iPhone app will be a client too.

The project has been built in two stages so far:

- **Part 1:** an echo server. One client connects, types something, and the server sends the same text back.
- **Part 2 (in progress):** a server that handles many clients at once, using a function called `poll()`.

## 2. The kernel, and why we ask it for things

The kernel is the core of the operating system. It controls the network hardware. A normal program is not allowed to touch the network directly, so it asks the kernel to do it. Such a request is called a **system call**.

`socket`, `bind`, `listen`, `accept`, `recv`, `send`, `poll` and `close` are all ways of asking the kernel to do something.

A system call can fail. These calls return `-1` when they fail, so the program checks the result every time:

```c
if (fd < 0) { perror("socket"); exit(1); }
```

`perror` prints a readable reason for the failure. `exit(1)` stops the program.

## 3. File descriptors: the ticket numbers

When the kernel opens something for a program, such as a file or a network connection, it keeps the real thing to itself and hands back a small integer. That integer is a **file descriptor**, or **fd**.

Think of a coat check. You hand over your coat and get ticket number 3. You never see where the coat is stored. When you want to do something with it, you show ticket 3.

Every program starts with three fds already in use:

- 0 is keyboard input
- 1 is normal output
- 2 is error output

So in our server, the first socket gets fd 3. The first client gets 4, the second gets 5, and the third gets 6.

## 4. Setting up the server

Four calls get a server ready. Compare them to setting up a phone line:

| Call | What it does | Phone comparison |
|---|---|---|
| `socket()` | Creates a socket, which is one end of a network connection | Buy a phone |
| `bind()` | Attaches the socket to port 9000 | Get a phone number |
| `listen()` | Starts allowing incoming connections | Turn the ringer on |
| `accept()` | Takes the next waiting connection | Pick up a call |

Some details:

- `AF_INET` means IPv4 addresses.
- `SOCK_STREAM` means TCP, which delivers bytes reliably and in order.
- An IP address identifies a machine. A **port** identifies one program on that machine. Our server uses port 9000.
- `htons(9000)` puts the bytes of the port number in the order that networks expect. Without it, the server would listen on port 10275 by mistake.
- `SO_REUSEADDR` lets us restart the server immediately without the error "Address already in use".

## 5. The two kinds of socket

This is the most important idea in Part 1.

The server has **one listening socket** and **one client socket for each connected person**.

Think of a restaurant. The host stands at the door and greets new guests. Once you are seated, you talk to your waiter, and the host goes back to the door.

- The **listening socket** (fd 3) is the host. It only deals with new arrivals. It never carries chat messages.
- A **client socket** (fd 4, 5, 6 and so on) is a waiter. It is a private line to one person.

`accept()` is the moment of handover. You give it the listening socket, and it returns a brand-new fd for the person who just arrived.

## 6. Receiving and sending

A **buffer** is a piece of memory for holding data temporarily. Ours is `char buf[1024]`, which has room for 1024 bytes.

`recv()` copies data that arrived from a client into our buffer, and returns a number `n`:

- `n` greater than 0: that many bytes were received.
- `n` equal to 0: the client disconnected.
- `n` less than 0: an error happened.

`send()` goes in the other direction. It hands bytes to the kernel to deliver to the client. One client fd is used for both directions, like a phone call where both people can speak.

When sending, we send `n` bytes and not the full 1024, because only the first `n` bytes are the real message.

## 7. Blocking: the problem with Part 1

A call **blocks** when it makes the whole program stop and wait.

- `accept()` blocks until somebody connects.
- `recv()` blocks until that one client sends something or disconnects.

With one client this is fine. Now imagine two clients, Alice and Bob. The server calls `recv()` on Alice's socket. Alice is quiet. Bob types ten messages. The server does not notice, because it is frozen, waiting for Alice.

Swift developers usually meet this idea as "do not block the main thread". Our server has only one thread, so when it blocks on one person, everybody waits.

## 8. poll(): waiting for everyone at once

`poll()` solves this. We give the kernel a list of fds and say: "Wake me when any of these has something for me, and tell me which ones."

Think of a waiter. Without `poll()`, the waiter stands at table 1 until table 1 orders, and ignores all the other tables. With `poll()`, the waiter watches the whole room and goes to whichever table raises a hand.

`poll()` does block, but it waits for everyone together instead of for one person. That is the whole trick.

### The list

The list is an array. Each entry is a `struct pollfd`, which has three fields:

- `fd`: which fd to watch.
- `events`: what we want to hear about. **We** fill this in. `POLLIN` means "tell me when there is something to read".
- `revents`: what actually happened. **The kernel** fills this in. The name is short for "returned events".

A Swift developer can picture it as an array of small structs.

The struct is already defined by `<poll.h>`. We use it and do not define it ourselves.

The array has 100 slots, and a variable called `count` says how many are in use. Slot 0 always holds the listening socket. The clients go in slots 1, 2, 3 and so on.

After three people connect, it looks like this:

| Slot | fd | Who |
|---|---|---|
| 0 | 3 | Listening socket |
| 1 | 4 | Alice |
| 2 | 5 | Bob |
| 3 | 6 | Carol |

Here `count` is 4. Slot numbers and fd numbers are different things. Alice is in slot 1, but her fd is 4.

### What POLLIN means depends on the socket

- On the **listening socket**, it means a new person is waiting. We call `accept()`.
- On a **client socket**, it means that person sent data or disconnected. We call `recv()`.

Because something is already waiting, that call returns right away instead of blocking.

### Checking the result

```c
if (fds[0].revents & POLLIN)
```

`revents` can hold several yes/no flags inside one number. The `&` operator asks "is the POLLIN flag switched on?", whatever the other flags say. It is similar to calling `contains` on an `OptionSet` in Swift.

## 9. The event loop

The server repeats the same steps forever. This is called an **event loop**.

```
loop forever:
    wait with poll() until something happens

    if the listening socket is ready:
        accept the new person
        put them in the next free slot
        add 1 to count

    for each client slot:
        if that client is ready:
            receive their data
            do something with it
```

An iOS app works in a similar way. Its main run loop waits for an event, such as a tap, handles it, and waits again.

## 10. A walkthrough, moment by moment

1. The server starts. The list contains only the listening socket. `poll()` waits, and the program uses no CPU.
2. Alice runs `nc localhost 9000`. The kernel puts her connection in a queue. `poll()` wakes up, and slot 0 is ready.
3. The server calls `accept()` and gets fd 4. It puts fd 4 in slot 1, and `count` becomes 2. It goes back to `poll()`.
4. Bob connects. The same thing happens. He gets fd 5 in slot 2, and `count` becomes 3.
5. Bob types "hi". `poll()` wakes up. Slot 0 is not ready, slot 1 is not ready, and slot 2 is ready.
6. The server calls `recv()` on fd 5 and gets "hi". Alice was silent the whole time, and that did not matter.
7. The server goes back to `poll()` and waits again.

## 11. The 100% CPU bug

At one point our server accepted clients and added them to the list, but never called `recv()` on them. With three quiet clients it used 0% CPU. As soon as one of them typed "hi", it jumped to 100%.

The reason: `poll()` reports a socket as ready for as long as unread data is waiting. "hi" was never read, so `poll()` returned immediately every time. The loop ran again and again without doing anything useful.

It is like a doorbell that keeps ringing until you open the door. The fix is to open the door, which means calling `recv()`.

The same happens when a client disconnects. The socket stays "ready" until the server closes it and removes it from the list.

## 12. Where the project is now, and what comes next

- **2a, done:** accept many clients using `poll()`.
- **2b, next:** go through the client slots and call `recv()` on the ones that are ready.
- **2c:** broadcast, which means sending each message to every other client. This makes it a real chat.
- **2d:** when a client disconnects, close their fd and remove them from the list.

## 13. Common mistakes made along the way

- **Writing a function's signature instead of calling it.** `int socket(int domain, int type, int protocol);` describes the function. `socket(AF_INET, SOCK_STREAM, 0)` calls it with real values.
- **Defining `struct pollfd` again.** The header file already provides it.
- **Printing without `\n`.** In a terminal, `printf` normally holds text back until it sees a newline, so the message seems to be missing.
- **Using a variable outside its block.** `client_fd` was declared inside an `if`, so it did not exist after the closing brace. Swift has the same rule.
- **Closing the listening socket inside the loop.** After that, nobody new can connect.

## 14. Glossary

- **Backlog:** the queue of connections waiting for `accept()`.
- **Blocking:** making the program stop and wait.
- **Broadcast:** sending one message to all the other clients.
- **Buffer:** memory that holds data temporarily.
- **Client:** a program that connects to a server.
- **Event loop:** a loop that waits for something to happen, handles it, and waits again.
- **File descriptor (fd):** a number that stands for something the kernel opened for us.
- **Kernel:** the core of the operating system.
- **Listening socket:** the socket that only receives new connections.
- **Port:** a number that identifies one program on a machine.
- **Socket:** one end of a network connection.
- **System call:** a request from a program to the kernel.
- **TCP:** a way of sending bytes over a network reliably and in order.
