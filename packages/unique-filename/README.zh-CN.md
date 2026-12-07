[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unique-filename

> 版本：`6.0.0` | 许可证：`ISC` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Generate a unique filename for use in temporary directories or caches

## 安装与导入

```bash
cap add unique-filename
```

```cp
import { uniqueFilename } from "unique-filename";
```

## 核心导出 API

- `export fn uniqueFilename(allocator: std.mem.Allocator, filepath: &[]u8, prefix: (&[]u8)?, uniq: (&[]u8)?): ![]u8;`
- `export fn uniqueTempFile(allocator: std.mem.Allocator, filepath: &[]u8): ![]u8;`
