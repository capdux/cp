[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fast-chemail

> 版本：`0.9.6` | 许可证：`MPL-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast RFC 5321/5322/3696/1034 email address validator (isValidEmail, parseEmail, ParseError) — 1:1 port of crates.io/fast_chemail

## 安装与导入

```bash
cap add fast-chemail
```

```cp
import { isLocalAtomSpecial } from "fast-chemail";
```

## 核心导出 API

- `export fn isLocalAtomSpecial(b: u8): bool;`
- `export fn isLetDig(b: u8): bool;`
- `export fn isValidEmail(address: &[]u8): bool;`
- `export fn is_valid_email(address: &[]u8): bool;`
- `export fn parseEmail(address: &[]u8): ParseError?;`
- `export fn parse_email(address: &[]u8): ParseError?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`fast_chemail@0.9.6`)，许可证：MPL-2.0
