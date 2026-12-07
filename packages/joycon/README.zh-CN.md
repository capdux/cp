[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# joycon

> 版本：`3.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Load config files upward from a working directory with caching, custom loaders, and package.json key support

## 安装与导入

```bash
cap add joycon
```

```cp
import { pathExistsSync } from "joycon";
```

## 核心导出 API

- `export fn pathExistsSync(filepath: &[]u8): bool;`
- `export fn readFileSync(alloc: std.mem.Allocator, filepath: &[]u8): ![]u8;`
- `export fn extractPackageKeyJson(alloc: std.mem.Allocator, raw_json: &[]u8, key: &[]u8): !([]u8)?;`
- `export fn getRootPath(alloc: std.mem.Allocator, p: &[]u8): ![]u8;`
