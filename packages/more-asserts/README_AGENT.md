# more-asserts@0.3.1 (Agent Quickref)

> Comparison, range, float, slice, and debug assertions with detailed failure diagnostics (migrated from crates.io/more-asserts@0.3.1) | License: Unlicense OR MIT OR Apache-2.0 OR CC0-1.0
> Import: `import { ... } from "more-asserts";` | Full types: `src/index.d.cp`

## Functions
- `export fn assertGt(comptime T: type, left: T, right: T);`
- `export fn assertGtMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn assertGe(comptime T: type, left: T, right: T);`
- `export fn assertGeMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn assertLt(comptime T: type, left: T, right: T);`
- `export fn assertLtMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn assertLe(comptime T: type, left: T, right: T);`
- `export fn assertLeMsg(comptime T: type, left: T, right: T, msg: &[]u8);`
- `export fn debugAssertGt(comptime T: type, left: T, right: T);`
- `export fn debugAssertGe(comptime T: type, left: T, right: T);`
- `export fn debugAssertLt(comptime T: type, left: T, right: T);`
- `export fn debugAssertLe(comptime T: type, left: T, right: T);`
- `export fn debugAssertUnreachable(msg: (&[]u8)?);`
- `export fn expectGt(comptime T: type, left: T, right: T): !void;`
- `export fn expectGe(comptime T: type, left: T, right: T): !void;`
- `export fn expectLt(comptime T: type, left: T, right: T): !void;`
- `export fn expectLe(comptime T: type, left: T, right: T): !void;`
- `export fn expectInRangeInclusive(comptime T: type, value: T, low: T, high: T): !void;`
- `export fn expectInRangeExclusive(comptime T: type, value: T, low: T, high: T): !void;`
- `export fn assertInRangeInclusive(comptime T: type, value: T, low: T, high: T);`
- `export fn assertInRangeExclusive(comptime T: type, value: T, low: T, high: T);`
- `export fn expectNearF64(left: f64, right: f64, epsilon: f64): !void;`
- `export fn expectNearF32(left: f32, right: f32, epsilon: f32): !void;`
- `export fn assertNearF64(left: f64, right: f64, epsilon: f64);`
- *(+26 more in `src/index.d.cp`)*
