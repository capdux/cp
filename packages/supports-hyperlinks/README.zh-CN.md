[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# supports-hyperlinks

> 版本：`3.2.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Detects whether a terminal supports rendering hyperlinks — 1:1 port of crates.io/supports-hyperlinks

## 安装与导入

```bash
cap add supports-hyperlinks
```

```cp
import { getEnv } from "supports-hyperlinks";
```

## 核心导出 API

- `export enum Stream`
- `export fn getEnv(name: [*:0]&u8!): (&[]u8)?;`
- `export fn supportsHyperlinksWithEnv(env: HyperlinkEnv): bool;`
- `export fn supports_hyperlinks(): bool;`
- `export fn supportsHyperlinks(): bool;`
- `export fn isATty(stream: Stream): bool;`
- `export fn onWithEnv(env: HyperlinkEnv, is_tty: bool): bool;`
- `export fn on(stream: Stream): bool;`
