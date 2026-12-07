# normalize-range@0.1.2 (Agent Quickref)

> Wrap, limit, test, validate, and format numbers against bounded numeric ranges | License: MIT
> Import: `import { ... } from "normalize-range";` | Full types: `src/index.d.cp`

## Functions
- `export fn wrapRange(min: f64, max: f64, value: f64): f64;`
- `export fn limitRange(min: f64, max: f64, value: f64): f64;`
- `export fn testRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): bool;`
- `export fn validateRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;`
- `export fn formatRange(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;`
- `export fn wrap(min: f64, max: f64, value: f64): f64;`
- `export fn limit(min: f64, max: f64, value: f64): f64;`
- `export fn validate(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;`
- `export fn name(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;`
- `export fn curry(min: f64, max: f64, minExcl: bool, maxExcl: bool): Range;`
