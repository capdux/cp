[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# is-bun-module

> 版本：`2.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Check whether a module name is a built-in Bun module or Bun-implemented Node.js module for a given Bun version (migrated from npm/is-bun-module@2.0.0)

## 安装与导入

```bash
cap add is-bun-module
```

```cp
import { toSemVerStringified } from "is-bun-module";
```

## 核心导出 API

- `export fn toSemVerStringified(input: &[]u8): !&[]u8;`
- `export fn satisfiesVersionRange(version: &[]u8, range: &[]u8): bool;`
- `export fn checkModule(module_name: &[]u8, modules: &[]ModuleSpec, bun_version: &[]u8): !bool;`
- `export fn getModules(allocator: std.mem.Allocator, modules: &[]ModuleSpec, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn isBunBuiltin(module_name: &[]u8, bun_version: &[]u8): !bool;`
- `export fn isImplementedNodeModule(module_name: &[]u8, bun_version: &[]u8): !bool;`
- `export fn isBunModule(module_name: &[]u8, bun_version: &[]u8): !bool;`
- `export fn getAllBunModules(allocator: std.mem.Allocator, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn getBunModules(allocator: std.mem.Allocator, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn getImplementedNodeModules(allocator: std.mem.Allocator, bun_version: &[]u8): !std.ArrayList([]const u8);`
- `export fn getModuleVersionRange(module_name: &[]u8): (&[]u8)?;`
- `export fn hasBunPrefix(module_name: &[]u8): bool;`
- `export fn hasNodePrefix(module_name: &[]u8): bool;`
- `export fn countSupportedModules(bun_version: &[]u8): !usize;`
