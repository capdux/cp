[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# jsep

> 版本：`1.6.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Tiny JavaScript expression parser (pure CP 1:1 port of npm jsep).

## 安装与导入

```bash
cap add jsep
```

```cp
import { parseWithConfig } from "jsep";
```

## 核心导出 API

- `export fn parseWithConfig(alloc: std.mem.Allocator, expr: &[]u8, config: &cfg.JsepConfig): ast.ParseResult ! ast.JsepError;`
- `export fn parse(alloc: std.mem.Allocator, expr: &[]u8): ast.ParseResult ! ast.JsepError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`jsep@1.6.0`)，许可证：MIT
