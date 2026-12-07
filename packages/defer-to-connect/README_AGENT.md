# defer-to-connect@2.0.1 (Agent Quickref)

> Invoke connect, secureConnect, and close callbacks safely on net/TLS sockets (migrated from npm/defer-to-connect@2.0.1) | License: MIT
> Import: `import { ... } from "defer-to-connect";` | Full types: `src/index.d.cp`

## Functions
- `export fn isTLSSocket(socket: SocketState): bool;`
- `export fn deferToConnect(socket: &mut SocketState, listeners: Listeners);`
