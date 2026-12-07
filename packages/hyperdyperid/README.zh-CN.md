[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hyperdyperid

> 版本：`1.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast xorshift32-based random ID and base-36 string generators.

## 安装与导入

```bash
cap add hyperdyperid
```

```cp
import { seedNonZeroU32 } from "hyperdyperid";
```

## 核心导出 API

- `export fn seedNonZeroU32(): u32;`
- `export fn map1(n: u32): u8;`
- `export fn map2(n: u32): [2]u8;`
- `export fn map3(n: u32): [3]u8;`
- `export fn makexorshift32(): Xorshift32;`
- `export fn xorshift32(): i32;`
- `export fn randomU32(min: u32, max: u32): u32;`
- `export fn strInto(out: []u8, alphabet: (&[]u8)?): []u8;`
- `export fn str(allocator: std.mem.Allocator, length: usize, alphabet: (&[]u8)?): ![]u8;`
- `export fn makestr3_36(): Str3Gen;`
- `export fn makestr5_36(): Str5Gen;`
- `export fn makestr6_36(): Str6Gen;`
- `export fn makestr10_36(): Str10Gen;`
- `export fn str3_36(): [3]u8;`
- `export fn str5_36(): [5]u8;`
- `export fn str6_36(): [6]u8;`
- `export fn str10_36(): [10]u8;`
- `export fn hyperid(): HyperId;`
