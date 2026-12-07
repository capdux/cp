[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tmpl

> 版本：`1.0.5` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

JavaScript micro-templating function ({key} interpolation) (npm tmpl 1:1 port in pure CP)

## 安装与导入

```bash
cap add tmpl
```

```cp
import { compile } from "tmpl";
```

## 核心导出 API

- `export fn compile(str: &[]u8): CompiledTmpl;`
- `export fn tmpl(alloc: std.mem.Allocator, str: &[]u8, data: &[]Entry): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`tmpl@1.0.5`)，许可证：BSD-3-Clause
