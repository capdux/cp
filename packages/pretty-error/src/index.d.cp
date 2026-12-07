// Type definitions for CP

import { hasAnsi, stripAnsi } from "cap:ansi";
import { NODE_PATHS, isNodePath } from "./nodePaths.cp";
import { PrettyStyle, parseColorName, appendStyled, appendSpaces } from "./defaultStyle.cp";
import { ErrorInput, TraceItem, RectifiedPath, ParsedError, fixPath, rectifyPath } from "./parsedError.cp";
export class AliasRule {
    pattern: &[]u8,
    replacement: &[]u8,
}

export class PrettyErrorConfig {
    max_items: usize?,
    use_colors: bool?,
    skip_node_files: bool?,
    skip_packages: (&[]&[]u8)?,
    skip_paths: (&[]&[]u8)?,
    aliases: (&[]AliasRule)?,
}

export fn stripModuleExportsFilter(alloc: std.mem.Allocator, item: &mut TraceItem, idx: usize);
export fn replaceFirst(alloc: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, replacement: &[]u8): []u8 ! AnyErr;
export class PrettyError {
    alloc: std.mem.Allocator,
    use_colors: bool,
    max_items: usize,
    style: PrettyStyle,
    packages_to_skip: std.ArrayListUnmanaged([]const u8),
    paths_to_skip: std.ArrayListUnmanaged([]const u8),
    aliases: std.ArrayListUnmanaged(AliasRule),
    skip_callbacks: std.ArrayListUnmanaged(*const fn (*const TraceItem, usize) bool),
    filter_callbacks: std.ArrayListUnmanaged(*const fn (std.mem.Allocator, *TraceItem, usize) void),
    parsed_error_filters: std.ArrayListUnmanaged(*const fn (*ParsedError) void),
    fn init(alloc: std.mem.Allocator): PrettyError;
    fn deinit(_: auto);
    fn withoutColors(_: auto): &mut PrettyError;
    fn withColors(_: auto): &mut PrettyError;
    fn setMaxItems(_: auto, max_items: usize): &mut PrettyError;
    fn setStyle(_: auto, style: PrettyStyle): &mut PrettyError;
    fn skipPackage(_: auto, pkg: &[]u8): &mut PrettyError ! AnyErr;
    fn unskipPackage(_: auto, pkg: &[]u8): &mut PrettyError;
    fn unskipAllPackages(_: auto): &mut PrettyError;
    fn skipPath(_: auto, path: &[]u8): &mut PrettyError ! AnyErr;
    fn unskipPath(_: auto, path: &[]u8): &mut PrettyError;
    fn unskipAllPaths(_: auto): &mut PrettyError;
    fn skipNodeFiles(_: auto): &mut PrettyError ! AnyErr;
    fn unskipNodeFiles(_: auto): &mut PrettyError;
    fn skip(_: auto, cb: &(&TraceItem, usize) => bool): &mut PrettyError ! AnyErr;
    fn unskipAll(_: auto): &mut PrettyError;
    fn filter(_: auto, cb: &(std.mem.Allocator, &mut TraceItem, usize) => void): &mut PrettyError ! AnyErr;
    fn removeAllFilters(_: auto): &mut PrettyError;
    fn filterParsedError(_: auto, cb: &(&mut ParsedError) => void): &mut PrettyError ! AnyErr;
    fn removeAllParsedErrorFilters(_: auto): &mut PrettyError;
    fn alias(_: auto, pattern: &[]u8, replacement: &[]u8): &mut PrettyError ! AnyErr;
    fn removeAlias(_: auto, pattern: &[]u8): &mut PrettyError;
    fn removeAllAliases(_: auto): &mut PrettyError;
    fn config(_: auto, cfg: PrettyErrorConfig): &mut PrettyError ! AnyErr;
    fn shouldSkipOrFilter(pe_alloc: std.mem.Allocator, item: &mut TraceItem, item_num: usize): bool ! AnyErr;
    fn render(input: ErrorInput): []u8 ! AnyErr;
    fn renderStack(stack_text: &[]u8): []u8 ! AnyErr;
    fn renderParsed(pe: &mut ParsedError, use_colors: bool): []u8 ! AnyErr;
}

