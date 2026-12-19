# messaging-c

A real-time chat server written in C, with a SwiftUI iPhone client planned. I'm building it to learn sockets, I/O multiplexing and protocol design from the ground up.

## Status

Work in progress. Several people can connect with `nc` and chat in real time: each message goes to everyone else, and people can leave without breaking anything.

- [x] Echo server for one client
- [x] Many clients with `poll()`: join, chat, leave
- [ ] Message protocol: newline framing, `/nick`, `/quit`
- [ ] Robustness: partial sends, `SIGPIPE`, client limits
- [ ] SwiftUI iPhone client using Network.framework
- [ ] Thread-pool version

## Run it

You need `clang` and `nc`. Both come with macOS once the Xcode Command Line Tools are installed.

Start the server, which listens on port 9000:

```bash
cd server
clang -Wall -Wextra -g -fsanitize=address main.c -o server
./server
```

Connect from one or more other terminals:

```bash
nc localhost 9000
```

The server prints a line for each client that connects:

```
client connected! fd = 4
client connected! fd = 5
```

## How it works

The server runs on a single thread. `poll()` watches the listening socket and every client socket together, so one quiet client never holds up the others.

## Project layout

| Path | Contents |
|---|---|
| `server/` | The C server |
| `client/` | Placeholder for a client |
| `notes/` | Study guide and NotebookLM prompts |
| `PROGRESS.md` | Detailed checklist and what I learnt in each part |
