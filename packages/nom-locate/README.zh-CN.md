[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# nom-locate

> 版本：`5.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Special input span type tracking byte offset, line number, column, and extra metadata for parsers

## 安装与导入

```bash
cap add nom-locate
```

```cp
import { SplitResult } from "nom-locate";
```

## 核心导出 API

- `export fn SplitResult(comptime X: type): type;`
- `export fn naiveNumChars(bytes: &[]u8): usize;`
- `export fn asciiEqIgnoreCase(a: u8, b: u8): bool;`
- `export fn LocatedSpan(comptime X: type): type;`
- `export fn newSpan(program: &[]u8): Span;`
- `export fn position(comptime X: type, s: LocatedSpan(X)): SplitResult(X);`
- `export fn tag(comptime X: type, s: LocatedSpan(X), tag_str: &[]u8): SplitResult(X)?;`
- `export fn tagNoCase(comptime X: type, s: LocatedSpan(X), tag_str: &[]u8): SplitResult(X)?;`
- `export fn takeUntil(comptime X: type, s: LocatedSpan(X), needle: &[]u8): SplitResult(X)?;`
- `export fn take(comptime X: type, s: LocatedSpan(X), count: usize): SplitResult(X)?;`
- `export fn takeWhile(comptime X: type, s: LocatedSpan(X), predicate: (u8) => bool): SplitResult(X);`
- `export fn takeWhile1(comptime X: type, s: LocatedSpan(X), predicate: (u8) => bool): SplitResult(X)?;`
- `export fn takeWhileMN(comptime X: type, s: LocatedSpan(X), m: usize, n: usize, predicate: (u8) => bool): SplitResult(X)?;`
- `export fn takeTill(comptime X: type, s: LocatedSpan(X), predicate: (u8) => bool): SplitResult(X);`
- `export fn rest(comptime X: type, s: LocatedSpan(X)): SplitResult(X);`
- `export fn recognize(comptime X: type, start: LocatedSpan(X), end: LocatedSpan(X)): LocatedSpan(X);`
