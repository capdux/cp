# err-code@3.0.1 (Agent Quickref)

> Create an error with a code (npm err-code 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "err-code";` | Full types: `src/index.d.cp`

## Functions
- `export fn assign(allocator: std.mem.Allocator, obj: &mut CodedError, props: &[]PropEntry): &mut CodedError ! ErrCodeError;`
- `export fn createError(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, code: (&[]u8)?, props: &[]PropEntry): CodedError ! ErrCodeError;`
- `export fn createErrorWithCode(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, code: &[]u8): CodedError ! ErrCodeError;`
- `export fn createErrorWithProps(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, props: &[]PropEntry): CodedError ! ErrCodeError;`
- `export fn rejectStringError(raw: &[]u8): ErrCodeError;`
