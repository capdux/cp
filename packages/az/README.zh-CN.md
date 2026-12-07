[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# az

> 版本：`1.3.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Explicit numeric casts (cast, checked, saturating, wrapping, overflowing, round/ceil/floor/trunc) — 1:1 port of crates.io/az

## 安装与导入

```bash
cap add az
```

```cp
import { cast } from "az";
```

## 核心导出 API

- `export fn cast(comptime Dst: type, src: auto): Dst;`
- `export fn checkedCast(comptime Dst: type, src: auto): Dst?;`
- `export fn strictCast(comptime Dst: type, src: auto): Dst;`
- `export fn unwrappedCast(comptime Dst: type, src: auto): Dst;`
- `export fn saturatingCast(comptime Dst: type, src: auto): Dst;`
- `export fn wrappingCast(comptime Dst: type, src: auto): Dst;`
- `export fn overflowingCast(comptime Dst: type, src: auto): OverflowingResult(Dst);`
- `export fn Az(comptime T: type): type;`
- `export fn az(val: auto): Az(@TypeOf(val));`
- `export fn saturatingCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: &[]Src);`
- `export fn wrappingCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: &[]Src);`
- `export fn checkedCastSlice(comptime Dst: type, comptime Src: type, dst: []Dst, src: &[]Src): bool;`
- `export fn fitsIn(comptime Dst: type, val: auto): bool;`
- `export fn clampedCast(comptime Dst: type, val: auto, min_val: @TypeOf(val), max_val: @TypeOf(val)): Dst;`
