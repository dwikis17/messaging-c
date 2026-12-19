# Chat Server in C + SwiftUI Client: Progress Log

Several people chat in real time through a C server. They connect from a terminal with `nc` or from an iPhone app built with Network.framework.

**Rule for this project:** I write the code myself. Claude explains, reviews and gives hints.

---

## 📍 Where I am

**Last session:** 19 December 2026

**Next up:** **Part 3: message protocol** (per-client buffers, `/nick`, `/quit`). Start by getting "TCP is a stream" explained.

### Where I left off
- **Part 2 is done.** Clients can join, chat and leave. Tested: when one client leaves, the others keep chatting, a new client can join, CPU stays at 0% and the server stays up.
- Claude wrote 2d and tidied the code into small functions. **Read through `server/main.c` once** so I know what each function does:
  - `create_listener()`: socket → setsockopt → bind → listen (Part 1)
  - `add_client()`: accept and add to the end of `fds`. Refuses when full.
  - `remove_client()`: close the fd, move the last slot into the gap, `count--`
  - `broadcast()`: send to everyone except the sender
  - `main()`: the `poll` event loop

### Pick up here
1. Read `server/main.c` top to bottom and check that every line makes sense. Ask about anything that doesn't.
2. Record the demo: 3 `nc` terminals chatting, one leaving, the others carrying on.
3. Start Part 3 with the explanation, before writing any code.

---

## Roadmap

- [x] **Part 0: Setup**
- [x] **Part 1: Echo server, one client**
- [x] **Part 2: Many clients with `poll()`**
- [ ] **Part 3: Message protocol (newline framing, /nick, /quit)**
- [ ] **Part 4: Robustness (partial sends, SIGPIPE, limits)**
- [ ] **Part 5: SwiftUI iPhone client**
- [ ] **Part 6: Extras (thread-pool version, VPS, demo video)**

---

## Part 0: Setup ✅

- [x] Project folder `messagingc/` with `server/` and `client/`
- [x] Own git repo (moved out of the accidental `~/Development` repo)
- [x] First commit

**Compile and run:**
```bash
cd server && clang -Wall -Wextra -g -fsanitize=address main.c -o server && ./server
```
- `-Wall -Wextra` turns on warnings, and `-g` adds debug info.
- `-fsanitize=address` (AddressSanitizer) catches memory bugs such as buffer overflows.

---

## Part 1: Echo server, one client ✅

### Steps
- [x] 1a. Compile a hello-world
- [x] 1b. `socket()`: create the socket and print its fd
- [x] 1c. `setsockopt` + `bind` + `listen`
- [x] 1d. `accept()`: print "client connected!"
- [x] 1e. `recv()` in a loop, printing what the client types
- [x] 1f. `send()`: echo it back
- [x] **Clean-up:** delete the auto-inserted includes `<_stdio.h>` and `<sys/_types/_ssize_t.h>`
- [x] **Clean-up:** add error checks to `setsockopt`, `bind`, `listen` and `accept`
- [x] Test: `nc localhost 9000`, type lines, see them echoed, Ctrl+C, server prints "Client disconnected"

### What I learnt

**The phone analogy**
| Code | Analogy |
|---|---|
| `socket()` | Buy a phone |
| `bind()` | Get a phone number |
| `listen()` | Turn the ringer on |
| `accept()` | Pick up when it rings |

**File descriptor (fd):** an integer that stands for something open (file, socket, terminal), like a coat-check ticket. The kernel keeps the real object.
- `0` = stdin, `1` = stdout, `2` = stderr are already open when the program starts.
- So my listening socket is `3` and the first client is `4`.
- "Everything is a file" in Unix: `read`/`write` work on sockets too.

**`socket(AF_INET, SOCK_STREAM, 0)`**
- `AF_INET` = IPv4. (`AF_INET6` = IPv6, `AF_UNIX` = same machine only.)
- `SOCK_STREAM` = TCP: reliable, ordered, **a stream of bytes with no message boundaries**. (`SOCK_DGRAM` = UDP: packets that can be lost.)
- `0` = the default protocol for that type, which is TCP.

**Error handling:** system calls return `-1` and set `errno`. `perror("label")` prints a readable message. Check **every** call.

**`struct sockaddr_in`**
- `{0}` zeroes it first, so no garbage values.
- `sin_port = htons(9000)`: the IP address finds the machine, and the port finds the program.
- `htons` = host to network short. The Mac is little-endian and the network is big-endian. Without `htons`, 9000 (`0x2328`) becomes 10275 (`0x2823`).
- `INADDR_ANY` = accept on every interface (localhost, Wi-Fi...). The iPhone needs this later.

**`SO_REUSEADDR`:** after the server stops, the port stays in `TIME_WAIT` for 30–60 s. This option lets me restart immediately without "Address already in use".

**`bind()` cast `(struct sockaddr *)`:** `bind` is generic across IPv4, IPv6 and Unix sockets. C has no generics, so it takes a generic pointer, and `sizeof(addr)` tells it the real size.

**`listen(fd, 10)`:** marks the socket as a receptionist only. `10` = backlog, the queue of connections waiting for `accept`.

**`accept()`: the key idea**
- It blocks until a client connects, then returns a **new fd** for that one client.
- The listening fd = the restaurant host who only seats new guests. The client fd = your waiter.
- The listening socket only knows one side (port 9000). A real connection is a pair: `(my IP:9000) ⟷ (client IP:52341)`. That's why you can't `recv` on the listening fd.
- The **kernel** does the TCP handshake and queues connections, even before I call `accept`. A 2nd `nc` "connects" but sits in the queue forever because I only call `accept` once. **Part 2 fixes this.**

