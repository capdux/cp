# netlink-proto@0.14.1 (Agent Quickref)

> Asynchronous Netlink protocol state machine, framed datagram codec, connection handle, and socket abstraction — pure CP port of crates.io/netlink-proto | License: MIT
> Import: `import { ... } from "netlink-proto";` | Full types: `src/index.d.cp`
> Deps: `netlink-packet-core`

## Functions
- `export fn ConnectionBundle(comptime I: type, comptime S: type): type;`
- `export fn fromSocket(comptime I: type, comptime S: type, allocator: std.mem.Allocator, socket: S): !ConnectionBundle(I, S);`
- `export fn newConnection(comptime I: type, allocator: std.mem.Allocator, protocol: i32): !ConnectionBundle(I, MemorySocket);`
