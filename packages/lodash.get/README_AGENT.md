# lodash.get@4.4.2 (Agent Quickref)

> The lodash method _.get exported as a module | License: MIT
> Import: `import { ... } from "lodash.get";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ValueKind`

## Functions
- `export fn parseArrayIndex(key: &[]u8): usize?;`
- `export fn objectToString(val: Value): &[]u8;`
- `export fn eq(a: Value, b: Value): bool;`
- `export fn isArray(val: Value): bool;`
- `export fn isObject(val: Value): bool;`
- `export fn isObjectLike(val: Value): bool;`
- `export fn isFunction(val: Value): bool;`
- `export fn isSymbol(val: Value): bool;`
- `export fn isKeyable(key: &[]u8): bool;`
- `export fn isNegativeZero(n: f64): bool;`
- `export fn baseToString(allocator: std.mem.Allocator, val: Value): ![]u8;`
- `export fn toString(allocator: std.mem.Allocator, val: Value): ![]u8;`
- `export fn toKey(allocator: std.mem.Allocator, val: Value): ![]u8;`
- `export fn assocIndexOf(entries: &[]ListCacheEntry, key: &[]u8): usize?;`
- `export fn freeSegments(allocator: std.mem.Allocator, segs: [][]u8);`
- `export fn cloneSegments(allocator: std.mem.Allocator, segs: &[]&[]u8): ![][]u8;`
- `export fn isPlainProp(s: &[]u8): bool;`
- `export fn isDeepProp(s: &[]u8): bool;`
- `export fn isKey(path: &[]u8, object: (&Value)?): bool;`
- `export fn unescapeQuoted(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn isNumericBracketToken(raw: &[]u8): bool;`
- `export fn stringToPath(allocator: std.mem.Allocator, input: &[]u8): ![][]u8;`
- `export fn freePath(allocator: std.mem.Allocator, path: [][]u8);`
- `export fn getValue(object: (&Value)?, key: &[]u8): (&Value)?;`
- *(+5 more in `src/index.d.cp`)*
