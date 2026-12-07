# vtparse@0.7.0 (Agent Quickref)

> DEC ANSI / ECMA-48 virtual terminal escape sequence parser state machine with UTF-8 support | License: MIT
> Import: `import { ... } from "vtparse";` | Full types: `src/index.d.cp`

## Functions
- `export fn lookup(state: VTParseState, b: u8): LookupResult;`
- `export fn lookupEntry(state: VTParseState): VTParseAction;`
- `export fn lookupExit(state: VTParseState): VTParseAction;`
