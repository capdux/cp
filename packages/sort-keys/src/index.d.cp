// Type definitions for CP

import { strEq } from "cap:ascii";
export class KeyContext {
    key: string,
    value: std.json.Value,
    path: &[]string,
    depth: i32,
}

export class Options {
    deep: bool,
    deepFn: DeepPredicateFn?,
    compare: CompareFn?,
    ignoreKeys: &[]string,
    ignoreKeysFn: IgnorePredicateFn?,
}

export fn shouldIgnoreKey(options: Options, ctx: KeyContext): bool;
export fn shouldProcessDeep(options: Options, ctx: KeyContext): bool;
export fn cloneValue(allocator: std.mem.Allocator, value: std.json.Value): std.json.Value ! SortKeysError;
export fn buildPath(allocator: std.mem.Allocator, parent_path: &[]string, key: string): []string ! SortKeysError;
export fn deepSortArray(allocator: std.mem.Allocator, arr: std.json.Array, current_path: &[]string, current_depth: i32, options: Options): std.json.Value ! SortKeysError;
export fn sortObject(allocator: std.mem.Allocator, obj: std.json.ObjectMap, current_path: &[]string, current_depth: i32, options: Options): std.json.Value ! SortKeysError;
export fn sortKeys(allocator: std.mem.Allocator, value: std.json.Value, options: Options): std.json.Value ! SortKeysError;
