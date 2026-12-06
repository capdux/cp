# html-url-attributes@3.0.1 (Agent Quickref)

> HTML URL properties and applicable element tag names (npm html-url-attributes 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "html-url-attributes";` | Full types: `src/index.d.cp`

## Functions
- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn asciiLower(c: u8): u8;`
- `export fn strEqIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn getUrlAttributes(): &[]UrlAttributeEntry;`
- `export fn lookupUrlAttribute(attrName: &[]u8): UrlAttributeEntry?;`
- `export fn isUrlAttributeName(attrName: &[]u8): bool;`
- `export fn getUrlAttributeElements(attrName: &[]u8): (&[]&[]u8)?;`
- `export fn isUrlAttributeForElement(attrName: &[]u8, tagName: &[]u8): bool;`
