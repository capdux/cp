# external-editor@3.1.0 (Agent Quickref)

> Edit a string with the users preferred text editor using $VISUAL or $EDITOR | License: MIT
> Import: `import { ... } from "external-editor";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ErrorKind`

## Functions
- `export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;`
- `export fn splitStringBySpace(alloc: std.mem.Allocator, input: &[]u8): [][]u8 ! ExternalEditorError;`
- `export fn unescapeSpaces(alloc: std.mem.Allocator, piece: &[]u8): []u8 ! ExternalEditorError;`
- `export fn parseEditorCommand(alloc: std.mem.Allocator, raw_editor: &[]u8): EditorCommand ! ExternalEditorError;`
- `export fn decodeFileBuffer(alloc: std.mem.Allocator, raw: &[]u8): []u8 ! ExternalEditorError;`
- `export fn edit(alloc: std.mem.Allocator, initial_text: &[]u8, file_options: FileOptions): []u8 ! ExternalEditorError;`