**`recv()`**
- `n > 0` = got `n` bytes, **not null-terminated**, so print them with `printf("%.*s", (int)n, buf)`.
- `n == 0` = the client disconnected.
- `n < 0` = error.
- Wrap it in `while (1)` and `break` on 0 or error, then `close()` both fds.

**`send(client_fd, buf, n, 0)`**
- A TCP connection carries data both ways, so the same fd is used for reading and writing.
- Send `n` bytes, **not** `sizeof(buf)`, or the garbage after the message gets sent too.
- `send` only copies the data into the kernel's send buffer. It can accept **fewer than `n`** bytes, which gets handled in Part 4.

**`printf` buffering:** output gets written out at `\n` or when the program exits. No `\n` + `pause()` = the text never appears. Fix: add `\n` or call `fflush(stdout)`.

**Editor gotcha:** auto-import adds internal macOS headers (`<_stdio.h>` and similar). Delete them and use the public headers.

---

## Part 2: Many clients with `poll()` ✅

**Goal:** 3 `nc` terminals, and each one sees what the others type.

- [ ] Understand how `poll()` works (explained once, still going through `notes/`)

**2a. Accept many clients ✅**
- [x] Array of `struct pollfd` with the listening socket at index 0
- [x] Listener ready → `accept` and add the new client to the array
- [x] Test: 3 clients connect and get 3 different fds

**2b. Read from clients ✅**
- [ ] Set `revents = 0` when adding a client
- [x] Client ready → `recv` and print the message on the server
- [x] Test: type in any `nc`, the server prints it, and CPU stays near 0%

**2c. Broadcast ✅**
- [x] Send each message to every client except the sender
- [x] Test: type in one `nc`, and it appears in the other two

**2d. Disconnects and limits ✅** (Claude wrote this step)
- [x] `close` the fd and remove that client from the array
- [x] Refuse new clients when all 100 slots are full
- [x] Test: close one `nc`, and the others keep working

### What I learnt
- **Blocking is the problem.** `recv()` on Alice freezes the whole program, so Bob is ignored.
- **`poll()` waits for everyone at once** and says who is ready. The loop is: wait → handle → wait again.
- **I fill in `fd` and `events`. The kernel fills in `revents`.**
- **`POLLIN` on the listener** means someone new is waiting, so call `accept()`. **On a client** it means they sent data or hung up, so call `recv()`.
- **Slot number and fd are different.** The first client is in slot 1, but its fd is 4.
- **Check flags with `&`, not `==`**, because `revents` can hold several flags at once.
- **`<poll.h>` already defines `struct pollfd`**, so I don't define it myself.
- **Unread data makes `poll()` return immediately every time.** That caused the 100% CPU.
- **Pass `fds[i].fd` to `recv`, not `i`.** Using the slot number read from fd 1 (stdout), which failed silently. An `n < 0` check with `perror` would have shown it straight away.
- **Broadcast = a second loop with its own counter.** `i` is the sender and `j` is each receiver. `continue` skips the sender.
- **Only one `recv` per ready client per round.** A second `recv` finds nothing and blocks, which freezes everyone.
- **Inner variables with the same name hide outer ones** (`i`, `buf`, `n`). It compiles, but it's very confusing.
- **A closed connection always counts as "ready".** If it isn't removed, `poll` reports it forever.
- **Removing from the array: swap with the last slot, then `count--`.** No gap, and no shifting everyone down. Then `i--`, because slot `i` now holds a client the loop hasn't checked yet.
- **Close the fd before overwriting its slot**, or the fd number is lost and can never be closed.
- **fd numbers get reused.** After fd 5 left, the next client also got fd 5.
- **`getaddrinfo()`** is a more general way to fill in the address (DNS and IPv6). This server doesn't need it, but a C client that connects by hostname would.

---

## Part 3: Message protocol

**Goal:** messages end with `\n`, and the server supports commands.

- [ ] Per-client buffer, handling a message only when a `\n` arrives (TCP is a stream!)
- [ ] `/nick <name>`
- [ ] `/quit`
- [ ] "X joined" / "X left" notices

### What I learnt
_(fill in as I go)_

---

## Part 4: Robustness

- [ ] Loop until a partial `send` has sent all its bytes
- [ ] Ignore `SIGPIPE` (`SO_NOSIGPIPE` or `signal(SIGPIPE, SIG_IGN)`)
- [ ] Max clients and over-long lines
- [ ] Clients that disconnect suddenly

### What I learnt
_(fill in as I go)_

---

## Part 5: SwiftUI client

- [ ] `NWConnection` to the Mac's local network IP, port 9000
- [ ] Receive loop that splits on `\n`
- [ ] `NSLocalNetworkUsageDescription` in Info.plist
- [ ] Chat UI: message list and text field
- [ ] Demo: Mac terminal ⟷ iPhone chatting live

### What I learnt
_(fill in as I go)_

---

## Part 6: Extras

- [ ] Thread-pool version (boss/worker, mutex + condition variable). **Most useful for GIOS.**
- [ ] Deploy to a VPS so it works outside home Wi-Fi
- [ ] Record the demo video for LinkedIn

---

## GIOS (OMSCS) notes

- GIOS Project 1 = C sockets: an echo warm-up, a file-transfer protocol, then a multithreaded boss/worker server.
- This project covers the socket calls, partial reads and writes, protocol design and C debugging.
- **Not covered:** pthreads, mutexes and condition variables (do Part 6!), shared-memory IPC, gRPC, and OS theory.
- ⚠️ Honor code: write GIOS projects from scratch, and don't copy code from this repo.

## Resources
- Beej's Guide to Network Programming (free), chapters 5–7
- Man pages, for example `man 2 socket`, `man 2 accept`, `man 2 poll`
