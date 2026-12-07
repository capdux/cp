[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-fs

> 版本：`1.0.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Gitoxide filesystem utilities: capabilities, dir create/remove, read_dir, walkdir, snapshot, stack, symlink, permissions — 1:1 port of crates.io/gix-fs

## 安装与导入

```bash
cap add gix-fs
```

```cp
import { currentDir } from "gix-fs";
```

## 核心导出 API

- `export fn currentDir(alloc: std.mem.Allocator, precompose_unicode: bool): (&[]u8)?;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`gix-fs@1.0.0`)，许可证：MIT OR Apache-2.0
