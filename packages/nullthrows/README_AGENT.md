# nullthrows@1.1.1 (Agent Quickref)

> Assert that an optional value is non-null, returning the unwrapped value or an error | License: MIT
> Import: `import { ... } from "nullthrows";` | Full types: `src/index.d.cp`

## Functions
- `export fn nullthrows(comptime T: type, value: T?): T ! NullThrowsError;`
- `export fn nullthrowsWithMessage(comptime T: type, value: T?, message: (&[]u8)?, out_err: &mut NullError): T ! NullThrowsError;`
- `export fn nullthrowsStr(value: (&[]u8)?): &[]u8 ! NullThrowsError;`
