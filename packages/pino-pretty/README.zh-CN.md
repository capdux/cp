[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pino-pretty

> 版本：`13.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Prettifier for Pino NDJSON logs with ANSI colorization, timestamp formatting, custom levels, key filtering, single-line mode, and error stack formatting

## 安装与导入

```bash
cap add pino-pretty
```

```cp
import { prettyFactory } from "pino-pretty";
```

## 核心导出 API

- `export fn prettyFactory(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;`
- `export fn prettyFactoryDeinit(factory: &mut PrettyFactory, allocator: std.mem.Allocator);`
- `export fn extractNumericLevel(logObj: &std.json.ObjectMap, ctx: &PrettyContext, allocator: std.mem.Allocator): !i64?;`
- `export fn isScalarJson(val: std.json.Value): bool;`
- `export fn prettyLine(allocator: std.mem.Allocator, factory: &PrettyFactory, inputLine: string): !string?;`
- `export fn prettyStream(allocator: std.mem.Allocator, factory: &PrettyFactory, ndjsonInput: string): !string;`
- `export fn build(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`pino-pretty@13.2.0`)，许可证：MIT
