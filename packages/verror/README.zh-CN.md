[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# verror

> 版本：`1.10.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Joyent structured and chained errors (VError, WError, SError, MultiError) with sprintf formatting, info merging, findCauseByName, and fullStack

## 安装与导入

```bash
cap add verror
```

```cp
import { appendEscapedJsonString } from "verror";
```

## 核心导出 API

- `export enum VErrorKind`
- `export fn appendEscapedJsonString(a: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn formatArgString(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg, strict: bool): !void;`
- `export fn formatArgInt(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg, hex: bool, upper: bool): !void;`
- `export fn formatArgJson(a: std.mem.Allocator, out: &mut std.ArrayList(u8), arg: SprintfArg): !void;`
- `export fn sprintf(allocator: std.mem.Allocator, fmt: &[]u8, args: &[]SprintfArg, strict: bool): ![]u8;`
- `export fn defaultNameForKind(kind: VErrorKind): &[]u8;`
- `export fn cause(err: &VError): (&VError)?;`
- `export fn info(allocator: std.mem.Allocator, err: &VError): ![]InfoEntry;`
- `export fn collectInfoRecursive(allocator: std.mem.Allocator, entries: &mut std.ArrayList(InfoEntry), err: &VError): !void;`
- `export fn infoGet(entries: &[]InfoEntry, key: &[]u8): (&[]u8)?;`
- `export fn findCauseByName(err: &VError, targetName: &[]u8): (&VError)?;`
- `export fn hasCauseWithName(err: &VError, targetName: &[]u8): bool;`
- `export fn fullStack(allocator: std.mem.Allocator, err: &VError): ![]u8;`
- `export fn errorFromList(allocator: std.mem.Allocator, errs: &[]&VError): !ErrorListResult;`
- `export fn errorForEach(comptime Ctx: type, err: &VError, ctx: &mut Ctx, visitor: &(&mut Ctx, &VError) => void);`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`verror@1.10.1`)，许可证：MIT
