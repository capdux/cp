[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unic-ucd-ident

> 版本：`0.9.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

UNIC — UCD — Identifier Properties (XID_Start, XID_Continue, ID_Start, ID_Continue, Pattern_Syntax, Pattern_White_Space)

## 安装与导入

```bash
cap add unic-ucd-ident
```

```cp
import { PredicateBinaryProperty } from "unic-ucd-ident";
```

## 核心导出 API

- `export fn PredicateBinaryProperty(comptime abbr: &[]u8, comptime long: &[]u8, comptime human: &[]u8, comptime pred: (u32) => bool): type;`
- `export fn xidStartPred(ch: u32): bool;`
- `export fn xidContinuePred(ch: u32): bool;`
- `export fn isXidStart(ch: u32): bool;`
- `export fn isXidContinue(ch: u32): bool;`
- `export fn idStartPred(ch: u32): bool;`
- `export fn idContinuePred(ch: u32): bool;`
- `export fn isIdStart(ch: u32): bool;`
- `export fn isIdContinue(ch: u32): bool;`
- `export fn isPatternSyntax(ch: u32): bool;`
- `export fn isPatternWhitespace(ch: u32): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unic-ucd-ident@0.9.0`)，许可证：MIT/Apache-2.0
