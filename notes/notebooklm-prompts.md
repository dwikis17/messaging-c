# NotebookLM prompts

Upload `notebooklm-source.md` as a source first. Then paste these one at a time.

## 1. Audio Overview (paste in the customise box)

```
The listener is an iOS developer who knows Swift but is new to C and networking, and feels lost right now. Teach slowly, one idea at a time, in this order: file descriptors, the listening socket versus client sockets, blocking, then poll() and the event loop. Use one restaurant analogy all the way through. Explain every technical word the first time you use it. Spend most of the time on why blocking is a problem and how poll() solves it. Finish with the story of Alice and Bob connecting and typing.
```

## 2. Chat: teach me step by step

```
Teach me this source one idea at a time. I know Swift but I'm new to C and networking. Start with file descriptors. Explain each idea in 5 sentences or fewer with an everyday analogy, then ask me one question and wait for my answer. If I'm wrong, explain it a different way before moving on. Don't write the code for me.
```

## 3. Chat: walk me through a moment

```
Alice and Bob are both connected. Bob types "hi". Walk me through exactly what happens, from Bob pressing Enter until the server is waiting again. At each step show the poll list (slot, fd, who, ready or not) and say whether my program or the kernel is doing the work.
```

## 4. Quiz (paste in the customise box)

```
Test understanding, not memorised definitions. Focus on: why the listening socket can't receive chat messages, why recv() freezes the server when there are two clients, what POLLIN means on each kind of socket, the difference between a slot number and an fd, and why unread data caused 100% CPU.
```
