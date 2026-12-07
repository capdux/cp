# assert-matches@1.5.0 (Agent Quickref)

> Pattern matching assertion utilities (assert_matches / debug_assert_matches) in pure CP — 1:1 port of crates.io/assert_matches | License: MIT/Apache-2.0
> Import: `import { ... } from "assert-matches";` | Full types: `src/index.d.cp`

## Functions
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
