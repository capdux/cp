# linebreak@2.2.0 (Agent Quickref)

> Unicode UAX #14 Line Breaking Algorithm with LineBreaker, pair table, and contextual rules | License: MIT
> Import: `import { ... } from "linebreak";` | Full types: `src/index.d.cp`

## Functions
- `export fn isQuoteStart(c: u8): bool;`
- `export fn isQuoteEnd(c: u8): bool;`
- `export fn isCombiningException(c: u8): bool;`
- `export fn isHyphenStart(c: u8): bool;`
- `export fn isClosingClass(c: u8): bool;`
- `export fn isAksaraCtx(ctx: CharContext?): bool;`
- `export fn mapClass(c: u8): u8;`
- `export fn mapFirst(c: u8): u8;`
