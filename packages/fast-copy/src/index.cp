// Source: npm/fast-copy@4.3.4 (https://github.com/planttheidea/fast-copy, MIT) | Upstream LOC: 588 -> CP LOC: 564 (95.9%)
// Deep-copy utility for JSON and structured JS-like values with cycle caching, strict mode, and maxDepth.

const std = @import("std");
import { JsonValue, JsonTag, JsonField, JsonParser } from "cap:json";
import { bytesEq } from "cap:bin";

pub const DEFAULT_MAX_DEPTH: usize = 1000;

pub const CopyError = error{
    MaxDepthExceeded,
    OutOfMemory,
};

pub enum ValueKind {
    Null,
    Undefined,
    Bool,
    Number,
    String,
    Array,
    Object,
    Date,
    RegExp,
    ArrayBuffer,
    DataView,
    Blob,
    Map,
    Set,
    Opaque,
}

pub struct PropertyDescriptor {
    key: []const u8,
    value: *CopyValue,
    writable: bool = true,
    enumerable: bool = true,
    configurable: bool = true,
    is_symbol: bool = false,
}

pub struct MapEntry {
    key: *CopyValue,
    value: *CopyValue,
}

pub struct RegExpData {
    source: []const u8,
    flags: []const u8,
    last_index: usize = 0,
}

pub struct BufferData {
    bytes: []u8,
    resizable: bool = false,
    max_byte_length: usize = 0,
}

pub struct DataViewData {
    buffer: *CopyValue,
    byte_offset: usize = 0,
    byte_length: usize = 0,
}

pub struct BlobData {
    bytes: []u8,
    mime_type: []const u8 = "",
}

pub struct CopyValue {
    kind: ValueKind = .Null,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    str_val: []u8 = [],
    arr_val: []*CopyValue = [],
    props: []PropertyDescriptor = [],
    date_ms: i64 = 0,
    regexp_val: RegExpData = RegExpData { source: "", flags: "", last_index: 0 },
    buf_val: BufferData = BufferData { bytes: [], resizable: false, max_byte_length: 0 },
    view_val: DataViewData = DataViewData { buffer: undefined, byte_offset: 0, byte_length: 0 },
    blob_val: BlobData = BlobData { bytes: [], mime_type: "" },
    map_val: []MapEntry = [],
    set_val: []*CopyValue = [],
    opaque_id: usize = 0,

    pub static fn makeNull(alloc: std.mem.Allocator): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        node.* = CopyValue { kind: .Null };
        return node;
    }

    pub static fn makeUndefined(alloc: std.mem.Allocator): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        node.* = CopyValue { kind: .Undefined };
        return node;
    }

    pub static fn makeBool(alloc: std.mem.Allocator, b: bool): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        node.* = CopyValue { kind: .Bool, bool_val: b };
        return node;
    }

    pub static fn makeNumber(alloc: std.mem.Allocator, n: f64): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        node.* = CopyValue { kind: .Number, num_val: n };
        return node;
    }

    pub static fn makeString(alloc: std.mem.Allocator, s: []const u8): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        const dup = try unsafe { alloc.dupe(u8, s) };
        node.* = CopyValue { kind: .String, str_val: dup };
        return node;
    }

    pub static fn makeDate(alloc: std.mem.Allocator, ms: i64): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        node.* = CopyValue { kind: .Date, date_ms: ms };
        return node;
    }

    pub static fn makeRegExp(alloc: std.mem.Allocator, source: []const u8, flags: []const u8, last_index: usize): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        const s_dup = try unsafe { alloc.dupe(u8, source) };
        errdefer { unsafe { alloc.free(s_dup); } }
        const f_dup = try unsafe { alloc.dupe(u8, flags) };
        node.* = CopyValue {
            kind: .RegExp,
            regexp_val: RegExpData { source: s_dup, flags: f_dup, last_index: last_index },
        };
        return node;
    }

    pub static fn makeArrayBuffer(alloc: std.mem.Allocator, bytes: []const u8, resizable: bool, max_len: usize): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        const dup = try unsafe { alloc.dupe(u8, bytes) };
        node.* = CopyValue {
            kind: .ArrayBuffer,
            buf_val: BufferData { bytes: dup, resizable: resizable, max_byte_length: max_len },
        };
        return node;
    }

    pub static fn makeDataView(alloc: std.mem.Allocator, buffer: *CopyValue, offset: usize, length: usize): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        node.* = CopyValue {
            kind: .DataView,
            view_val: DataViewData { buffer: buffer, byte_offset: offset, byte_length: length },
        };
        return node;
    }

    pub static fn makeBlob(alloc: std.mem.Allocator, bytes: []const u8, mime_type: []const u8): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        const b_dup = try unsafe { alloc.dupe(u8, bytes) };
        errdefer { unsafe { alloc.free(b_dup); } }
        const m_dup = try unsafe { alloc.dupe(u8, mime_type) };
        node.* = CopyValue {
            kind: .Blob,
            blob_val: BlobData { bytes: b_dup, mime_type: m_dup },
        };
        return node;
    }

    pub static fn makeOpaque(alloc: std.mem.Allocator, id: usize): !*CopyValue {
        let node = try unsafe { alloc.create(CopyValue) };
        node.* = CopyValue { kind: .Opaque, opaque_id: id };
        return node;
    }

    pub fn getProp(key: []const u8): (*CopyValue)? {
        for (i of 0.._.props.len) {
            if (bytesEq(_.props[i].key, key)) return _.props[i].value;
        }
        return null;
    }
}

