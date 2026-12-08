# macro-rules-attribute@0.2.3 (Agent Quickref)

> Use declarative macro_rules! macros as #[apply(...)] attributes and #[derive(...)] helpers (migrated from crates.io/macro_rules_attribute) | License: Apache-2.0 OR MIT OR Zlib
> Import: `import { ... } from "macro-rules-attribute";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum InvocationKind`

## Functions
- `export fn expandApply(allocator: std.mem.Allocator, attr_args: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn expandMacroRulesAttribute(allocator: std.mem.Allocator, attr_args: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn expandDerive(allocator: std.mem.Allocator, derive_list: &[]u8, item_src: &[]u8): ![]u8;`
- `export fn parseTargetList(allocator: std.mem.Allocator, raw: &[]u8): !std.ArrayListUnmanaged(MacroTarget);`
- `export fn expandApplyChain(allocator: std.mem.Allocator, macro_paths: &[]&[]u8, item_src: &[]u8): ![]u8;`
- `export fn parseLeadingMacroAttr(src: &[]u8): ParsedSourceAttr?;`
- `export fn isValidRustPath(path_str: &[]u8): bool;`
- `export fn stripTrailingBang(raw: &[]u8): &[]u8;`
- `export fn expandSource(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn hasMacroRulesAttr(src: &[]u8): bool;`
- `export fn countMacroInvocations(expanded: &[]u8): usize;`
- `export fn wrapInAnonymousConst(allocator: std.mem.Allocator, body: &[]u8): ![]u8;`
- `export fn generateReexport(allocator: std.mem.Allocator, macro_name: &[]u8): ![]u8;`
- `export fn validateMacroList(allocator: std.mem.Allocator, raw_list: &[]u8): bool;`
- `export fn isIdentChar(ch: u8): bool;`
- `export fn skipWs(s: &[]u8, start: usize): usize;`
- `export fn findClosingBracket(s: &[]u8, open_idx: usize): usize?;`
- `export fn formatApplyAttr(allocator: std.mem.Allocator, macro_path: &[]u8): ![]u8;`
- `export fn formatDeriveAttr(allocator: std.mem.Allocator, derive_list: &[]u8): ![]u8;`
- `export fn normalizeMacroPath(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn pathSegmentCount(path_str: &[]u8): usize;`
- `export fn macroBaseName(path_str: &[]u8): &[]u8;`
- `export fn isBuiltinAttrName(name: &[]u8): bool;`
- `export fn joinMacroList(allocator: std.mem.Allocator, names: &[]&[]u8): ![]u8;`
- *(+4 more in `src/index.d.cp`)*
