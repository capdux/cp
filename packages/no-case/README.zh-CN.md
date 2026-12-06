[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# no-case

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform a string into a lower cased string with spaces between words (npm no-case 1:1 port in pure CP)

## 安装与导入

```bash
cap add no-case
```

```cp
import { isLowerCodepoint } from "no-case";
```

## 核心导出 API

- `export fn isLowerCodepoint(cp: u21): bool;`
- `export fn isUpperCodepoint(cp: u21): bool;`
- `export fn isDigitCodepoint(cp: u21): bool;`
- `export fn isLetterCodepoint(cp: u21): bool;`
- `export fn isWordCodepoint(cp: u21): bool;`
- `export fn toLowerCodepoint(cp: u21): u21;`
- `export fn toUpperCodepoint(cp: u21): u21;`
- `export fn decodeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u21;`
- `export fn encodeCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn toLower(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn toUpper(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn split(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![][]u8;`
- `export fn freeWords(allocator: std.mem.Allocator, words: [][]u8);`
- `export fn noCase(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn noCaseWithDelimiter(allocator: std.mem.Allocator, input: &[]u8, delimiter: &[]u8, options: Options): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`no-case@4.0.0`)，许可证：MIT
