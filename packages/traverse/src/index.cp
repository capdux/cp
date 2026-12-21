// Source: npm/traverse@0.6.14 (https://github.com/ljharb/js-traverse, MIT) | Upstream LOC: 559 -> CP LOC: 612 (109.5%)
// Deep tree traversal and transformation over JSON/object values.

const std = @import("std");
import { JsonValue, JsonTag } from "cap:json";

pub const TraverseError = error{ InvalidTarget, KeyNotFound, OutOfMemory };

pub enum ValueTag { Null, Bool, Number, String, Array, Object }

pub struct Entry {
    key: []const u8,
    value: *Value,
}

pub struct Value {
    tag: ValueTag = .Null,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    str_val: []const u8 = "",
    arr: std.ArrayListUnmanaged(*Value) = .empty,
    obj: std.ArrayListUnmanaged(Entry) = .empty,

    pub static fn makeNull(allocator: std.mem.Allocator): !*Value {
        let v = try unsafe { allocator.create(Value) };
        v.* = Value{ tag: .Null };
        return v;
    }

    pub static fn makeBool(allocator: std.mem.Allocator, b: bool): !*Value {
        let v = try unsafe { allocator.create(Value) };
        v.* = Value{ tag: .Bool, bool_val: b };
        return v;
    }

    pub static fn makeNumber(allocator: std.mem.Allocator, n: f64): !*Value {
        let v = try unsafe { allocator.create(Value) };
        v.* = Value{ tag: .Number, num_val: n };
        return v;
    }

    pub static fn makeString(allocator: std.mem.Allocator, s: []const u8): !*Value {
        let v = try unsafe { allocator.create(Value) };
        const dup = try unsafe { allocator.dupe(u8, s) };
        v.* = Value{ tag: .String, str_val: dup };
        return v;
    }

    pub static fn makeArray(allocator: std.mem.Allocator): !*Value {
        let v = try unsafe { allocator.create(Value) };
        v.* = Value{ tag: .Array };
        return v;
    }

    pub static fn makeObject(allocator: std.mem.Allocator): !*Value {
        let v = try unsafe { allocator.create(Value) };
        v.* = Value{ tag: .Object };
        return v;
    }

    pub static fn fromJson(allocator: std.mem.Allocator, jv: JsonValue): !*Value {
        return switch (jv.tag) {
            .Null => try Value.makeNull(allocator),
            .Bool => try Value.makeBool(allocator, jv.bool_val),
            .Number => try Value.makeNumber(allocator, jv.num_val),
            .String => try Value.makeString(allocator, jv.str_val),
            .Array => {
                const a = try Value.makeArray(allocator);
                for (item of jv.arr_val) {
                    const child = try Value.fromJson(allocator, item);
                    try a.arr.append(allocator, child);
                }
                return a;
            },
            .Object => {
                const o = try Value.makeObject(allocator);
                for (f of jv.obj_val) {
                    const child = try Value.fromJson(allocator, f.value);
                    try o.setProp(allocator, f.key, child);
                }
                return o;
            },
        };
    }

    pub fn push(*_, allocator: std.mem.Allocator, item: *Value): void ! {
        if (_.tag != .Array) return TraverseError.InvalidTarget;
        try _.arr.append(allocator, item);
    }

    pub fn setProp(*_, allocator: std.mem.Allocator, key: []const u8, val: *Value): void ! {
        if (_.tag == .Object) {
            for (*e of _.obj.items) {
                if (std.mem.eql(u8, e.key, key)) {
                    e.value = val;
                    return;
                }
            }
            const kdup = try unsafe { allocator.dupe(u8, key) };
            try _.obj.append(allocator, Entry{ key: kdup, value: val });
            return;
        }
        if (_.tag == .Array) {
            const idx = parseIndex(key) ?? return TraverseError.InvalidTarget;
            if (idx < _.arr.items.len) {
                _.arr.items[idx] = val;
                return;
            }
            return TraverseError.InvalidTarget;
        }
        return TraverseError.InvalidTarget;
    }

    pub fn getProp(*_, key: []const u8): (*Value)? {
        if (_.tag == .Object) {
            for (e of _.obj.items) {
                if (std.mem.eql(u8, e.key, key)) return e.value;
            }
            return null;
        }
        if (_.tag == .Array) {
            const idx = parseIndex(key) ?? return null;
            if (idx < _.arr.items.len) return _.arr.items[idx];
            return null;
        }
        return null;
    }

