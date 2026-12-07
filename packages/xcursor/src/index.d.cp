// Type definitions for CP

import { stat as sysStat, kindFromMode } from "cap:sys";
export enum CursorFormat {
    xcursor,
    scalable
}

export class IconWithDepth {
    path: []u8,
    depth: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SearchPathsEnvironment {
    home: (&[]u8)?,
    xcursor_path: (&[]u8)?,
    xdg_data_home: (&[]u8)?,
    xdg_data_dirs: (&[]u8)?,
    fn get(): SearchPathsEnvironment;
}

export fn getNonEmptyEnv(name: [*:0]&u8!): (&[]u8)?;
export fn joinTwo(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn joinThree(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;
export fn isDirPath(path: &[]u8): bool;
export fn expandHomeDir(alloc: std.mem.Allocator, path: &[]u8, home_dir: (&[]u8)?): !([]u8)?;
export fn themeSearchPaths(alloc: std.mem.Allocator, environment: SearchPathsEnvironment): ![][]u8;
export fn freeSearchPaths(alloc: std.mem.Allocator, paths: [][]u8);
export fn isXcursorSpaceOrSep(ch: u8): bool;
export fn parseTheme(alloc: std.mem.Allocator, content: &[]u8): !([]u8)?;
export fn themeInherits(alloc: std.mem.Allocator, file_path: &[]u8): ([]u8)?;
export fn collectThemeEntries(alloc: std.mem.Allocator, name: &[]u8, search_paths: &[][]u8): ![]ThemeDirEntry;
export fn freeThemeEntries(alloc: std.mem.Allocator, entries: []ThemeDirEntry);
export class CursorTheme {
    name: []u8,
    entries: []ThemeDirEntry,
    search_paths: [][]u8,
    fn load(alloc: std.mem.Allocator, name: &[]u8): !CursorTheme;
    fn loadWithSearchPaths(alloc: std.mem.Allocator, name: &[]u8, search_paths: [][]u8): !CursorTheme;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn loadIcon(alloc: std.mem.Allocator, icon_name: &[]u8): !([]u8)?;
    fn loadIconWithDepth(alloc: std.mem.Allocator, icon_name: &[]u8): !IconWithDepth?;
    fn loadScalable(alloc: std.mem.Allocator, icon_name: &[]u8): !([]u8)?;
    fn loadScalableWithDepth(alloc: std.mem.Allocator, icon_name: &[]u8): !IconWithDepth?;
    fn loadFormatWithDepth(alloc: std.mem.Allocator, icon_name: &[]u8, format: CursorFormat): !IconWithDepth?;
}

export fn loadFromTheme(alloc: std.mem.Allocator, theme_name: &[]u8, entries: &[]ThemeDirEntry, icon_name: &[]u8, format: CursorFormat, search_paths: &[][]u8, walked: &mut std.StringHashMap(void)): !IconWithDepth?;
