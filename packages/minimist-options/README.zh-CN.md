[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# minimist-options

> 版本：`4.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Ergonomic option schema normalizer for minimist (string, boolean, number, array, alias, default, stopEarly, arguments).

## 安装与导入

```bash
cap add minimist-options
```

```cp
import { isAvailableType } from "minimist-options";
```

## 核心导出 API

- `export enum DefaultKind`
- `export fn isAvailableType(t: string): bool;`
- `export fn isArrayType(t: string): bool;`
- `export fn resolveDefaultType(v: DefaultValue): string;`
- `export fn normalizeExpectedType(type_name: string, default_val: DefaultValue): string;`
- `export fn buildOptions(alloc: std.mem.Allocator, input: BuildOptionsInput): !MinimistOptions;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`minimist-options@4.1.0`)，许可证：MIT