    pub fn hasProp(*_, key: []const u8): bool {
        return _.getProp(key) != null;
    }

    pub fn deleteProp(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        if (_.tag == .Object) {
            for (i of 0.._.obj.items.len) {
                if (std.mem.eql(u8, _.obj.items[i].key, key)) {
                    unsafe { allocator.free(_.obj.items[i].key); }
                    * = _.obj.orderedRemove(i);
                    return true;
                }
            }
        }
        return false;
    }

    pub fn isContainer(*_): bool {
        return _.tag == .Array || _.tag == .Object;
    }

    pub fn childCount(*_): usize {
        return switch (_.tag) {
            .Array => _.arr.items.len,
            .Object => _.obj.items.len,
            else => 0,
        };
    }

    pub fn deinitTree(*_, allocator: std.mem.Allocator) {
        let visited: std.ArrayListUnmanaged(*Value) = .empty;
        defer visited.deinit(allocator);
        deinitRec(_, allocator, &visited);
    }
}

fn deinitRec(node: *Value, allocator: std.mem.Allocator, visited: *std.ArrayListUnmanaged(*Value)) {
    for (v of visited.items) {
        if (v == node) return;
    }
    visited.append(allocator, node) catch return;
    switch (node.tag) {
        .String => unsafe { allocator.free(node.str_val) },
        .Array => {
            for (child of node.arr.items) deinitRec(child, allocator, visited);
            node.arr.deinit(allocator);
        },
        .Object => {
            for (e of node.obj.items) {
                unsafe { allocator.free(e.key); }
                deinitRec(e.value, allocator, visited);
            }
            node.obj.deinit(allocator);
        },
        else => {},
    }
    unsafe { allocator.destroy(node); }
}

const MAX_ARRAY_LEN: u64 = 4294967295;

pub fn parseIndex(key: []const u8): usize? {
    if (key.len == 0) return null;
    if (key.len > 1 && key[0] == '0') return null;
    const val = std.fmt.parseInt(u64, key, 10) catch return null;
    if (val >= MAX_ARRAY_LEN) return null;
    return @intCast(val);
}

pub fn isIndex(key: []const u8): bool {
    return parseIndex(key) != null;
}

