[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# difference

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Text diffing and assertion library using LCS (Changeset, Difference, lcs, merge, ANSI display) — 1:1 port of crates.io/difference

## 安装与导入

```bash
cap add difference
```

```cp
import { appendBytes } from "difference";
```

## 核心导出 API

- `export fn appendBytes(out: &mut []u8, s: &[]u8);`
- `export fn diff(orig: &[]u8, edit: &[]u8, split: &[]u8): Changeset;`
- `export fn checkDiffDistance(orig: &[]u8, edit: &[]u8, split: &[]u8, expected: i32): bool;`
- `export fn splitFromMode(mode: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`difference@2.0.0`)，许可证：MIT
