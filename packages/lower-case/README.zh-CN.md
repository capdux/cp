[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lower-case

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform into a lower cased string with Unicode SpecialCasing locale support (npm lower-case 1:1 port in pure CP)

## 安装与导入

```bash
cap add lower-case
```

```cp
import { eqlIgnoreCaseAscii } from "lower-case";
```

## 核心导出 API

- `export enum SupportedLocale`
- `export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;`
- `export fn resolveLocale(locale: &[]u8): SupportedLocale?;`
- `export fn isSupportedLocale(locale: &[]u8): bool;`
- `export fn toLowerCodepoint(cp: u21): u21;`
- `export fn appendCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), cp: u21): !void;`
- `export fn lowerCase(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn lowerCaseBuf(str: &[]u8, out: []u8): usize;`
- `export fn localeLowerCase(allocator: std.mem.Allocator, str: &[]u8, locale: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`lower-case@3.0.0`)，许可证：MIT
