[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# one-time

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Run the supplied function exactly one time (once) — 1:1 port of npm/one-time

## 安装与导入

```bash
cap add one-time
```

```cp
import { extractFnName } from "one-time";
```

## 核心导出 API

- `export fn extractFnName(raw_name: &[]u8): &[]u8;`
- `export fn one(comptime Arg: type, comptime Ret: type, callback: &(Arg) => Ret, raw_name: &[]u8): OneTime<Arg, Ret>;`
- `export fn oneVoid(comptime Ret: type, callback: &() => Ret, raw_name: &[]u8): OneTimeVoid<Ret>;`
- `export fn oneCtx(comptime Ctx: type, comptime Arg: type, comptime Ret: type, ctx: &mut Ctx, callback: &(&mut Ctx, Arg) => Ret, raw_name: &[]u8): OneTimeCtx<Ctx, Arg, Ret>;`
- `export fn oneAsync(comptime Arg: type, comptime Ret: type, callback: &(Arg) => Ret ! AnyErr, raw_name: &[]u8): OneTimeAsync<Arg, Ret>;`
