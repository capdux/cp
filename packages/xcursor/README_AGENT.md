# xcursor@0.3.12 (Agent Quickref)

> X11 cursor binary file format parser (header, TOC, image chunks, comment chunks) and cursor theme path resolver | License: MIT
> Import: `import { ... } from "xcursor";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CursorFormat`

## Functions
- `export fn getNonEmptyEnv(name: [*:0]&u8!): (&[]u8)?;`
- `export fn joinTwo(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn joinThree(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;`
- `export fn isDirPath(path: &[]u8): bool;`
- `export fn expandHomeDir(alloc: std.mem.Allocator, path: &[]u8, home_dir: (&[]u8)?): !([]u8)?;`
- `export fn themeSearchPaths(alloc: std.mem.Allocator, environment: SearchPathsEnvironment): ![][]u8;`
- `export fn freeSearchPaths(alloc: std.mem.Allocator, paths: [][]u8);`
- `export fn isXcursorSpaceOrSep(ch: u8): bool;`
- `export fn parseTheme(alloc: std.mem.Allocator, content: &[]u8): !([]u8)?;`
- `export fn themeInherits(alloc: std.mem.Allocator, file_path: &[]u8): ([]u8)?;`
- `export fn collectThemeEntries(alloc: std.mem.Allocator, name: &[]u8, search_paths: &[][]u8): ![]ThemeDirEntry;`
- `export fn freeThemeEntries(alloc: std.mem.Allocator, entries: []ThemeDirEntry);`
- `export fn loadFromTheme(alloc: std.mem.Allocator, theme_name: &[]u8, entries: &[]ThemeDirEntry, icon_name: &[]u8, format: CursorFormat, search_paths: &[][]u8, walked: &mut std.StringHashMap(void)): !IconWithDepth?;`
