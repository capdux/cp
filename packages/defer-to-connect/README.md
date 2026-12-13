[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# defer-to-connect

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Invoke connect, secureConnect, and close callbacks safely on net/TLS sockets (migrated from npm/defer-to-connect@2.0.1)

## Install & Import

```bash
cap add defer-to-connect
```

```cp
import { isTLSSocket } from "defer-to-connect";
```

## Core Exported API

- `export class Listeners`
- `export class SocketState`
- `export fn isTLSSocket(socket: SocketState): bool;`
- `export fn deferToConnect(socket: &mut SocketState, listeners: Listeners);`
