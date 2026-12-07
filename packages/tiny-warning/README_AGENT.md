# tiny-warning@1.0.3 (Agent Quickref)

> Lightweight warning helper for CP (port of alexreardon/tiny-warning) | License: MIT
> Import: `import { ... } from "tiny-warning";` | Full types: `src/index.d.cp`

## Functions
- `export fn setProduction(prod: bool);`
- `export fn isProduction(): bool;`
- `export fn warningCount(): usize;`
- `export fn lastWarning(): &[]u8;`
- `export fn resetWarnings();`
- `export fn warning(condition: bool, message: &[]u8);`
