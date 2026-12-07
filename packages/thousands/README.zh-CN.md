[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# thousands

> 版本：`0.2.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Numeric thousands separator formatter (Separable, Policies, SeparatorPolicy, comma/dot/space/underscore/hex/Indian grouping) — 1:1 port of crates.io/thousands

## 安装与导入

```bash
cap add thousands
```

```cp
import { lenNotMatching } from "thousands";
```

## 核心导出 API

- `export fn lenNotMatching(s: &[]u8, digits: &[]u32): usize;`
- `export fn lenAndCountMatching(s: &[]u8, digits: &[]u32): MatchResult;`
- `export fn findSpan(s: &[]u8, digits: &[]u32): DigitSpan;`
- `export fn formatByPolicy(alloc: std.mem.Allocator, s: &[]u8, policy: SeparatorPolicy): ![]u8;`
- `export fn separateByPolicy(alloc: std.mem.Allocator, s: &[]u8, policy: SeparatorPolicy): ![]u8;`
- `export fn separateWithCommas(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateWithSpaces(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateWithDots(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateWithUnderscores(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn separateI64(alloc: std.mem.Allocator, n: i64, policy: SeparatorPolicy): ![]u8;`
- `export fn separateU64(alloc: std.mem.Allocator, n: u64, policy: SeparatorPolicy): ![]u8;`
- `export fn separateF64(alloc: std.mem.Allocator, n: f64, policy: SeparatorPolicy): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`thousands@0.2.0`)，许可证：MIT/Apache-2.0
