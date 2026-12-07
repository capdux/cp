[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# find-up-simple

> 版本：`1.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Find a file or directory by walking up parent directories

## 安装与导入

```bash
cap add find-up-simple
```

```cp
import { toPath } from "find-up-simple";
```

## 核心导出 API

- `export enum EntryType`
- `export fn toPath(url_or_path: &[]u8): &[]u8;`
- `export fn pathRoot(directory: &[]u8): &[]u8;`
- `export fn matchesEntry(file_path: &[]u8, entry_type: EntryType): bool;`
- `export fn findUpSync(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;`
- `export fn findUp(alloc: std.mem.Allocator, name: &[]u8, opts: FindUpOptions): !([]u8)?;`
