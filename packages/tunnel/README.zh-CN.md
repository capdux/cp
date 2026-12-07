[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tunnel

> 版本：`0.0.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Node HTTP/HTTPS Agents for tunneling proxies.

## 安装与导入

```bash
cap add tunnel
```

```cp
import { stripPort } from "tunnel";
```

## 核心导出 API

- `export enum TunnelMode`
- `export fn stripPort(host_header: &[]u8): &[]u8;`
- `export fn toOptions(host: &[]u8, port: u16, local_address: (&[]u8)?): RequestTarget;`
- `export fn mergeProxyOptions(base: ProxyOptions, overrides: ProxyOptions): ProxyOptions;`
- `export fn isDebugEnabled(env_val: (&[]u8)?): bool;`
- `export fn httpOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpsOverHttp(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
- `export fn httpsOverHttps(alloc: std.mem.Allocator, opts: TunnelOptions): TunnelingAgent;`
