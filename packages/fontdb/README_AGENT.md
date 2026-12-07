# fontdb@0.24.0 (Agent Quickref)

> Simple, in-memory font database with CSS Fonts Level 4 query matching and embedded TrueType/OpenType metadata parser — pure CP port of crates.io/fontdb | License: MIT
> Import: `import { ... } from "fontdb";` | Full types: `src/index.d.cp`

## Functions
- `export fn collectFamilies(alloc: std.mem.Allocator, name_table: NameTable): std.ArrayList(FamilyEntry) ! LoadError;`
- `export fn parseFaceInfo(alloc: std.mem.Allocator, source: Source, data: &[]u8, index: u32): FaceInfo ! LoadError;`
- `export fn isFontFileName(name: &[]u8): bool;`
