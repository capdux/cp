[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# proxy-agent

> Version: `8.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Protocol-aware HTTP/HTTPS/SOCKS/PAC proxy agent dispatcher with bounded LRU agent cache (migrated from npm/proxy-agent@8.0.3)

## Install & Import

```bash
cap add proxy-agent
```

```cp
import { isValidProtocol } from "proxy-agent";
```

## Core Exported API

- `export enum AgentKind`
- `export class CachedAgent`
- `export class ConnectMeta`
- `export class ProxyAgent`
- `export fn isValidProtocol(protocol: &[]u8): bool;`
- `export fn resolveAgentKind(proxy_proto: &[]u8, secure_or_ws: bool): !AgentKind;`
