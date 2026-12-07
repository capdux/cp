[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# assert-matches

> 版本：`1.5.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Pattern matching assertion utilities (assert_matches / debug_assert_matches) in pure CP — 1:1 port of crates.io/assert_matches

## 安装与导入

```bash
cap add assert-matches
```

```cp
import { debugAssertionsEnabled } from "assert-matches";
```

## 核心导出 API

- `export fn debugAssertionsEnabled(): bool;`
- `export fn formatMismatch(buf: []u8, actual_repr: &[]u8, pattern_repr: &[]u8, custom_msg: (&[]u8)?): &[]u8;`
- `export fn checkMatches(matched: bool): !void;`
- `export fn checkMatchesGuard(matched: bool, guard: bool): !void;`
- `export fn assertMatches(matched: bool, actual_repr: &[]u8, pattern_repr: &[]u8);`
- `export fn assertMatchesMsg(matched: bool, actual_repr: &[]u8, pattern_repr: &[]u8, custom_msg: &[]u8);`
- `export fn assertMatchesGuard(matched: bool, guard: bool, actual_repr: &[]u8, pattern_repr: &[]u8, guard_repr: &[]u8);`
- `export fn assertMatchesGuardMsg(matched: bool, guard: bool, actual_repr: &[]u8, pattern_repr: &[]u8, guard_repr: &[]u8, custom_msg: &[]u8);`
- `export fn assertMatchesTag(value: T, expected_tag: E);`
- `export fn checkMatchesTag(value: T, expected_tag: E): !void;`
- `export fn checkMatchesAnyTag(value: T, expected_tags: S): !void;`
- `export fn debugAssertMatches(matched: bool, actual_repr: &[]u8, pattern_repr: &[]u8);`
- `export fn debugAssertMatchesMsg(matched: bool, actual_repr: &[]u8, pattern_repr: &[]u8, custom_msg: &[]u8);`