pub fn countBelow(ascending: []const usize, idx: usize): usize {
    let low: usize = 0;
    let high: usize = ascending.len;
    while (low < high) {
        const mid = (low + high) / 2;
        if (ascending[mid] < idx) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

fn wasSpliced(key: []const u8, spliced: []const usize): bool {
    if (spliced.len == 0) return false;
    const idx = parseIndex(key) ?? return false;
    const pos = countBelow(spliced, idx);
    return pos < spliced.len && spliced[pos] == idx;
}

fn shallowCopy(allocator: std.mem.Allocator, src: *Value): !*Value {
    return switch (src.tag) {
        .Null => try Value.makeNull(allocator),
        .Bool => try Value.makeBool(allocator, src.bool_val),
        .Number => try Value.makeNumber(allocator, src.num_val),
        .String => try Value.makeString(allocator, src.str_val),
        .Array => {
            const dst = try Value.makeArray(allocator);
            for (item of src.arr.items) try dst.arr.append(allocator, item);
            return dst;
        },
        .Object => {
            const dst = try Value.makeObject(allocator);
            for (e of src.obj.items) try dst.setProp(allocator, e.key, e.value);
            return dst;
        },
    };
}

pub struct TraverseOptions {
    immutable: bool = false,
    include_symbols: bool = false,
}

pub type WalkCallback = fn(*WalkContext, *anyopaque): void;
pub type HookCallback = fn(*WalkContext, *anyopaque): void;

pub struct WalkContext {
    allocator: std.mem.Allocator,
    node: *Value,
    orig_node: *Value,
    path: []const []const u8,
    parent: (*WalkContext)? = null,
    key: ([]const u8)? = null,
    orig_key: ([]const u8)? = null,
    spliced_siblings: (*std.ArrayListUnmanaged(usize))? = null,
    is_root: bool = false,
    not_root: bool = true,
    is_leaf: bool = true,
    not_leaf: bool = false,
    level: usize = 0,
    is_first: bool = false,
    is_last: bool = false,
    circular: (*WalkContext)? = null,
    keep_going: bool = true,
    alive: *bool,
    before_hook: HookCallback? = null,
    after_hook: HookCallback? = null,
    pre_hook: HookCallback? = null,
    post_hook: HookCallback? = null,

    pub fn update(*_, new_val: *Value, stop_here: bool): void ! {
        if (!_.is_root) {
            const empty_spliced: []const usize = [];
            const spliced = if (_.spliced_siblings != null) _.spliced_siblings.?.items else empty_spliced;
            const ok = _.orig_key ?? "";
            if (!wasSpliced(ok, spliced)) {
                if (p := _.parent) {
                    if (k := _.key) try p.node.setProp(_.allocator, k, new_val);
                }
            }
        }
        _.node = new_val;
        if (stop_here) _.keep_going = false;
    }

    pub fn delete(*_, stop_here: bool) {
        if (_.is_root) {
            if (stop_here) _.keep_going = false;
            return;
        }
        const empty_spliced: []const usize = [];
            const spliced = if (_.spliced_siblings != null) _.spliced_siblings.?.items else empty_spliced;
        const ok = _.orig_key ?? "";
        if (!wasSpliced(ok, spliced)) {
            if (p := _.parent) {
                if (k := _.key) * = p.node.deleteProp(_.allocator, k);
            }
        }
        if (stop_here) _.keep_going = false;
    }

    pub fn remove(*_, stop_here: bool): void ! {
        if (p := _.parent) {
            if (p.node.tag == .Array) {
                if (ok := _.orig_key) {
                    if (idx0 := parseIndex(ok)) {
                        if (sibs := _.spliced_siblings) {
                            let idx = idx0;
                            let at = countBelow(sibs.items, idx);
                            while (at < sibs.items.len && sibs.items[at] == idx) {
                                idx += 1;
                                at += 1;
                            }
                            if (idx - at < p.node.arr.items.len) {
                                * = p.node.arr.orderedRemove(idx - at);
                                try sibs.insert(_.allocator, at, idx);
                            }
                            if (stop_here) _.keep_going = false;
                            return;
                        }
                    }
                }
            }
        }
        _.delete(stop_here);
    }

    pub fn before(*_, f: HookCallback) { _.before_hook = f; }
    pub fn after(*_, f: HookCallback) { _.after_hook = f; }
    pub fn pre(*_, f: HookCallback) { _.pre_hook = f; }
    pub fn post(*_, f: HookCallback) { _.post_hook = f; }
    pub fn stop(*_) { _.alive.* = false; }
    pub fn block(*_) { _.keep_going = false; }
}

fn walkNode(
    allocator: std.mem.Allocator,
    node_in: *Value,
    path_list: *std.ArrayListUnmanaged([]const u8),
    parents: *std.ArrayListUnmanaged(*WalkContext),
    spliced_siblings: (*std.ArrayListUnmanaged(usize))?,
    orig_key: ([]const u8)?,
    alive: *bool,
    options: TraverseOptions,
    cb: WalkCallback,
    user_ctx: *anyopaque,
    is_first: bool,
    is_last: bool,
): !*Value {
    const node = if (options.immutable) try shallowCopy(allocator, node_in) else node_in;
    const is_root = path_list.items.len == 0;
    const parent_ctx: (*WalkContext)? = if (parents.items.len > 0) parents.items[parents.items.len - 1] else null;
    const cur_key: ([]const u8)? = if (path_list.items.len > 0) path_list.items[path_list.items.len - 1] else null;

    let circ: (*WalkContext)? = null;
    if (node.isContainer()) {
        for (p of parents.items) {
            if (p.orig_node == node_in) {
                circ = p;
                break;
            }
        }
    }

    const is_leaf = !node.isContainer() || node.childCount() == 0;
    let state = WalkContext{
        allocator: allocator,
        node: node,
        orig_node: node_in,
        path: path_list.items,
        parent: parent_ctx,
        key: cur_key,
        orig_key: orig_key,
        spliced_siblings: spliced_siblings,
        is_root: is_root,
        not_root: !is_root,
        is_leaf: is_leaf,
        not_leaf: !is_leaf,
        level: path_list.items.len,
        is_first: is_first,
        is_last: is_last,
        circular: circ,
        keep_going: true,
        alive: alive,
    };

    if (!alive.*) return state.node;
    cb(&state, user_ctx);
    if (bf := state.before_hook) bf(&state, user_ctx);
    if (!state.keep_going || !alive.*) return state.node;

    if (state.node.isContainer() && state.circular == null) {
        try parents.append(allocator, &state);
        let spliced_children: std.ArrayListUnmanaged(usize) = .empty;
        defer spliced_children.deinit(allocator);

        let keys: std.ArrayListUnmanaged([]const u8) = .empty;
        defer {
            if (state.node.tag == .Array) {
                for (k of keys.items) unsafe { allocator.free(k); }
            }
            keys.deinit(allocator);
        }

        if (state.node.tag == .Object) {
            for (e of state.node.obj.items) try keys.append(allocator, e.key);
        } else if (state.node.tag == .Array) {
            for (i of 0..state.node.arr.items.len) {
                const idx_str = try std.fmt.allocPrint(allocator, "{d}", .{i});
                try keys.append(allocator, idx_str);
            }
        }

        const total_keys = keys.items.len;
        for (i of 0..total_keys) {
            if (!alive.*) break;
            const listed_key = keys.items[i];
            if (wasSpliced(listed_key, spliced_children.items)) continue;

            let shifted_buf: [32]u8 = undefined;
            let eff_key = listed_key;
            if (state.node.tag == .Array && spliced_children.items.len > 0) {
                if (idx := parseIndex(listed_key)) {
                    const shifted = idx - countBelow(spliced_children.items, idx);
                    eff_key = std.fmt.bufPrint(&shifted_buf, "{d}", .{shifted}) catch listed_key;
                }
            }

            const child_ptr = state.node.getProp(eff_key) ?? continue;
            try path_list.append(allocator, eff_key);
            if (pf := state.pre_hook) pf(&state, user_ctx);

            const new_child = try walkNode(
                allocator, child_ptr, path_list, parents, &spliced_children, listed_key,
                alive, options, cb, user_ctx, i == 0, i + 1 == total_keys,
            );

            if (options.immutable && !wasSpliced(listed_key, spliced_children.items)) {
                let wbuf: [32]u8 = undefined;
                let wkey = listed_key;
                if (state.node.tag == .Array && spliced_children.items.len > 0) {
                    if (idx := parseIndex(listed_key)) {
                        const shifted = idx - countBelow(spliced_children.items, idx);
                        wkey = std.fmt.bufPrint(&wbuf, "{d}", .{shifted}) catch listed_key;
                    }
                }
                if (state.node.hasProp(wkey)) {
                    try state.node.setProp(allocator, wkey, new_child);
                }
            }

            if (postf := state.post_hook) postf(&state, user_ctx);
            * = path_list.pop();
        }
        * = parents.pop();
    }

    if (af := state.after_hook) af(&state, user_ctx);
    return state.node;
}

pub struct Traverse {
    value: *Value,
    options: TraverseOptions = TraverseOptions{},

    pub static fn init(root: *Value): Traverse {
        return Traverse{ value: root, options: TraverseOptions{} };
    }

    pub static fn initWithOptions(root: *Value, options: TraverseOptions): Traverse {
        return Traverse{ value: root, options: options };
    }

    pub fn get(*_, path: []const []const u8): (*Value)? {
        let cur: *Value = _.value;
        for (seg of path) {
            cur = cur.getProp(seg) ?? return null;
        }
        return cur;
    }

    pub fn has(*_, path: []const []const u8): bool {
        return _.get(path) != null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, path: []const []const u8, val: *Value): !*Value {
        if (path.len == 0) {
            _.value = val;
            return val;
        }
        let cur: *Value = _.value;
        for (i of 0..path.len - 1) {
            if (next := cur.getProp(path[i])) {
                cur = next;
            } else {
                const obj = try Value.makeObject(allocator);
                try cur.setProp(allocator, path[i], obj);
                cur = obj;
            }
        }
        try cur.setProp(allocator, path[path.len - 1], val);
        return val;
    }

    pub fn forEach(*_, allocator: std.mem.Allocator, cb: WalkCallback, user_ctx: *anyopaque): !*Value {
        let path_list: std.ArrayListUnmanaged([]const u8) = .empty;
        defer path_list.deinit(allocator);
        let parents: std.ArrayListUnmanaged(*WalkContext) = .empty;
        defer parents.deinit(allocator);
        let alive = true;
        _.value = try walkNode(allocator, _.value, &path_list, &parents, null, null, &alive, _.options, cb, user_ctx, true, true);
        return _.value;
    }

    pub fn map(*_, allocator: std.mem.Allocator, cb: WalkCallback, user_ctx: *anyopaque): !*Value {
        let path_list: std.ArrayListUnmanaged([]const u8) = .empty;
        defer path_list.deinit(allocator);
        let parents: std.ArrayListUnmanaged(*WalkContext) = .empty;
        defer parents.deinit(allocator);
        let alive = true;
        const imm_opts = TraverseOptions{ immutable: true, include_symbols: _.options.include_symbols };
        return try walkNode(allocator, _.value, &path_list, &parents, null, null, &alive, imm_opts, cb, user_ctx, true, true);
    }

    pub fn paths(*_, allocator: std.mem.Allocator): std.ArrayListUnmanaged([][]const u8) ! {
        let acc = PathsAcc{ allocator: allocator };
        errdefer {
            for (p of acc.list.items) {
                for (s of p) unsafe { allocator.free(s); }
                unsafe { allocator.free(p); }
            }
            acc.list.deinit(allocator);
        }
        * = try _.forEach(allocator, collectPathsCb, &acc);
        return acc.list;
    }

    pub fn nodes(*_, allocator: std.mem.Allocator): std.ArrayListUnmanaged(*Value) ! {
        let acc = NodesAcc{ allocator: allocator };
        errdefer acc.list.deinit(allocator);
        * = try _.forEach(allocator, collectNodesCb, &acc);
        return acc.list;
    }

    pub fn clone(*_, allocator: std.mem.Allocator): !*Value {
        let src_parents: std.ArrayListUnmanaged(*Value) = .empty;
        defer src_parents.deinit(allocator);
        let dst_nodes: std.ArrayListUnmanaged(*Value) = .empty;
        defer dst_nodes.deinit(allocator);
        return try cloneRec(allocator, _.value, &src_parents, &dst_nodes);
    }
}

struct PathsAcc {
    allocator: std.mem.Allocator,
    list: std.ArrayListUnmanaged([][]const u8) = .empty,
}

fn collectPathsCb(ctx: *WalkContext, raw: *anyopaque) {
    let acc: *PathsAcc = unsafe { @ptrCast(@alignCast(raw)) };
    let dup = unsafe { acc.allocator.alloc([]const u8, ctx.path.len) } catch return;
    for (i of 0..ctx.path.len) {
        dup[i] = unsafe { acc.allocator.dupe(u8, ctx.path[i]) } catch return;
    }
    acc.list.append(acc.allocator, dup) catch return;
}

struct NodesAcc {
    allocator: std.mem.Allocator,
    list: std.ArrayListUnmanaged(*Value) = .empty,
}

fn collectNodesCb(ctx: *WalkContext, raw: *anyopaque) {
    let acc: *NodesAcc = unsafe { @ptrCast(@alignCast(raw)) };
    acc.list.append(acc.allocator, ctx.node) catch return;
}

fn cloneRec(
    allocator: std.mem.Allocator,
    src: *Value,
    src_parents: *std.ArrayListUnmanaged(*Value),
    dst_nodes: *std.ArrayListUnmanaged(*Value),
): !*Value {
    for (i of 0..src_parents.items.len) {
        if (src_parents.items[i] == src) return dst_nodes.items[i];
    }
    if (!src.isContainer()) return try shallowCopy(allocator, src);
    const dst = if (src.tag == .Array) try Value.makeArray(allocator) else try Value.makeObject(allocator);
    try src_parents.append(allocator, src);
    try dst_nodes.append(allocator, dst);
    if (src.tag == .Array) {
        for (item of src.arr.items) {
            const c = try cloneRec(allocator, item, src_parents, dst_nodes);
            try dst.arr.append(allocator, c);
        }
    } else {
        for (e of src.obj.items) {
            const c = try cloneRec(allocator, e.value, src_parents, dst_nodes);
            try dst.setProp(allocator, e.key, c);
        }
    }
    * = src_parents.pop();
    * = dst_nodes.pop();
    return dst;
}

pub fn traverse(root: *Value): Traverse {
    return Traverse.init(root);
}
