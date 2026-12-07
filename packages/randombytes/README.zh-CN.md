[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# randombytes

> 版本：`2.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CSPRNG random byte generator with max-bytes validation and chunked generation

## 安装与导入

```bash
cap add randombytes
```

```cp
import { randomBytesInto } from "randombytes";
```

## 核心导出 API

- `export fn randomBytesInto(buf: []u8): !void;`
- `export fn randomBytes(allocator: std.mem.Allocator, size: u64): ![]u8;`
- `export fn freeBytes(allocator: std.mem.Allocator, bytes: []u8);`