pub struct CacheEntry {
    src_addr: usize,
    dst: *CopyValue,
}

pub struct CopyCache {
    entries: std.ArrayList(CacheEntry),

    pub static fn init(): CopyCache {
        return CopyCache { entries: std.ArrayList(CacheEntry).empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn get(src: *const CopyValue): (*CopyValue)? {
        const addr = unsafe { @intFromPtr(src) };
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].src_addr == addr) return _.entries.items[i].dst;
        }
        return null;
    }

    pub fn has(src: *const CopyValue): bool {
        return _.get(src) != null;
    }

    pub fn set(*_, alloc: std.mem.Allocator, src: *const CopyValue, dst: *CopyValue): !void {
        const addr = unsafe { @intFromPtr(src) };
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].src_addr == addr) {
                _.entries.items[i].dst = dst;
                return;
            }
        }
        try _.entries.append(alloc, CacheEntry { src_addr: addr, dst: dst });
    }
}

pub struct CopyOptions {
    strict: bool = false,
    max_depth: usize = DEFAULT_MAX_DEPTH,
}

struct CopyState {
    alloc: std.mem.Allocator,
    cache: CopyCache,
    depth: usize,
    max_depth: usize,
    strict: bool,
}

fn copyPropsList(
    src_props: []const PropertyDescriptor,
    state: *CopyState,
): CopyError![]PropertyDescriptor {
    if (src_props.len == 0) return [];
    let count: usize = 0;
    for (i of 0..src_props.len) {
        if (state.strict || src_props[i].enumerable) count += 1;
    }
    if (count == 0) return [];
    let out = unsafe { state.alloc.alloc(PropertyDescriptor, count) } catch return CopyError.OutOfMemory;
    let idx: usize = 0;
    for (i of 0..src_props.len) {
        const desc = src_props[i];
        if (!state.strict && !desc.enumerable) continue;
        const k_dup = unsafe { state.alloc.dupe(u8, desc.key) } catch return CopyError.OutOfMemory;
        const v_clone = try copyNode(desc.value, state);
        out[idx] = PropertyDescriptor {
            key: k_dup,
            value: v_clone,
            writable: if (state.strict) desc.writable else true,
            enumerable: if (state.strict) desc.enumerable else true,
            configurable: if (state.strict) desc.configurable else true,
            is_symbol: desc.is_symbol,
        };
        idx += 1;
    }
    return out;
}

fn copyArrayNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = unsafe { state.alloc.create(CopyValue) } catch return CopyError.OutOfMemory;
    clone.* = CopyValue { kind: .Array };
    state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;

    if (src.arr_val.len > 0) {
        let items = unsafe { state.alloc.alloc(*CopyValue, src.arr_val.len) } catch return CopyError.OutOfMemory;
        for (i of 0..src.arr_val.len) {
            items[i] = try copyNode(src.arr_val[i], state);
        }
        clone.arr_val = items;
    }
    if (state.strict && src.props.len > 0) {
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn copyObjectNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = unsafe { state.alloc.create(CopyValue) } catch return CopyError.OutOfMemory;
    clone.* = CopyValue { kind: .Object };
    state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;
    clone.props = try copyPropsList(src.props, state);
    return clone;
}

