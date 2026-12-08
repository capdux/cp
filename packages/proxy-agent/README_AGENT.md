# proxy-agent@8.0.3 (Agent Quickref)

> Protocol-aware HTTP/HTTPS/SOCKS/PAC proxy agent dispatcher with bounded LRU agent cache (migrated from npm/proxy-agent@8.0.3) | License: MIT
> Import: `import { ... } from "proxy-agent";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum AgentKind`

## Functions
- `export fn isValidProtocol(protocol: &[]u8): bool;`
- `export fn resolveAgentKind(proxy_proto: &[]u8, secure_or_ws: bool): !AgentKind;`
