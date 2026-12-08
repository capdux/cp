# intl-messageformat@12.2.1 (Agent Quickref)

> ICU MessageFormat compiler and formatter with number, date, time, plural, selectordinal, select, XML tags, and FormatError diagnostics | License: BSD-3-Clause
> Import: `import { ... } from "intl-messageformat";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ErrorCode`
- `export enum PartType`
- `export enum PluralType`
- `export enum ElementKind`
- `export enum ValueKind`

## Functions
- `export fn selectPluralRule(locale: &[]u8, n: f64, ptype: PluralType): &[]u8;`
- `export fn findBalancedBrace(src: &[]u8, start: usize): usize?;`
- `export fn parsePluralOrSelectOptions(alloc: std.mem.Allocator, body: &[]u8, allow_offset: bool, out_offset: &mut i64): ![]SelectOption;`
- `export fn parseIcuMessage(alloc: std.mem.Allocator, src: &[]u8, in_plural: bool): ![]AstElement;`
- `export fn formatNumberStyled(alloc: std.mem.Allocator, val: f64, style: &[]u8, cfg: FormatsConfig): ![]u8;`
- `export fn lookupValue(values: &[]FormatValue, name: &[]u8): FormatValue?;`
- `export fn mergeLiteral(alloc: std.mem.Allocator, parts: &[]MessagePart): ![]MessagePart;`
- `export fn formatElementsToParts(alloc: std.mem.Allocator, els: &[]AstElement, locale: &[]u8, cfg: FormatsConfig, values: &[]FormatValue, current_plural: f64?): ![]MessagePart;`
