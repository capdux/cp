[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/oxlint

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Oxlint (Oxc Rust parser + semantic + AST linter) native C-ABI bindings & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/oxlint
```

```cp
import { version } from "@cap/oxlint";
```

## 核心导出 API

- `export fn version(): &[]u8;`
- `export fn lint(alloc: std.mem.Allocator, code: &[]u8, filename: &[]u8, opts_json: &[]u8): !LintResult;`
- `export fn oxlintVinyl(alloc: std.mem.Allocator, file: &mut VinylFile): void ! AnyErr;`
- `export fn oxlintPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`oxc@1.0.0`)，许可证：MIT
