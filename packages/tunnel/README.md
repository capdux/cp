[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tunnel

> Version: `0.0.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Node HTTP/HTTPS Agents for tunneling proxies.

## Install & Import

```bash
cap add tunnel
```

```cp
import { stripPort } from "tunnel";
```

## Core Exported API

- `export enum TunnelMode`
- `export class HeaderPair`
- `export class ProxyOptions`
- `export class TunnelOptions`
- `export class RequestTarget`
- `export class ConnectRequest`
- `export class ProxyConnectResponse`
- `export class TunnelSocket`
- `export class TunnelingAgent`
- `export fn stripPort(host_header: &[]u8): &[]u8;`
- `export fn toOptions(host: &[]u8, port: u16, local_address: (&[]u8)?): RequestTarget;`
- `export fn mergeProxyOptions(base: ProxyOptions, overrides: ProxyOptions): ProxyOptions;`
- `export fn isDebugEnabled(env_val: (&[]u8)?): bool;`
- `export fn httpOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpsOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpsOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
