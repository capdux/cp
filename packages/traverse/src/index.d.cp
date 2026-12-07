// Type definitions for CP

import { JsonValue, JsonTag } from "cap:json";
export enum ValueTag {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object
}

export class Entry {
    key: &[]u8,
    value: &mut Value,
}

export class Value {
    tag: ValueTag,
    bool_val: bool,
    num_val: f64,
    str_val: &[]u8,
    arr: std.ArrayListUnmanaged(*Value),
    obj: std.ArrayListUnmanaged(Entry),
    fn makeNull(allocator: std.mem.Allocator): *Value!;
    fn makeBool(allocator: std.mem.Allocator, b: bool): *Value!;
    fn makeNumber(allocator: std.mem.Allocator, n: f64): *Value!;
    fn makeString(allocator: std.mem.Allocator, s: &[]u8): *Value!;
    fn makeArray(allocator: std.mem.Allocator): *Value!;
    fn makeObject(allocator: std.mem.Allocator): *Value!;
    fn fromJson(allocator: std.mem.Allocator, jv: JsonValue): *Value!;
    fn push(_: auto, allocator: std.mem.Allocator, item: &mut Value): !void;
    fn setProp(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: &mut Value): !void;
    fn getProp(_: auto, key: &[]u8): (&mut Value)?;
    fn hasProp(_: auto, key: &[]u8): bool;
    fn deleteProp(_: auto, allocator: std.mem.Allocator, key: &[]u8): bool;
    fn isContainer(_: auto): bool;
    fn childCount(_: auto): usize;
    fn deinitTree(_: auto, allocator: std.mem.Allocator);
}

export fn deinitRec(node: &mut Value, allocator: std.mem.Allocator, visited: &mut std.ArrayListUnmanaged(*Value));
export fn parseIndex(key: &[]u8): usize?;
export fn isIndex(key: &[]u8): bool;
export fn countBelow(ascending: &[]usize, idx: usize): usize;
export fn wasSpliced(key: &[]u8, spliced: &[]usize): bool;
export fn shallowCopy(allocator: std.mem.Allocator, src: &mut Value): *Value!;
export class TraverseOptions {
    immutable: bool,
    include_symbols: bool,
}

export class WalkContext {
    allocator: std.mem.Allocator,
    node: &mut Value,
    orig_node: &mut Value,
    path: &[]&[]u8,
    parent: (&mut WalkContext)?,
    key: (&[]u8)?,
    orig_key: (&[]u8)?,
    spliced_siblings: (&mut std.ArrayListUnmanaged(usize))?,
    is_root: bool,
    not_root: bool,
    is_leaf: bool,
    not_leaf: bool,
    level: usize,
    is_first: bool,
    is_last: bool,
    circular: (&mut WalkContext)?,
    keep_going: bool,
    alive: &mut bool,
    before_hook: HookCallback?,
    after_hook: HookCallback?,
    pre_hook: HookCallback?,
    post_hook: HookCallback?,
    fn update(_: auto, new_val: &mut Value, stop_here: bool): !void;
    fn delete(_: auto, stop_here: bool);
    fn remove(_: auto, stop_here: bool): !void;
    fn before(_: auto, f: HookCallback);
    fn after(_: auto, f: HookCallback);
    fn pre(_: auto, f: HookCallback);
    fn post(_: auto, f: HookCallback);
    fn stop(_: auto);
    fn block(_: auto);
}

export fn walkNode(allocator: std.mem.Allocator, node_in: &mut Value, path_list: &mut std.ArrayListUnmanaged([]const u8), parents: &mut std.ArrayListUnmanaged(*WalkContext), spliced_siblings: (&mut std.ArrayListUnmanaged(usize))?, orig_key: (&[]u8)?, alive: &mut bool, options: TraverseOptions, cb: WalkCallback, user_ctx: &mut anyopaque, is_first: bool, is_last: bool): *Value!;
export class Traverse {
    value: &mut Value,
    options: TraverseOptions,
    fn init(root: &mut Value): Traverse;
    fn initWithOptions(root: &mut Value, options: TraverseOptions): Traverse;
    fn get(_: auto, path: &[]&[]u8): (&mut Value)?;
    fn has(_: auto, path: &[]&[]u8): bool;
    fn set(_: auto, allocator: std.mem.Allocator, path: &[]&[]u8, val: &mut Value): *Value!;
    fn forEach(_: auto, allocator: std.mem.Allocator, cb: WalkCallback, user_ctx: &mut anyopaque): *Value!;
    fn map(_: auto, allocator: std.mem.Allocator, cb: WalkCallback, user_ctx: &mut anyopaque): *Value!;
    fn paths(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged([][]const u8);
    fn nodes(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(*Value);
    fn clone(_: auto, allocator: std.mem.Allocator): *Value!;
}

export class PathsAcc {
    allocator: std.mem.Allocator,
    list: std.ArrayListUnmanaged([][]const u8),
}

export fn collectPathsCb(ctx: &mut WalkContext, raw: &mut anyopaque);
export class NodesAcc {
    allocator: std.mem.Allocator,
    list: std.ArrayListUnmanaged(*Value),
}

export fn collectNodesCb(ctx: &mut WalkContext, raw: &mut anyopaque);
export fn cloneRec(allocator: std.mem.Allocator, src: &mut Value, src_parents: &mut std.ArrayListUnmanaged(*Value), dst_nodes: &mut std.ArrayListUnmanaged(*Value)): *Value!;
export fn traverse(root: &mut Value): Traverse;
