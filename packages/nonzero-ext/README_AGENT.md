# nonzero-ext@0.3.0 (Agent Quickref)

> Extensions, generic traits, and compile-time checked constructors for non-zero integer types (migrated from crates.io/nonzero_ext@0.3.0) | License: Apache-2.0
> Import: `import { ... } from "nonzero-ext";` | Full types: `src/index.d.cp`

## Functions
- `export fn NonZero(comptime T: type): type;`
- `export fn intoNonZero(comptime T: type, n: T): NonZero(T)?;`
- `export fn asNonZero(comptime T: type, n: T): NonZero(T)?;`
- `export fn intoNonZeroUnchecked(comptime T: type, n: T): NonZero(T);`
- `export fn asNonZeroUnchecked(comptime T: type, n: T): NonZero(T);`
- `export fn nonzero(comptime T: type, comptime n: T): NonZero(T);`
- `export fn filterNonZeros(comptime T: type, input: &[]T, out: []NonZero(T)): usize;`
- `export fn allNonZero(comptime T: type, input: &[]T): bool;`
- `export fn countNonZero(comptime T: type, input: &[]T): usize;`
- `export fn nzU8(n: u8): NonZeroU8?;`
- `export fn nzU16(n: u16): NonZeroU16?;`
- `export fn nzU32(n: u32): NonZeroU32?;`
- `export fn nzU64(n: u64): NonZeroU64?;`
- `export fn nzU128(n: u128): NonZeroU128?;`
- `export fn nzUsize(n: usize): NonZeroUsize?;`
- `export fn nzI8(n: i8): NonZeroI8?;`
- `export fn nzI16(n: i16): NonZeroI16?;`
- `export fn nzI32(n: i32): NonZeroI32?;`
- `export fn nzI64(n: i64): NonZeroI64?;`
- `export fn nzI128(n: i128): NonZeroI128?;`
- `export fn nzIsize(n: isize): NonZeroIsize?;`
- `export fn comptimeU8(comptime n: u8): NonZeroU8;`
- `export fn comptimeU16(comptime n: u16): NonZeroU16;`
- `export fn comptimeU32(comptime n: u32): NonZeroU32;`
- *(+9 more in `src/index.d.cp`)*
