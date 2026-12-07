[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# parse-srcset

> 版本：`1.0.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

WHATWG HTML srcset attribute parser in pure CP (1:1 port of albell/parse-srcset)

## 安装与导入

```bash
cap add parse-srcset
```

```cp
import { isSpace } from "parse-srcset";
```

## 核心导出 API

- `export fn isSpace(c: u8): bool;`
- `export fn isValidNonNegativeInteger(s: &[]u8): bool;`
- `export fn isValidFloatingPoint(s: &[]u8): bool;`
- `export fn stripTrailingCommas(s: &[]u8): &[]u8;`
- `export fn parseSrcset(alloc: std.mem.Allocator, input: &[]u8): ![]SrcsetCandidate;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`parse-srcset@1.0.2`)，许可证：MIT
