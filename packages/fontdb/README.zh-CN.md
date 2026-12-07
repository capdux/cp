[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# fontdb

> 版本：`0.24.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simple, in-memory font database with CSS Fonts Level 4 query matching and embedded TrueType/OpenType metadata parser — pure CP port of crates.io/fontdb

## 安装与导入

```bash
cap add fontdb
```

```cp
import { collectFamilies } from "fontdb";
```

## 核心导出 API

- `export fn collectFamilies(alloc: std.mem.Allocator, name_table: NameTable): std.ArrayList(FamilyEntry) ! LoadError;`
- `export fn parseFaceInfo(alloc: std.mem.Allocator, source: Source, data: &[]u8, index: u32): FaceInfo ! LoadError;`
- `export fn isFontFileName(name: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`fontdb@0.24.0`)，许可证：MIT
