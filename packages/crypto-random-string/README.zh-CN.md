[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# crypto-random-string

> 版本：`6.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generate a cryptographically strong random string (npm crypto-random-string 1:1 port in pure CP)

## 安装与导入

```bash
cap add crypto-random-string
```

```cp
import { fillWithRandomBytes } from "crypto-random-string";
```

## 核心导出 API

- `export enum RandomStringType`
- `export fn fillWithRandomBytes(buf: []u8);`
- `export fn parseTypeName(name: &[]u8): RandomStringType?;`
- `export fn generateForCustomCharacters(alloc: std.mem.Allocator, length: usize, raw_chars: &[]u8): ![]u8;`
- `export fn cryptoRandomString(alloc: std.mem.Allocator, opts: Options): ![]u8;`
