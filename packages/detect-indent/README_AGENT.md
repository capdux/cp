# detect-indent@7.0.2 (Agent Quickref)

> Detect the indentation of code | License: MIT
> Import: `import { ... } from "detect-indent";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum IndentType`

## Functions
- `export fn indentTypeToString(kind: IndentType): &[]u8;`
- `export fn shouldIgnoreSingleSpace(ignoreSingleSpaces: bool, indentKind: IndentType, value: usize): bool;`
- `export fn encodeIndentsKey(allocator: std.mem.Allocator, indentKind: IndentType, indentAmount: usize): ![]u8;`
- `export fn decodeIndentsKey(indentsKey: &[]u8): !DecodedIndentsKey;`
- `export fn makeIndentString(allocator: std.mem.Allocator, kind: IndentType, amount: usize): ![]u8;`
- `export fn matchLeadingIndent(line: &[]u8): LeadingMatch?;`
- `export fn findEntryIndex(entries: &[]IndentMapEntry, key: &[]u8): usize?;`
- `export fn freeEntries(allocator: std.mem.Allocator, entries: &mut std.ArrayListUnmanaged(IndentMapEntry));`
- `export fn makeIndentsMap(allocator: std.mem.Allocator, text: &[]u8, ignoreSingleSpaces: bool): !std.ArrayListUnmanaged(IndentMapEntry);`
- `export fn getMostUsedKey(indents: &[]IndentMapEntry): (&[]u8)?;`
- `export fn detectIndent(allocator: std.mem.Allocator, text: &[]u8): !Indent;`
