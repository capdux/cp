[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pac-proxy-agent

> 版本：`9.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

PAC (Proxy Auto-Config) proxy directive parser, credential sanitizer, SHA-1 script hash cache, and fallback routing (migrated from npm/pac-proxy-agent@9.1.1)

## 安装与导入

```bash
cap add pac-proxy-agent
```

```cp
import { stripPacPrefix } from "pac-proxy-agent";
```

## 核心导出 API

- `export enum ProxyDirectiveKind`
- `export fn stripPacPrefix(uri: &[]u8): &[]u8;`
- `export fn isIpHost(host: &[]u8): bool;`
- `export fn resolveServername(explicit_servername: (&[]u8)?, host: &[]u8): (&[]u8)?;`
- `export fn sanitizeProxyResultCredentials(allocator: std.mem.Allocator, result: &[]u8): ![]u8;`
- `export fn parsePacResult(allocator: std.mem.Allocator, result: &[]u8, fallback_to_direct: bool): !std.ArrayList(ProxyDirective);`
