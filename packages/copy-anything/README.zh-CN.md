[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# copy-anything

> 版本：`4.1.5` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Deep clone utility for structured values with circular reference handling, prop filtering, and nonenumerable options

## 安装与导入

```bash
cap add copy-anything
```

```cp
import { isPlainObject } from "copy-anything";
```

## 核心导出 API

- `export enum CopyKind`
- `export fn isPlainObject(val: &CopyValue): bool;`
- `export fn containsKey(keys: &[]&[]u8, key: &[]u8): bool;`
- `export fn cloneRef(alloc: std.mem.Allocator, val: &mut CopyValue, clones: &mut std.AutoHashMapUnmanaged(usize, *CopyValue), sources: &mut std.ArrayListUnmanaged(*CopyValue), dests: &mut std.ArrayListUnmanaged(*CopyValue)): &mut CopyValue ! CopyError;`
- `export fn copy(alloc: std.mem.Allocator, target: &mut CopyValue, options: CopyOptions): &mut CopyValue ! CopyError;`
- `export fn freeCopyValue(alloc: std.mem.Allocator, root: &mut CopyValue);`
