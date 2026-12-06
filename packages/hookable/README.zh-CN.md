[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# hookable

> 版本：`6.1.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Awaitable hook system

## 安装与导入

```bash
cap add hookable
```

```cp
import { createTask } from "hookable";
```

## 核心导出 API

- `export fn createTask(name: &[]u8): HookTask;`
- `export fn flatHooksInto(allocator: std.mem.Allocator, entries: &[]NestedHookEntry, out: &mut std.ArrayListUnmanaged(HookEntry), parent_name: (&[]u8)?): !void;`
- `export fn flatHooks(allocator: std.mem.Allocator, configHooks: &[]NestedHookEntry, parentName: (&[]u8)?): ![]HookEntry;`
- `export fn freeFlatHooks(allocator: std.mem.Allocator, entries: []HookEntry);`
- `export fn mergeHooks(allocator: std.mem.Allocator, hookTrees: &[]&[]NestedHookEntry): ![]MergedHookGroup;`
- `export fn freeMergedHooks(allocator: std.mem.Allocator, groups: []MergedHookGroup);`
- `export fn serial(tasks: &[]&[]u8, ctx: (&mut anyopaque)?, func: &((&mut anyopaque)?, &[]u8) => void);`
- `export fn serialCaller(hooks: &[]HookCallback, args: &[]&[]u8);`
- `export fn parallelCaller(hooks: &[]HookCallback, args: &[]&[]u8);`
- `export fn serialTaskCaller(hooks: &[]HookCallback, args: &[]&[]u8, name: &[]u8);`
- `export fn parallelTaskCaller(hooks: &[]HookCallback, args: &[]&[]u8, name: &[]u8);`
- `export fn callEachWith(callbacks: &[]SpyCallback, event: &mut HookSpyEvent);`
- `export fn createHooks(allocator: std.mem.Allocator): Hookable;`
- `export fn debugBeforeSpy(ctx: (&mut anyopaque)?, event: &mut HookSpyEvent);`
- `export fn debugAfterSpy(ctx: (&mut anyopaque)?, event: &mut HookSpyEvent);`
- `export fn createDebugger(allocator: std.mem.Allocator, hooks: &mut Hookable, options: CreateDebuggerOptions): !&mut HookDebugger;`
