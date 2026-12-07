[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# compare-versions

> 版本：`6.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Compare semver version strings to find greater, equal or lesser (npm compare-versions@6.1.1 1:1 port in pure CP)

## 安装与导入

```bash
cap add compare-versions
```

```cp
import { parseCompareOperator } from "compare-versions";
```

## 核心导出 API

- `export enum CompareOperator`
- `export fn parseCompareOperator(op: &[]u8): !CompareOperator;`
- `export fn isAsciiDigit(c: u8): bool;`
- `export fn isAsciiAlpha(c: u8): bool;`
- `export fn isIdentChar(c: u8): bool;`
- `export fn isPrefixChar(c: u8): bool;`
- `export fn isWildcardChar(c: u8): bool;`
- `export fn isWildcard(s: &[]u8): bool;`
- `export fn parseIdentList(s: &[]u8, start: usize): usize?;`
- `export fn parseNumOrWildcard(s: &[]u8, start: usize): usize?;`
- `export fn matchSemver(version: &[]u8): ParsedSemver?;`
- `export fn validateAndParse(version: &[]u8): !ParsedSemver;`
- `export fn tryParseJsInt(v: &[]u8): i64?;`
- `export fn compareLex(a: &[]u8, b: &[]u8): i8;`
- `export fn compareStrings(a: &[]u8, b: &[]u8): i8;`
- `export fn compareSegments(a: &[]&[]u8, b: &[]&[]u8): i8;`
- `export fn comparePrereleaseStrings(p1: &[]u8, p2: &[]u8): i8;`
- `export fn compareVersions(v1: &[]u8, v2: &[]u8): !i8;`
- `export fn compare(v1: &[]u8, v2: &[]u8, operator: &[]u8): !bool;`
- `export fn compareOp(v1: &[]u8, v2: &[]u8, operator: CompareOperator): !bool;`
- `export fn isWhitespace(c: u8): bool;`
- `export fn isRangeOpChar(c: u8): bool;`
- `export fn isCmpOpChar(c: u8): bool;`
- `export fn cleanRangeWhitespace(allocator: std.mem.Allocator, range: &[]u8): ![]u8;`
- `export fn satisfies(allocator: std.mem.Allocator, version: &[]u8, range: &[]u8): !bool;`
- `export fn validate(version: &[]u8): bool;`
- `export fn parseStrictNum(s: &[]u8, start: usize): usize?;`
- `export fn parseStrictPrereleaseIdent(s: &[]u8, start: usize): usize?;`
- `export fn validateStrict(version: &[]u8): bool;`
