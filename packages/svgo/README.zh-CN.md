[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# svgo

> 版本：`4.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

SVG Optimizer in pure CP (XAST parser/stringifier, SVG path & transform optimizers, CSS style engine, 50+ builtin optimization plugins)

## 安装与导入

```bash
cap add svgo
```

```cp
import { isBuiltinPlugin } from "svgo";
```

## 核心导出 API

- `export fn isBuiltinPlugin(name: &[]u8): bool;`
- `export fn getBuiltinPlugin(name: &[]u8): BuiltinPluginInfo?;`
- `export fn optimize(alloc: std.mem.Allocator, input: &[]u8, config: OptimizeConfig): !OptimizeResult;`
- `export fn optimizeWithLoadedConfig(alloc: std.mem.Allocator, input: &[]u8, loaded: &LoadedConfig): !OptimizeResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`svgo@4.1.0`)，许可证：MIT
