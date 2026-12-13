# typed-query-selector@2.12.4 (Agent Quickref)

> Typed CSS querySelector / querySelectorAll selector parser and DOM element interface resolver (ported from npm/typed-query-selector@2.12.4) | License: MIT
> Import: `import { ... } from "typed-query-selector";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ElementInterface`
- `export class ParsedSelector`

## Functions
- `export fn tagNameToInterface(tag: &[]u8): ElementInterface;`
- `export fn isCombinatorByte(b: u8): bool;`
- `export fn isTagChar(b: u8): bool;`
- `export fn parseSelector(selector: &[]u8): ParsedSelector;`
- `export fn parseSelectorList(selector_list: &[]u8): ElementInterface;`
