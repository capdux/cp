# code-block-writer@13.0.3 (Agent Quickref)

> A simple code writer that assists with formatting and visualizing blocks of code (npm code-block-writer 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "code-block-writer";` | Full types: `src/index.d.cp`

## Functions
- `export fn isCharToHandle(ch: u8): bool;`
- `export fn escapeForWithinString(allocator: std.mem.Allocator, str: &[]u8, quote_kind: u8): ![]u8;`
- `export fn getStringFromStrOrFunc(direct_text: (&[]u8)?, provider: StrProviderFn?): &[]u8;`
- `export fn isRegExStart(current_char: u8, past_char: u8?, past_past_char: u8?): bool;`
- `export fn getIndentationText(allocator: std.mem.Allocator, use_tabs: bool, number_spaces: usize): ![]u8;`
- `export fn getSpacesAndTabsCount(str: &[]u8): SpacesAndTabsCount;`
- `export fn isOnlySpacesOrTabs(str: &[]u8): bool;`
