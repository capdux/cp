[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# instability

> 版本：`0.3.14` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

API stability attribute expansion and documentation generator (#[unstable], #[stable]) for public items (migrated from crates.io/instability)

## 安装与导入

```bash
cap add instability
```

```cp
import { parseAttributeArgs } from "instability";
```

## 核心导出 API

- `export enum Visibility`
- `export enum ItemKind`
- `export fn parseAttributeArgs(raw: &[]u8): !ParsedAttrArgs;`
- `export fn appendDocAttr(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), doc: &[]u8): !void;`
