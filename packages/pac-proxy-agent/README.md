[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pac-proxy-agent

> Version: `9.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

PAC (Proxy Auto-Config) proxy directive parser, credential sanitizer, SHA-1 script hash cache, and fallback routing (migrated from npm/pac-proxy-agent@9.1.1)

## Install & Import

```bash
cap add pac-proxy-agent
```

```cp
import { stripPacPrefix } from "pac-proxy-agent";
```

## Core Exported API

- `export enum ProxyDirectiveKind`
- `export class ProxyDirective`
- `export class PacOptions`
- `export class PacProxyAgent`
- `export fn stripPacPrefix(uri: &[]u8): &[]u8;`
- `export fn isIpHost(host: &[]u8): bool;`
- `export fn resolveServername(explicit_servername: (&[]u8)?, host: &[]u8): (&[]u8)?;`
- `export fn sanitizeProxyResultCredentials(allocator: std.mem.Allocator, result: &[]u8): ![]u8;`
- `export fn parsePacResult(allocator: std.mem.Allocator, result: &[]u8, fallback_to_direct: bool): !std.ArrayList(ProxyDirective);`
