# w3c-keyname@2.2.8 (Agent Quickref)

> Get a KeyboardEvent.key-style string from a key event (npm w3c-keyname 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "w3c-keyname";` | Full types: `src/index.d.cp`

## Functions
- `export fn buildBaseTable(): [256](&[]u8)?;`
- `export fn buildShiftTable(): [256](&[]u8)?;`
- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn baseKeyName(code: u16): (&[]u8)?;`
- `export fn shiftKeyName(code: u16): (&[]u8)?;`
- `export fn keyNameWithPlatform(event: KeyEvent, platform: PlatformFlags): &[]u8;`
- `export fn keyName(event: KeyEvent): &[]u8;`
