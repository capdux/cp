[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# inflections

> 版本：`1.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

String case & inflection transformations (camelCase, PascalCase, snake_case, kebab-case, Train-Case, CONSTANT_CASE, Title Case, sentence case, ordinalize/deordinalize) — 1:1 port of crates.io/inflections

## 安装与导入

```bash
cap add inflections
```

```cp
import { convertCase } from "inflections";
```

## 核心导出 API

- `export enum CaseStyle`
- `export fn convertCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): ![]u8;`
- `export fn isCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): !bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`inflections@1.1.1`)，许可证：MIT
