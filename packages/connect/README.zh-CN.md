[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# connect

> 版本：`3.7.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Extensible HTTP middleware dispatcher framework with route prefix mounting, URL stripping, and error middleware (migrated from npm/connect@3.7.0)

## 安装与导入

```bash
cap add connect
```

```cp
import { getProtohost } from "connect";
```

## 核心导出 API

- `export enum NextAction`
- `export enum LayerKind`
- `export fn getProtohost(url: &[]u8): (&[]u8)?;`
- `export fn extractPathname(url: &[]u8): &[]u8;`
- `export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;`
- `export fn createServer(): ConnectApp;`
