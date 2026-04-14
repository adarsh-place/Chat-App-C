# Socket Chat Application

This folder contains a simple multi-client chat system written in C using TCP sockets and POSIX threads.

The project is split into two programs:

- [server.c](c:/Users/lenovo/Downloads/Codes/server.c) runs the chat server, accepts incoming client connections, assigns client IDs, and routes messages.
- [client.c](c:/Users/lenovo/Downloads/Codes/client.c) connects to the server, lets a user choose chat actions from a menu, and listens for incoming messages on a background thread.

## Features

- Multiple concurrent clients over TCP.
- Automatic client ID assignment when a user connects.
- Client list retrieval with IDs, names, IP addresses, and ports.
- Broadcast messages to all connected clients except the sender.
- Private messages to a specific client ID.
- Messages sent to the server using a dedicated command prefix.
- Group creation with a custom name and selected member IDs.
- Group listing for groups that include the current client.
- Group messages sent to all members of a group.
- Automatic cleanup of disconnected clients from the active client list and from groups.

## How It Works

The server keeps all state in memory:

- `clients[]` stores connected client records.
- `groups[]` stores group records and their member IDs.
- A global mutex protects shared data while multiple threads are reading or modifying it.

Each client connection is handled by its own thread on the server. The client program also starts a dedicated receive thread so that incoming messages can appear while the user is still interacting with the menu.

## Requirements

This code targets a POSIX environment.

- GCC or another C compiler with pthread support.
- A Linux system, macOS, or Windows with WSL / a POSIX-compatible environment.

The code includes headers such as `unistd.h`, `arpa/inet.h`, and `pthread.h`, so it will not build with a stock MSVC setup on native Windows.

## Build Instructions

Compile the server and client separately.

### Server

```bash
gcc server.c -o server -pthread
```

### Client

```bash
gcc client.c -o client -pthread
```

If your compiler needs it, `-lpthread` can be used instead of `-pthread`, but `-pthread` is the safest option here because it also enables the correct compile-time thread flags.

## Run Instructions

Start the server first, then launch one or more clients.

### 1. Start the server

```bash
./server <port>
```

Example:

```bash
./server 5000
```

### 2. Start a client

```bash
./client <ip> <port>
```

Example on the same machine:

```bash
./client 127.0.0.1 5000
```

When a client connects, it will prompt for a display name. That name is sent to the server immediately after the TCP connection is established.

## Client Menu

After connecting, the client repeatedly shows this menu:

1. `LIST`
2. `BROADCAST`
3. `PRIVATE`
4. `SERVER`
5. `EXIT`
6. `CREATE GROUP`
7. `VIEW GROUPS`
8. `GROUP MESSAGE`

### Option 1: List Connected Clients

Sends `LIST` to the server.

The server responds with all active clients in the format:

```text
Connected clients:
[0] Alice (127.0.0.1:54012) (me)
[1] Bob (127.0.0.1:54018)
```

The IDs shown here are the client IDs you must use for private messages and group creation.

### Option 2: Broadcast Message

Sends a message to every connected client except the sender.

Wire format:

```text
BROADCAST|your message here
```

Receiving clients see the message prefixed with sender information.

### Option 3: Private Message

Sends a message to one client ID returned by `LIST`.

Wire format:

```text
PRIVATE|targetClientId|your message here
```

If the target client is not found, the sender receives `Client not found`.

### Option 4: Server Message

The client sends:

```text
SERVER|your message here
```

The current server code parses this command but does not implement any reply or forwarding behavior for it. In practice, this option is currently a placeholder.

### Option 5: Exit

Closes the client connection and exits the program.

### Option 6: Create Group

Creates a named group and adds the provided member IDs.

The client sends:

```text
CREATEGROUP|groupName|id1,id2,id3
```

Rules enforced by the client:

- Group name cannot be empty.
- Number of members must be greater than zero.
- Member IDs must be non-negative.

Server-side behavior:

- Every member ID is validated against the current active client list.
- The creator is always added to the group if not already included.
- Empty groups are not kept.

### Option 7: View Groups

Sends `VIEWGROUPS` and shows every group that includes the current client.

The server returns a list like:

```text
Groups you are part of:
Group ID: 0 | Name: StudyGroup
Group ID: 1 | Name: ProjectTeam
```

Important: the displayed Group ID is the server’s current array index, not a persistent UUID. If groups are deleted and the array shifts, these IDs can change.

### Option 8: Group Message

Sends a message to every member of a chosen group.

Wire format:

```text
GROUPMSG|groupId|your message here
```

The sender must already belong to the group. Messages are delivered to all other active members.

## Protocol Summary

The application uses simple text commands over TCP.

### Client to Server

- `LIST`
- `BROADCAST|message`
- `PRIVATE|clientId|message`
- `SERVER|message`
- `CREATEGROUP|groupName|id1,id2,id3`
- `VIEWGROUPS`
- `GROUPMSG|groupId|message`

### Server to Client

- `WELCOME|clientId`
- `CLIMIT`
- `Connected clients: ...`
- `Group created successfully`
- `Invalid member ID`
- `Invalid group ID`
- `Client not found`
- `You are not a member of this group`
- Broadcast and private chat payloads prefixed with sender details

The client also treats messages beginning with `*` as chat messages and reprompts the user after printing them.

## Implementation Notes

- The server uses one thread per client connection.
- The client uses one background thread to read incoming messages asynchronously.
- Client IDs are assigned sequentially for the lifetime of the server process.
- The server stores all state in memory only. Restarting the server clears all clients and groups.
- On disconnect, the server removes the client from every group and deletes groups that become empty.
- The current implementation assumes active, connected clients only; it does not persist message history.

## Known Limitations

- The project is not encrypted and does not use TLS.
- There is no authentication or authorization layer.
- The chat data is not persistent.
- The `SERVER` command is currently not implemented on the server side.
- Group IDs are based on the current in-memory array index, so they are not stable identifiers.
- Input handling is console-based and may feel clunky when messages arrive while the user is typing.

## Troubleshooting

### `Connection failed`

- Confirm the server is running.
- Check that the IP address and port are correct.
- Make sure nothing else is already using the selected port.

### `CLIMIT`

The server has reached its maximum active client limit. The limit is defined by `MAX_CLIENTS` in [server.c](c:/Users/lenovo/Downloads/Codes/server.c).

### Private or group message delivery issues

- Use `LIST` first to confirm the target client ID.
- For groups, use the ID shown by `VIEWGROUPS`.
- Remember that disconnected clients are removed from groups automatically.

## Suggested Improvements

If you want to extend this project, the next useful additions would be:

- persistent storage for users, groups, and messages,
- a proper command parser and clearer error responses,
- stable group identifiers instead of array indices,
- support for server-wide announcements,
- nickname changes or authentication,
- message timestamps and chat history.