fn copyArrayBufferNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = CopyValue.makeArrayBuffer(
        state.alloc,
        src.buf_val.bytes,
        src.buf_val.resizable,
        src.buf_val.max_byte_length,
    ) catch return CopyError.OutOfMemory;
    state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;
    if (state.strict && src.props.len > 0) {
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn copyDataViewNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    const buf_clone = try copyNode(src.view_val.buffer, state);
    if (existing := state.cache.get(src)) {
        return existing;
    }
    let clone = CopyValue.makeDataView(
        state.alloc,
        buf_clone,
        src.view_val.byte_offset,
        src.view_val.byte_length,
    ) catch return CopyError.OutOfMemory;
    state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;
    if (state.strict && src.props.len > 0) {
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn copyBlobNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = CopyValue.makeBlob(
        state.alloc,
        src.blob_val.bytes,
        src.blob_val.mime_type,
    ) catch return CopyError.OutOfMemory;
    if (state.strict && src.props.len > 0) {
        state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn copyDateNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = CopyValue.makeDate(state.alloc, src.date_ms) catch return CopyError.OutOfMemory;
    if (state.strict && src.props.len > 0) {
        state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn copyRegExpNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = CopyValue.makeRegExp(
        state.alloc,
        src.regexp_val.source,
        src.regexp_val.flags,
        src.regexp_val.last_index,
    ) catch return CopyError.OutOfMemory;
    if (state.strict && src.props.len > 0) {
        state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn copyMapNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = unsafe { state.alloc.create(CopyValue) } catch return CopyError.OutOfMemory;
    clone.* = CopyValue { kind: .Map };
    state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;

    if (src.map_val.len > 0) {
        let entries = unsafe { state.alloc.alloc(MapEntry, src.map_val.len) } catch return CopyError.OutOfMemory;
        for (i of 0..src.map_val.len) {
            entries[i] = MapEntry {
                key: try copyNode(src.map_val[i].key, state),
                value: try copyNode(src.map_val[i].value, state),
            };
        }
        clone.map_val = entries;
    }
    if (state.strict && src.props.len > 0) {
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn copySetNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    let clone = unsafe { state.alloc.create(CopyValue) } catch return CopyError.OutOfMemory;
    clone.* = CopyValue { kind: .Set };
    state.cache.set(state.alloc, src, clone) catch return CopyError.OutOfMemory;

    if (src.set_val.len > 0) {
        let items = unsafe { state.alloc.alloc(*CopyValue, src.set_val.len) } catch return CopyError.OutOfMemory;
        for (i of 0..src.set_val.len) {
            items[i] = try copyNode(src.set_val[i], state);
        }
        clone.set_val = items;
    }
    if (state.strict && src.props.len > 0) {
        clone.props = try copyPropsList(src.props, state);
    }
    return clone;
}

fn isPrimitiveKind(k: ValueKind): bool {
    return k == .Null || k == .Undefined || k == .Bool || k == .Number || k == .String;
}

fn copyNode(src: *const CopyValue, state: *CopyState): CopyError!*CopyValue {
    if (isPrimitiveKind(src.kind)) {
        return switch (src.kind) {
            .Null => CopyValue.makeNull(state.alloc) catch return CopyError.OutOfMemory,
            .Undefined => CopyValue.makeUndefined(state.alloc) catch return CopyError.OutOfMemory,
            .Bool => CopyValue.makeBool(state.alloc, src.bool_val) catch return CopyError.OutOfMemory,
            .Number => CopyValue.makeNumber(state.alloc, src.num_val) catch return CopyError.OutOfMemory,
            .String => CopyValue.makeString(state.alloc, src.str_val) catch return CopyError.OutOfMemory,
            else => unreachable,
        };
    }
    if (cached := state.cache.get(src)) {
        return cached;
    }
    state.depth += 1;
    if (state.depth > state.max_depth) {
        state.depth -= 1;
        return CopyError.MaxDepthExceeded;
    }
    defer state.depth -= 1;

    return switch (src.kind) {
        .Array => try copyArrayNode(src, state),
        .Object => try copyObjectNode(src, state),
        .ArrayBuffer => try copyArrayBufferNode(src, state),
        .DataView => try copyDataViewNode(src, state),
        .Blob => try copyBlobNode(src, state),
        .Date => try copyDateNode(src, state),
        .RegExp => try copyRegExpNode(src, state),
        .Map => try copyMapNode(src, state),
        .Set => try copySetNode(src, state),
        .Opaque => CopyValue.makeOpaque(state.alloc, src.opaque_id) catch return CopyError.OutOfMemory,
        else => unreachable,
    };
}

pub struct Copier {
    options: CopyOptions,

    pub fn copyValue(alloc: std.mem.Allocator, value: *const CopyValue): CopyError!*CopyValue {
        let state = CopyState {
            alloc: alloc,
            cache: CopyCache.init(),
            depth: 0,
            max_depth: _.options.max_depth,
            strict: _.options.strict,
        };
        defer state.cache.deinit(alloc);
        return try copyNode(value, &state);
    }
}

pub fn createCopier(options: CopyOptions): Copier {
    return Copier { options: options };
}

pub fn copy(alloc: std.mem.Allocator, value: *const CopyValue): CopyError!*CopyValue {
    const c = createCopier(.{ strict: false, max_depth: DEFAULT_MAX_DEPTH });
    return try c.copyValue(alloc, value);
}

pub fn copyStrict(alloc: std.mem.Allocator, value: *const CopyValue): CopyError!*CopyValue {
    const c = createCopier(.{ strict: true, max_depth: DEFAULT_MAX_DEPTH });
    return try c.copyValue(alloc, value);
}

pub fn fromJsonValue(alloc: std.mem.Allocator, jv: *const JsonValue): !*CopyValue {
    switch (jv.tag) {
        .Null => return try CopyValue.makeNull(alloc),
        .Bool => return try CopyValue.makeBool(alloc, jv.bool_val),
        .Number => return try CopyValue.makeNumber(alloc, jv.num_val),
        .String => return try CopyValue.makeString(alloc, jv.str_val),
        .Array => {
            let node = try unsafe { alloc.create(CopyValue) };
            let items = try unsafe { alloc.alloc(*CopyValue, jv.arr_val.len) };
            for (i of 0..jv.arr_val.len) {
                items[i] = try fromJsonValue(alloc, &jv.arr_val[i]);
            }
            node.* = CopyValue { kind: .Array, arr_val: items };
            return node;
        },
        .Object => {
            let node = try unsafe { alloc.create(CopyValue) };
            let props = try unsafe { alloc.alloc(PropertyDescriptor, jv.obj_val.len) };
            for (i of 0..jv.obj_val.len) {
                const k_dup = try unsafe { alloc.dupe(u8, jv.obj_val[i].key) };
                const v_node = try fromJsonValue(alloc, &jv.obj_val[i].value);
                props[i] = PropertyDescriptor { key: k_dup, value: v_node };
            }
            node.* = CopyValue { kind: .Object, props: props };
            return node;
        },
    }
}

pub fn copyJsonValue(alloc: std.mem.Allocator, jv: *const JsonValue, opts: CopyOptions): !*CopyValue {
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const tmp = try fromJsonValue(arena.allocator(), jv);
    const c = createCopier(opts);
    return try c.copyValue(alloc, tmp);
}

pub fn copyJsonString(alloc: std.mem.Allocator, json_src: []const u8, opts: CopyOptions): !*CopyValue {
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    let parser = JsonParser.init(arena.allocator(), json_src);
    const parsed = try parser.parseValue();
    return try copyJsonValue(alloc, &parsed, opts);
}

fn hasVisited(visited: []const usize, addr: usize): bool {
    for (i of 0..visited.len) {
        if (visited[i] == addr) return true;
    }
    return false;
}

fn collectNodes(alloc: std.mem.Allocator, node: *CopyValue, visited: *std.ArrayList(usize), list: *std.ArrayList(*CopyValue)): !void {
    const addr = unsafe { @intFromPtr(node) };
    if (hasVisited(visited.items, addr)) return;
    try visited.append(alloc, addr);
    try list.append(alloc, node);

    for (i of 0..node.arr_val.len) try collectNodes(alloc, node.arr_val[i], visited, list);
    for (i of 0..node.props.len) try collectNodes(alloc, node.props[i].value, visited, list);
    for (i of 0..node.map_val.len) {
        try collectNodes(alloc, node.map_val[i].key, visited, list);
        try collectNodes(alloc, node.map_val[i].value, visited, list);
    }
    for (i of 0..node.set_val.len) try collectNodes(alloc, node.set_val[i], visited, list);
    if (node.kind == .DataView) {
        try collectNodes(alloc, node.view_val.buffer, visited, list);
    }
}

pub fn deinitCopyValue(alloc: std.mem.Allocator, root: *CopyValue) {
    let visited = std.ArrayList(usize).empty;
    defer visited.deinit(alloc);
    let nodes = std.ArrayList(*CopyValue).empty;
    defer nodes.deinit(alloc);
    collectNodes(alloc, root, &visited, &nodes) catch return;

    for (i of 0..nodes.items.len) {
        const n = nodes.items[i];
        if (n.str_val.len > 0) unsafe { alloc.free(n.str_val); }
        if (n.arr_val.len > 0) unsafe { alloc.free(n.arr_val); }
        if (n.props.len > 0) {
            for (p of 0..n.props.len) unsafe { alloc.free(n.props[p].key); }
            unsafe { alloc.free(n.props); }
        }
        if (n.kind == .RegExp) {
            if (n.regexp_val.source.len > 0) unsafe { alloc.free(n.regexp_val.source); }
            if (n.regexp_val.flags.len > 0) unsafe { alloc.free(n.regexp_val.flags); }
        }
        if (n.buf_val.bytes.len > 0) unsafe { alloc.free(n.buf_val.bytes); }
        if (n.kind == .Blob) {
            if (n.blob_val.bytes.len > 0) unsafe { alloc.free(n.blob_val.bytes); }
            if (n.blob_val.mime_type.len > 0) unsafe { alloc.free(n.blob_val.mime_type); }
        }
        if (n.map_val.len > 0) unsafe { alloc.free(n.map_val); }
        if (n.set_val.len > 0) unsafe { alloc.free(n.set_val); }
        unsafe { alloc.destroy(n); }
    }
}
