[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pac-resolver

> 版本：`9.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generates a PAC (Proxy Auto-Config) resolver with all standard PAC helper functions

## 安装与导入

```bash
cap add pac-resolver
```

```cp
import { isGMT } from "pac-resolver";
```

## 核心导出 API

- `export enum DateArgKind`
- `export fn isGMT(v: string): bool;`
- `export fn valueInRange(start: i64, value: i64, finish: i64): bool;`
- `export fn dnsDomainIs(host: string, domain: string): bool;`
- `export fn dnsDomainLevels(host: string): usize;`
- `export fn isPlainHostName(host: string): bool;`
- `export fn localHostOrDomainIs(host: string, hostdom: string): bool;`
- `export fn shExpMatch(str: string, shexp: string): bool;`
- `export fn parseIpv4(addr: string): u32?;`
- `export fn normalizeFamily(family: string): string;`
- `export fn isLoopback(addr: string): bool;`
- `export fn loopback(family: string): !string;`
- `export fn myIpAddress(): string;`
- `export fn dnsResolve(host: string, table: DnsTable): string?;`
- `export fn isResolvable(host: string, table: DnsTable): bool;`
- `export fn isInNet(host: string, pattern: string, mask: string, table: DnsTable): bool;`
- `export fn weekdayIndex(name: string): i32;`
- `export fn monthIndex(name: string): i32;`
- `export fn weekdayRange(wd1: string, wd2: string?, gmt_opt: string?, dt: PacDateTime): bool;`
- `export fn secondsElapsedToday(hh: i64, mm: i64, ss: i64): i64;`
- `export fn timeRange(args: &[]i32, dt: PacDateTime): bool;`
- `export fn packDateKey(y: i32, m: i32, d: i32): i64;`
- `export fn dateRange(raw_args: &[]DateArg, dt: PacDateTime): bool;`
- `export fn extractHostFromUrl(url: string): !string;`
- `export fn createPacResolver(alloc: std.mem.Allocator, script: string, opts: PacResolverOptions): !PacResolver;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`pac-resolver@9.0.2`)，许可证：MIT
