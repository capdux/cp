# web-atoms@0.3.0 (Agent Quickref)

> HTML5/SVG/MathML/XML namespace atoms, C1 replacements, and complete 2,231-entry named character references table (CP port of crates.io/web_atoms) | License: MIT OR Apache-2.0
> Import: `import { ... } from "web-atoms";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class NamespaceEntry`
- `export class CodepointPair`
- `export class QualName`

## Functions
- `export fn c1Replacement(cp: u32): u21?;`
- `export fn namespaceUrl(prefix: &[]u8): (&[]u8)?;`
- `export fn namespacePrefix(url: &[]u8): (&[]u8)?;`
- `export fn entryAt(idx: usize): NamedEntityEntry;`
- `export fn lookupNamedEntity(name_no_amp: &[]u8): CodepointPair?;`
- `export fn lookupNamedEntityAny(name: &[]u8): CodepointPair?;`
- `export fn isNamedEntityPrefix(prefix_no_amp: &[]u8): bool;`
- `export fn getNamedEntityOrPrefix(key_no_amp: &[]u8): CodepointPair?;`
