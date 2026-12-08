# query-selector-shadow-dom@1.0.1 (Agent Quickref)

> Query selectors and selector normalizer piercing Shadow DOM roots (npm/query-selector-shadow-dom@1.0.1) | License: MIT
> Import: `import { ... } from "query-selector-shadow-dom";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum DomNodeType`

## Functions
- `export fn isWs(c: u8): bool;`
- `export fn isCombinator(c: u8): bool;`
- `export fn normalizeSelector(allocator: std.mem.Allocator, rawSel: &[]u8): ![]u8;`
- `export fn splitByCharacterUnlessQuoted(allocator: std.mem.Allocator, selector: &[]u8, ch: u8): ![][]u8;`
- `export fn isDocumentNode(node: &ShadowElement): bool;`
- `export fn findParentOrHost(element: &ShadowElement, root: &ShadowElement): (&ShadowElement)?;`
- `export fn collectRec(allocator: std.mem.Allocator, node: &ShadowElement, out: &mut std.ArrayList(*const ShadowElement)): !void;`
- `export fn collectAllElementsDeep(allocator: std.mem.Allocator, selector: (&[]u8)?, root: &ShadowElement): ![]&ShadowElement;`
- `export fn elementMatchesChain(el: &ShadowElement, parts: &[]&[]u8, root: &ShadowElement): bool;`
- `export fn querySelectorAllDeep(allocator: std.mem.Allocator, rawSelector: &[]u8, root: &ShadowElement): ![]&ShadowElement;`
- `export fn querySelectorDeep(allocator: std.mem.Allocator, rawSelector: &[]u8, root: &ShadowElement): !(&ShadowElement)?;`
