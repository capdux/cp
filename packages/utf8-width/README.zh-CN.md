[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# utf8-width

> 版本：`0.1.9` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Determine the width of a UTF-8 character by providing its first byte (RFC 3629) — 1:1 port of crates.io/utf8-width

## 安装与导入

```bash
cap add utf8-width
```

```cp
import { isWidth1 } from "utf8-width";
```

## 核心导出 API

- `export fn isWidth1(byte: u8): bool;`
- `export fn isWidth2(byte: u8): bool;`
- `export fn isWidth3(byte: u8): bool;`
- `export fn isWidth4(byte: u8): bool;`
- `export fn isWidth0(byte: u8): bool;`
- `export fn getWidth(byte: u8): usize;`
- `export fn getWidthAssumeValid(byte: u8): usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`utf8-width@0.1.9`)，许可证：MIT
