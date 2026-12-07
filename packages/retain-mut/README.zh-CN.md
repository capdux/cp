[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# retain-mut

> 版本：`0.1.9` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Provides retainMut operations for ArrayList, slices, RingDeque, and BoundedDeque passing mutable element pointers to predicates

## 安装与导入

```bash
cap add retain-mut
```

```cp
import { BackshiftGuard } from "retain-mut";
```

## 核心导出 API

- `export fn BackshiftGuard(comptime T: type): type;`
- `export fn processLoop(comptime T: type, comptime DELETED: bool, original_len: usize, predicate: (&mut T) => bool, guard: &mut BackshiftGuard(T));`
- `export fn processLoopCtx(comptime T: type, comptime Ctx: type, comptime DELETED: bool, original_len: usize, ctx: &mut Ctx, predicate: (&mut Ctx, &mut T) => bool, guard: &mut BackshiftGuard(T));`
- `export fn retainMutSlice(comptime T: type, slice: []T, predicate: (&mut T) => bool): usize;`
- `export fn retainMutSliceCtx(comptime T: type, comptime Ctx: type, slice: []T, ctx: &mut Ctx, predicate: (&mut Ctx, &mut T) => bool): usize;`
- `export fn retainMutList(comptime T: type, list: &mut std.ArrayListUnmanaged(T), predicate: (&mut T) => bool);`
- `export fn retainMutListCtx(comptime T: type, comptime Ctx: type, list: &mut std.ArrayListUnmanaged(T), ctx: &mut Ctx, predicate: (&mut Ctx, &mut T) => bool);`
- `export fn retainMutRingDeque(comptime T: type, deque: &mut RingDeque(T), predicate: (&mut T) => bool);`
- `export fn retainMutBoundedDeque(comptime T: type, comptime N: usize, deque: &mut BoundedDeque(T, N), predicate: (&mut T) => bool);`
