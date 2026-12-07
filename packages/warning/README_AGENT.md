# warning@4.0.3 (Agent Quickref)

> A mirror of Facebook's Warning (formatted development-mode warning logger) | License: MIT
> Import: `import { ... } from "warning";` | Full types: `src/index.d.cp`

## Functions
- `export fn formatWarning(allocator: std.mem.Allocator, format: &[]u8, args: &[]&[]u8): []u8 ! WarningError;`
- `export fn checkWarning(allocator: std.mem.Allocator, condition: bool, format_opt: (&[]u8)?, args: &[]&[]u8, is_production: bool): ([]u8)? ! WarningError;`
- `export fn warning(allocator: std.mem.Allocator, condition: bool, format_opt: (&[]u8)?, args: &[]&[]u8): ([]u8)? ! WarningError;`
