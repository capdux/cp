[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# astring

> 版本：`1.9.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast ESTree JavaScript AST code generator with indent, lineEnd, comments, operator precedence, and sourceMap hooks for CP (clean-room parity with npm astring)

## 安装与导入

```bash
cap add astring
```

```cp
import { generate } from "astring";
```

## 核心导出 API

- `export fn generate(alloc: std.mem.Allocator, arena: &AstArena, root_idx: usize, opts: GenerateOptions): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`astring@1.9.0`)，许可证：MIT
