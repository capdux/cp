[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unique-slug

> 版本：`7.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generate a unique character string suitible for use in files and URLs (MurmurHash3 / random 8-hex slug)

## 安装与导入

```bash
cap add unique-slug
```

```cp
import { formatHex8 } from "unique-slug";
```

## 核心导出 API

- `export fn formatHex8(value: u32): [8]u8;`
- `export fn uniqueSlugBuf(uniq: (&[]u8)?): [8]u8;`
- `export fn uniqueSlug(allocator: std.mem.Allocator, uniq: (&[]u8)?): ![]u8;`
