// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — blueprints/modules/a2ui_core.blueprint.md (a2ui.core.state.data_model)
// Pure Safe CP Strict-RAII RFC 6901 JSON Pointer, DataContext, and reactive DataModel store.

import std from "std";
import { OwnedStr, OwnedBytes, ManagedVec } from "cap:col";

pub const DATA_MODEL_MAX_DEPTH: usize = 64;

pub err DataModelError {
    OutOfMemory,
    InvalidPointer,
    ForbiddenKey,
    TraversePrimitive,
    NonNumericArraySegment,
    LeadingZeroArrayIndex,
    InvalidJson,
    MaxDepthExceeded,
}

pub enum JsonKind: u8 {
    Null = 0,
    Bool = 1,
    Int = 2,
    Float = 3,
    String = 4,
    Array = 5,
    Object = 6,
}

pub struct StrSpan {
    start: usize = 0;
    len: usize = 0;
}

/// Flat arena-pool JSON node (pure POD, zero nested heap pointers).
pub struct JsonNode {
    kind: JsonKind = .Null;
    bool_val: bool = false;
    int_val: i64 = 0;
    float_val: f64 = 0.0;
    str_start: usize = 0;
    str_len: usize = 0;
    key_start: usize = 0;
    key_len: usize = 0;
    first_child: i64 = -1;
    next_sibling: i64 = -1;
}

/// RAII list of dirty JSON Pointer paths returned by `DataModel.takeDirtyPaths()`.
pub struct DirtyPathList {
    buf: OwnedBytes;
    spans: ManagedVec<StrSpan>;

    static fn init(alloc: std.mem.Allocator): DirtyPathList {
        return DirtyPathList{
            buf: OwnedBytes.init(alloc),
            spans: ManagedVec<StrSpan>.init(alloc),
        };
    }

    fn count(): usize {
        return _.spans.length();
    }

    fn isEmpty(): bool {
        return _.spans.isEmpty();
    }

    fn get(idx: usize): string? {
        if (sp := _.spans.get(idx)) {
            const raw = _.buf.asSlice();
            if (sp.start + sp.len <= raw.len) {
                return raw[sp.start .. sp.start + sp.len];
            }
        }
        return null;
    }

    fn pushPath(*_, path: string): void ! DataModelError {
        const start = _.buf.length();
        _.buf.appendSlice(path) catch return DataModelError.OutOfMemory;
        _.spans.push(StrSpan{ start: start, len: path.len }) catch return DataModelError.OutOfMemory;
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.spans.deinit();
        _.buf.deinit();
    }
}

/// Checks whether a JSON Pointer segment is forbidden for prototype-pollution safety.
pub fn isForbiddenKey(seg: string): bool {
    return std.mem.eql(u8, seg, "__proto__") ||
        std.mem.eql(u8, seg, "constructor") ||
        std.mem.eql(u8, seg, "prototype");
}

/// RFC 6901 §4 strict array index check: "0" or [1-9][0-9]* (rejects leading zeros like "01").
pub fn isValidArrayIndexToken(token: string): bool {
    if (token.len == 0) return false;
    if (token.len == 1) {
        return token[0] >= '0' && token[0] <= '9';
    }
    if (token[0] < '1' || token[0] > '9') return false;
    let i: usize = 1;
    while (i < token.len) : (i += 1) {
        if (token[i] < '0' || token[i] > '9') return false;
    }
    return true;
}

/// Parses a strict RFC 6901 array index token into `usize`.
pub fn parseArrayIndex(token: string): usize? {
    if (!isValidArrayIndexToken(token)) return null;
    let val: usize = 0;
    let i: usize = 0;
    while (i < token.len) : (i += 1) {
        const d = (token[i] - '0') as usize;
        val = std.math.mul(usize, val, 10) catch return null;
        val = std.math.add(usize, val, d) catch return null;
    }
    return val;
}

fn hasLeadingZeroDigits(token: string): bool {
    if (token.len < 2 || token[0] != '0') return false;
    let i: usize = 1;
    while (i < token.len) : (i += 1) {
        if (token[i] < '0' || token[i] > '9') return false;
    }
    return true;
}

/// RFC 6901 escape: `~` -> `~0`, `/` -> `~1`.
pub fn escapePointerToken(alloc: std.mem.Allocator, token: string): OwnedStr ! DataModelError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < token.len) : (i += 1) {
        const ch = token[i];
        if (ch == '~') {
            out.appendSlice("~0") catch return DataModelError.OutOfMemory;
        } else if (ch == '/') {
            out.appendSlice("~1") catch return DataModelError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return DataModelError.OutOfMemory;
        }
    }
    return out;
}

/// RFC 6901 unescape (single-pass): `~1` -> `/`, `~0` -> `~`.
pub fn unescapePointerToken(alloc: std.mem.Allocator, token: string): OwnedStr ! DataModelError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < token.len) : (i += 1) {
        const ch = token[i];
        if (ch == '~') {
            if (i + 1 >= token.len) return DataModelError.InvalidPointer;
            const next = token[i + 1];
            if (next == '0') {
                out.appendByte('~') catch return DataModelError.OutOfMemory;
                i += 1;
            } else if (next == '1') {
                out.appendByte('/') catch return DataModelError.OutOfMemory;
                i += 1;
            } else {
                return DataModelError.InvalidPointer;
            }
        } else {
            out.appendByte(ch) catch return DataModelError.OutOfMemory;
        }
    }
    return out;
}

fn trimTrailingSlashes(p: string): string {
    if (p.len == 0) return "/";
    let end = p.len;
    while (end > 1 && p[end - 1] == '/') {
        end -= 1;
    }
    return p[0..end];
}

/// Resolves an absolute or relative A2UI JSON Pointer against `base`.
pub fn resolvePointer(alloc: std.mem.Allocator, base: string, rel: string): OwnedStr ! DataModelError {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    if (rel.len > 0 && rel[0] == '/') {
        out.appendSlice(rel) catch return DataModelError.OutOfMemory;
        return out;
    }

    const norm_base = trimTrailingSlashes(base);
    if (rel.len == 0 || std.mem.eql(u8, rel, ".")) {
        out.appendSlice(norm_base) catch return DataModelError.OutOfMemory;
        return out;
    }

    if (std.mem.eql(u8, norm_base, "/")) {
        out.appendByte('/') catch return DataModelError.OutOfMemory;
        out.appendSlice(rel) catch return DataModelError.OutOfMemory;
    } else {
        out.appendSlice(norm_base) catch return DataModelError.OutOfMemory;
        out.appendByte('/') catch return DataModelError.OutOfMemory;
        out.appendSlice(rel) catch return DataModelError.OutOfMemory;
    }
    return out;
}

/// Appends a JSON-escaped double-quoted string into `out`.
pub fn appendJsonEscapedString(out: *OwnedStr, s: string): void ! DataModelError {
    out.appendByte('"') catch return DataModelError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return DataModelError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return DataModelError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice("\\b") catch return DataModelError.OutOfMemory;
        } else if (c == 0x0c) {
            out.appendSlice("\\f") catch return DataModelError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return DataModelError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return DataModelError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return DataModelError.OutOfMemory;
        } else if (c < 0x20) {
            out.appendFmt("\\u{x:0>4}", .{c}) catch return DataModelError.OutOfMemory;
        } else {
            out.appendByte(c) catch return DataModelError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return DataModelError.OutOfMemory;
}

/// Scoped data context carrying base JSON Pointer and optional repeater item index.
pub struct DataContext {
    alloc: std.mem.Allocator;
    base_path: OwnedStr;
    item_index: i64? = null;

    static fn init(alloc: std.mem.Allocator, base_path: string): DataContext ! DataModelError {
        let bp = OwnedStr.init(alloc);
        errdefer bp.deinit();
        const norm = trimTrailingSlashes(base_path);
        bp.appendSlice(norm) catch return DataModelError.OutOfMemory;
        return DataContext{
            alloc: alloc,
            base_path: move bp,
            item_index: null,
        };
    }

    static fn initWithIndex(alloc: std.mem.Allocator, base_path: string, idx: i64): DataContext ! DataModelError {
        let bp = OwnedStr.init(alloc);
        errdefer bp.deinit();
        const norm = trimTrailingSlashes(base_path);
        bp.appendSlice(norm) catch return DataModelError.OutOfMemory;
        return DataContext{
            alloc: alloc,
            base_path: move bp,
            item_index: idx,
        };
    }

    fn path(): string {
        return _.base_path.asSlice();
    }

    fn index(): i64? {
        return _.item_index;
    }

    fn resolve(rel: string): OwnedStr ! DataModelError {
        return resolvePointer(_.alloc, _.base_path.asSlice(), rel);
    }

    fn nested(rel: string): DataContext ! DataModelError {
        let resolved = resolvePointer(_.alloc, _.base_path.asSlice(), rel)?;
        return DataContext{
            alloc: _.alloc,
            base_path: move resolved,
            item_index: _.item_index,
        };
    }

    fn nestedWithIndex(rel: string, idx: i64): DataContext ! DataModelError {
        let resolved = resolvePointer(_.alloc, _.base_path.asSlice(), rel)?;
        return DataContext{
            alloc: _.alloc,
            base_path: move resolved,
            item_index: idx,
        };
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.base_path.deinit();
    }
}

fn isJsonWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

fn skipWs(src: string, pos: *usize) {
    while (pos.* < src.len && isJsonWhitespace(src[pos.*])) {
        pos.* += 1;
    }
}

fn hexDigitValue(c: u8): u32? {
    if (c >= '0' && c <= '9') return (c - '0') as u32;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u32;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u32;
    return null;
}

fn appendUtf8Codepoint(out: *OwnedBytes, cp: u32): void ! DataModelError {
    if (cp <= 0x7F) {
        out.appendByte(cp as u8) catch return DataModelError.OutOfMemory;
    } else if (cp <= 0x7FF) {
        out.appendByte((0xC0 | (cp >> 6)) as u8) catch return DataModelError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return DataModelError.OutOfMemory;
    } else if (cp <= 0xFFFF) {
        out.appendByte((0xE0 | (cp >> 12)) as u8) catch return DataModelError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return DataModelError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return DataModelError.OutOfMemory;
    } else if (cp <= 0x10FFFF) {
        out.appendByte((0xF0 | (cp >> 18)) as u8) catch return DataModelError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 12) & 0x3F)) as u8) catch return DataModelError.OutOfMemory;
        out.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8) catch return DataModelError.OutOfMemory;
        out.appendByte((0x80 | (cp & 0x3F)) as u8) catch return DataModelError.OutOfMemory;
    } else {
        return DataModelError.InvalidJson;
    }
}

fn parseJsonStringIntoPool(src: string, pos: *usize, pool: *OwnedBytes): StrSpan ! DataModelError {
    if (pos.* >= src.len || src[pos.*] != '"') return DataModelError.InvalidJson;
    pos.* += 1;
    const start = pool.length();
    while (pos.* < src.len) {
        const c = src[pos.*];
        if (c == '"') {
            pos.* += 1;
            return StrSpan{ start: start, len: pool.length() - start };
        }
        if (c == '\\') {
            pos.* += 1;
            if (pos.* >= src.len) return DataModelError.InvalidJson;
            const esc = src[pos.*];
            pos.* += 1;
            if (esc == '"') {
                pool.appendByte('"') catch return DataModelError.OutOfMemory;
            } else if (esc == '\\') {
                pool.appendByte('\\') catch return DataModelError.OutOfMemory;
            } else if (esc == '/') {
                pool.appendByte('/') catch return DataModelError.OutOfMemory;
            } else if (esc == 'b') {
                pool.appendByte(0x08) catch return DataModelError.OutOfMemory;
            } else if (esc == 'f') {
                pool.appendByte(0x0c) catch return DataModelError.OutOfMemory;
            } else if (esc == 'n') {
                pool.appendByte('\n') catch return DataModelError.OutOfMemory;
            } else if (esc == 'r') {
                pool.appendByte('\r') catch return DataModelError.OutOfMemory;
            } else if (esc == 't') {
                pool.appendByte('\t') catch return DataModelError.OutOfMemory;
            } else if (esc == 'u') {
                if (pos.* + 4 > src.len) return DataModelError.InvalidJson;
                const d0 = hexDigitValue(src[pos.*]) orelse return DataModelError.InvalidJson;
                const d1 = hexDigitValue(src[pos.* + 1]) orelse return DataModelError.InvalidJson;
                const d2 = hexDigitValue(src[pos.* + 2]) orelse return DataModelError.InvalidJson;
                const d3 = hexDigitValue(src[pos.* + 3]) orelse return DataModelError.InvalidJson;
                pos.* += 4;
                let cp: u32 = (d0 << 12) | (d1 << 8) | (d2 << 4) | d3;
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    if (pos.* + 6 <= src.len && src[pos.*] == '\\' && src[pos.* + 1] == 'u') {
                        const l0 = hexDigitValue(src[pos.* + 2]) orelse return DataModelError.InvalidJson;
                        const l1 = hexDigitValue(src[pos.* + 3]) orelse return DataModelError.InvalidJson;
                        const l2 = hexDigitValue(src[pos.* + 4]) orelse return DataModelError.InvalidJson;
                        const l3 = hexDigitValue(src[pos.* + 5]) orelse return DataModelError.InvalidJson;
                        const low: u32 = (l0 << 12) | (l1 << 8) | (l2 << 4) | l3;
                        if (low >= 0xDC00 && low <= 0xDFFF) {
                            pos.* += 6;
                            cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                        }
                    }
                }
                appendUtf8Codepoint(pool, cp)?;
            } else {
                return DataModelError.InvalidJson;
            }
        } else if (c < 0x20) {
            return DataModelError.InvalidJson;
        } else {
            pool.appendByte(c) catch return DataModelError.OutOfMemory;
            pos.* += 1;
        }
    }
    return DataModelError.InvalidJson;
}

/// Pure Safe CP Strict-RAII JSON DataModel with RFC 6901 pointer store & dirty tracking.
pub struct DataModel {
    alloc: std.mem.Allocator;
    nodes: ManagedVec<JsonNode>;
    str_pool: OwnedBytes;
    dirty_buf: OwnedBytes;
    dirty_spans: ManagedVec<StrSpan>;

    static fn init(alloc: std.mem.Allocator): DataModel ! DataModelError {
        let dm = DataModel{
            alloc: alloc,
            nodes: ManagedVec<JsonNode>.init(alloc),
            str_pool: OwnedBytes.init(alloc),
            dirty_buf: OwnedBytes.init(alloc),
            dirty_spans: ManagedVec<StrSpan>.init(alloc),
        };
        errdefer dm.deinit();
        dm.nodes.push(JsonNode{ kind: .Object }) catch return DataModelError.OutOfMemory;
        return dm;
    }

    static fn fromJson(alloc: std.mem.Allocator, json_str: string): DataModel ! DataModelError {
        let dm = DataModel.init(alloc)?;
        errdefer dm.deinit();
        dm.updateFromJson("/", json_str)?;
        let discarded = dm.takeDirtyPaths()?;
        discarded.deinit();
        return dm;
    }

    fn allocNode(*_, node: JsonNode): usize ! DataModelError {
        const idx = _.nodes.length();
        _.nodes.push(node) catch return DataModelError.OutOfMemory;
        return idx;
    }

    fn internStr(*_, s: string): StrSpan ! DataModelError {
        const start = _.str_pool.length();
        _.str_pool.appendSlice(s) catch return DataModelError.OutOfMemory;
        return StrSpan{ start: start, len: s.len };
    }

    fn slicePool(start: usize, len: usize): string {
        const raw = _.str_pool.asSlice();
        if (start + len > raw.len) return "";
        return raw[start .. start + len];
    }

    fn recordDirty(*_, path: string): void ! DataModelError {
        const norm = trimTrailingSlashes(path);
        const raw = _.dirty_buf.asSlice();
        let i: usize = 0;
        while (i < _.dirty_spans.length()) : (i += 1) {
            if (sp := _.dirty_spans.get(i)) {
                if (sp.start + sp.len <= raw.len && std.mem.eql(u8, raw[sp.start .. sp.start + sp.len], norm)) {
                    return;
                }
            }
        }
        const start = _.dirty_buf.length();
        _.dirty_buf.appendSlice(norm) catch return DataModelError.OutOfMemory;
        _.dirty_spans.push(StrSpan{ start: start, len: norm.len }) catch return DataModelError.OutOfMemory;
    }

    fn dirtyCount(): usize {
        return _.dirty_spans.length();
    }

    fn takeDirtyPaths(*_): DirtyPathList ! DataModelError {
        let out = DirtyPathList.init(_.alloc);
        errdefer out.deinit();
        const raw = _.dirty_buf.asSlice();
        let i: usize = 0;
        while (i < _.dirty_spans.length()) : (i += 1) {
            if (sp := _.dirty_spans.get(i)) {
                if (sp.start + sp.len <= raw.len) {
                    out.pushPath(raw[sp.start .. sp.start + sp.len])?;
                }
            }
        }
        _.dirty_buf.clear();
        _.dirty_spans.clear();
        return out;
    }

    fn appendChildNode(*_, parent_idx: usize, child_idx: usize) {
        if (parent := _.nodes.atMut(parent_idx)) {
            if (parent.first_child < 0) {
                parent.first_child = child_idx as i64;
                return;
            }
            let cur = parent.first_child as usize;
            while (true) {
                if (cn := _.nodes.atMut(cur)) {
                    if (cn.next_sibling < 0) {
                        cn.next_sibling = child_idx as i64;
                        return;
                    }
                    cur = cn.next_sibling as usize;
                } else {
                    return;
                }
            }
        }
    }

    fn parseJsonIntoPool(*_, src: string, pos: *usize, depth: usize): usize ! DataModelError {
        if (depth > DATA_MODEL_MAX_DEPTH) return DataModelError.MaxDepthExceeded;
        skipWs(src, pos);
        if (pos.* >= src.len) return DataModelError.InvalidJson;
        const c = src[pos.*];
        if (c == 'n') {
            if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "null")) {
                pos.* += 4;
                return _.allocNode(JsonNode{ kind: .Null });
            }
            return DataModelError.InvalidJson;
        }
        if (c == 't') {
            if (pos.* + 4 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 4], "true")) {
                pos.* += 4;
                return _.allocNode(JsonNode{ kind: .Bool, bool_val: true });
            }
            return DataModelError.InvalidJson;
        }
        if (c == 'f') {
            if (pos.* + 5 <= src.len && std.mem.eql(u8, src[pos.* .. pos.* + 5], "false")) {
                pos.* += 5;
                return _.allocNode(JsonNode{ kind: .Bool, bool_val: false });
            }
            return DataModelError.InvalidJson;
        }
        if (c == '"') {
            const sp = parseJsonStringIntoPool(src, pos, *_.str_pool)?;
            return _.allocNode(JsonNode{
                kind: .String,
                str_start: sp.start,
                str_len: sp.len,
            });
        }
        if (c == '[') {
            pos.* += 1;
            const arr_idx = _.allocNode(JsonNode{ kind: .Array })?;
            skipWs(src, pos);
            if (pos.* < src.len && src[pos.*] == ']') {
                pos.* += 1;
                return arr_idx;
            }
            while (true) {
                const elem_idx = _.parseJsonIntoPool(src, pos, depth + 1)?;
                _.appendChildNode(arr_idx, elem_idx);
                skipWs(src, pos);
                if (pos.* >= src.len) return DataModelError.InvalidJson;
                if (src[pos.*] == ',') {
                    pos.* += 1;
                    continue;
                }
                if (src[pos.*] == ']') {
                    pos.* += 1;
                    return arr_idx;
                }
                return DataModelError.InvalidJson;
            }
        }
        if (c == '{') {
            pos.* += 1;
            const obj_idx = _.allocNode(JsonNode{ kind: .Object })?;
            skipWs(src, pos);
            if (pos.* < src.len && src[pos.*] == '}') {
                pos.* += 1;
                return obj_idx;
            }
            while (true) {
                skipWs(src, pos);
                const ksp = parseJsonStringIntoPool(src, pos, *_.str_pool)?;
                skipWs(src, pos);
                if (pos.* >= src.len || src[pos.*] != ':') return DataModelError.InvalidJson;
                pos.* += 1;
                const val_idx = _.parseJsonIntoPool(src, pos, depth + 1)?;
                const key_slice = _.slicePool(ksp.start, ksp.len);
                _.setObjectChildExistingOrAppend(obj_idx, key_slice, ksp, val_idx);
                skipWs(src, pos);
                if (pos.* >= src.len) return DataModelError.InvalidJson;
                if (src[pos.*] == ',') {
                    pos.* += 1;
                    continue;
                }
                if (src[pos.*] == '}') {
                    pos.* += 1;
                    return obj_idx;
                }
                return DataModelError.InvalidJson;
            }
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            const start = pos.*;
            let is_float = false;
            if (src[pos.*] == '-') pos.* += 1;
            if (pos.* >= src.len) return DataModelError.InvalidJson;
            if (src[pos.*] == '0') {
                pos.* += 1;
            } else if (src[pos.*] >= '1' && src[pos.*] <= '9') {
                while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                    pos.* += 1;
                }
            } else {
                return DataModelError.InvalidJson;
            }
            if (pos.* < src.len && src[pos.*] == '.') {
                is_float = true;
                pos.* += 1;
                if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') return DataModelError.InvalidJson;
                while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                    pos.* += 1;
                }
            }
            if (pos.* < src.len && (src[pos.*] == 'e' || src[pos.*] == 'E')) {
                is_float = true;
                pos.* += 1;
                if (pos.* < src.len && (src[pos.*] == '+' || src[pos.*] == '-')) pos.* += 1;
                if (pos.* >= src.len || src[pos.*] < '0' || src[pos.*] > '9') return DataModelError.InvalidJson;
                while (pos.* < src.len && src[pos.*] >= '0' && src[pos.*] <= '9') {
                    pos.* += 1;
                }
            }
            const num_slice = src[start..pos.*];
            if (!is_float) {
                if (iv := std.fmt.parseInt(i64, num_slice, 10) catch null) {
                    return _.allocNode(JsonNode{ kind: .Int, int_val: iv });
                }
            }
            const fv = std.fmt.parseFloat(f64, num_slice) catch return DataModelError.InvalidJson;
            return _.allocNode(JsonNode{ kind: .Float, float_val: fv });
        }
        return DataModelError.InvalidJson;
    }

    fn setObjectChildExistingOrAppend(*_, obj_idx: usize, key: string, ksp: StrSpan, val_idx: usize) {
        if (val_node := _.nodes.atMut(val_idx)) {
            val_node.key_start = ksp.start;
            val_node.key_len = ksp.len;
            val_node.next_sibling = -1;
        }
        if (obj := _.nodes.atMut(obj_idx)) {
            if (obj.first_child < 0) {
                obj.first_child = val_idx as i64;
                return;
            }
            let prev: i64 = -1;
            let cur = obj.first_child;
            while (cur >= 0) {
                const cur_u = cur as usize;
                if (cn := _.nodes.get(cur_u)) {
                    const ck = _.slicePool(cn.key_start, cn.key_len);
                    if (std.mem.eql(u8, ck, key)) {
                        if (vn := _.nodes.atMut(val_idx)) {
                            vn.next_sibling = cn.next_sibling;
                        }
                        if (prev < 0) {
                            if (obj2 := _.nodes.atMut(obj_idx)) {
                                obj2.first_child = val_idx as i64;
                            }
                        } else {
                            if (pn := _.nodes.atMut(prev as usize)) {
                                pn.next_sibling = val_idx as i64;
                            }
                        }
                        return;
                    }
                    prev = cur;
                    cur = cn.next_sibling;
                } else {
                    break;
                }
            }
            if (prev >= 0) {
                if (pn := _.nodes.atMut(prev as usize)) {
                    pn.next_sibling = val_idx as i64;
                }
            }
        }
    }

    fn findObjectChild(obj_idx: usize, key: string): usize? {
        if (obj := _.nodes.get(obj_idx)) {
            if (obj.kind != .Object) return null;
            let cur = obj.first_child;
            while (cur >= 0) {
                const cur_u = cur as usize;
                if (cn := _.nodes.get(cur_u)) {
                    if (std.mem.eql(u8, _.slicePool(cn.key_start, cn.key_len), key)) {
                        return cur_u;
                    }
                    cur = cn.next_sibling;
                } else {
                    break;
                }
            }
        }
        return null;
    }

    fn findArrayChild(arr_idx: usize, target_index: usize): usize? {
        if (arr := _.nodes.get(arr_idx)) {
            if (arr.kind != .Array) return null;
            let cur = arr.first_child;
            let idx: usize = 0;
            while (cur >= 0) {
                const cur_u = cur as usize;
                if (idx == target_index) return cur_u;
                if (cn := _.nodes.get(cur_u)) {
                    cur = cn.next_sibling;
                    idx += 1;
                } else {
                    break;
                }
            }
        }
        return null;
    }

    fn arrayLength(arr_idx: usize): usize {
        let count: usize = 0;
        if (arr := _.nodes.get(arr_idx)) {
            if (arr.kind != .Array) return 0;
            let cur = arr.first_child;
            while (cur >= 0) {
                count += 1;
                if (cn := _.nodes.get(cur as usize)) {
                    cur = cn.next_sibling;
                } else {
                    break;
                }
            }
        }
        return count;
    }

    fn resolveNodeIndex(path: string): usize? {
        if (path.len == 0 || std.mem.eql(u8, path, "/")) return 0;
        if (path[0] != '/') return null;

        let cur_idx: usize = 0;
        let pos: usize = 1;
        while (pos <= path.len) {
            let next_slash = pos;
            while (next_slash < path.len && path[next_slash] != '/') {
                next_slash += 1;
            }
            const raw_seg = path[pos..next_slash];
            let seg_owned = unescapePointerToken(_.alloc, raw_seg) catch return null;
            defer seg_owned.deinit();
            const seg = seg_owned.asSlice();

            if (node := _.nodes.get(cur_idx)) {
                if (node.kind == .Object) {
                    if (child := _.findObjectChild(cur_idx, seg)) {
                        cur_idx = child;
                    } else {
                        return null;
                    }
                } else if (node.kind == .Array) {
                    if (aidx := parseArrayIndex(seg)) {
                        if (child := _.findArrayChild(cur_idx, aidx)) {
                            cur_idx = child;
                        } else {
                            return null;
                        }
                    } else {
                        return null;
                    }
                } else {
                    return null;
                }
            } else {
                return null;
            }

            if (next_slash >= path.len) break;
            pos = next_slash + 1;
        }
        return cur_idx;
    }

    fn writeNodeJson(node_idx: usize, out: *OwnedStr, depth: usize): void ! DataModelError {
        if (depth > DATA_MODEL_MAX_DEPTH) return DataModelError.MaxDepthExceeded;
        const node = _.nodes.get(node_idx) orelse {
            out.appendSlice("null") catch return DataModelError.OutOfMemory;
            return;
        };
        switch (node.kind) {
            .Null => {
                out.appendSlice("null") catch return DataModelError.OutOfMemory;
            },
            .Bool => {
                out.appendSlice(if (node.bool_val) "true" else "false") catch return DataModelError.OutOfMemory;
            },
            .Int => {
                out.appendFmt("{d}", .{node.int_val}) catch return DataModelError.OutOfMemory;
            },
            .Float => {
                out.appendFmt("{d}", .{node.float_val}) catch return DataModelError.OutOfMemory;
            },
            .String => {
                appendJsonEscapedString(out, _.slicePool(node.str_start, node.str_len))?;
            },
            .Array => {
                out.appendByte('[') catch return DataModelError.OutOfMemory;
                let cur = node.first_child;
                let first = true;
                while (cur >= 0) {
                    if (!first) {
                        out.appendByte(',') catch return DataModelError.OutOfMemory;
                    }
                    first = false;
                    _.writeNodeJson(cur as usize, out, depth + 1)?;
                    if (cn := _.nodes.get(cur as usize)) {
                        cur = cn.next_sibling;
                    } else {
                        break;
                    }
                }
                out.appendByte(']') catch return DataModelError.OutOfMemory;
            },
            .Object => {
                out.appendByte('{') catch return DataModelError.OutOfMemory;
                let cur = node.first_child;
                let first = true;
                while (cur >= 0) {
                    if (!first) {
                        out.appendByte(',') catch return DataModelError.OutOfMemory;
                    }
                    first = false;
                    if (cn := _.nodes.get(cur as usize)) {
                        appendJsonEscapedString(out, _.slicePool(cn.key_start, cn.key_len))?;
                        out.appendByte(':') catch return DataModelError.OutOfMemory;
                        _.writeNodeJson(cur as usize, out, depth + 1)?;
                        cur = cn.next_sibling;
                    } else {
                        break;
                    }
                }
                out.appendByte('}') catch return DataModelError.OutOfMemory;
            },
        }
    }

    /// Returns the JSON representation of the value at `path`, or `null` if absent.
    fn get(path: string): OwnedStr?!DataModelError {
        if (idx := _.resolveNodeIndex(path)) {
            let out = OwnedStr.init(_.alloc);
            errdefer out.deinit();
            _.writeNodeJson(idx, *out, 0)?;
            return out;
        }
        return null;
    }

    fn exists(path: string): bool {
        return _.resolveNodeIndex(path) != null;
    }

    fn getNodeKind(path: string): JsonKind? {
        if (idx := _.resolveNodeIndex(path)) {
            if (n := _.nodes.get(idx)) return n.kind;
        }
        return null;
    }

    fn getArrayLen(path: string): usize? {
        if (idx := _.resolveNodeIndex(path)) {
            if (n := _.nodes.get(idx)) {
                if (n.kind == .Array) return _.arrayLength(idx);
            }
        }
        return null;
    }

    fn parsePointerSegments(path: string): DirtyPathList ! DataModelError {
        let segs = DirtyPathList.init(_.alloc);
        errdefer segs.deinit();
        if (path.len == 0 || std.mem.eql(u8, path, "/")) return segs;
        if (path[0] != '/') return DataModelError.InvalidPointer;

        let pos: usize = 1;
        while (pos <= path.len) {
            let next_slash = pos;
            while (next_slash < path.len && path[next_slash] != '/') {
                next_slash += 1;
            }
            const raw_seg = path[pos..next_slash];
            let unescaped = unescapePointerToken(_.alloc, raw_seg)?;
            defer unescaped.deinit();
            if (isForbiddenKey(unescaped.asSlice())) return DataModelError.ForbiddenKey;
            segs.pushPath(unescaped.asSlice())?;
            if (next_slash >= path.len) break;
            pos = next_slash + 1;
        }
        return segs;
    }

    fn setArrayChildAt(*_, arr_idx: usize, target_index: usize, val_idx: usize): void ! DataModelError {
        const cur_len = _.arrayLength(arr_idx);
        let pad = cur_len;
        while (pad < target_index) : (pad += 1) {
            const null_idx = _.allocNode(JsonNode{ kind: .Null })?;
            _.appendChildNode(arr_idx, null_idx);
        }
        if (target_index >= cur_len) {
            _.appendChildNode(arr_idx, val_idx);
            return;
        }
        if (arr := _.nodes.atMut(arr_idx)) {
            let prev: i64 = -1;
            let cur = arr.first_child;
            let idx: usize = 0;
            while (cur >= 0) {
                if (idx == target_index) {
                    if (cn := _.nodes.get(cur as usize)) {
                        if (vn := _.nodes.atMut(val_idx)) {
                            vn.next_sibling = cn.next_sibling;
                        }
                    }
                    if (prev < 0) {
                        if (arr2 := _.nodes.atMut(arr_idx)) {
                            arr2.first_child = val_idx as i64;
                        }
                    } else {
                        if (pn := _.nodes.atMut(prev as usize)) {
                            pn.next_sibling = val_idx as i64;
                        }
                    }
                    return;
                }
                prev = cur;
                if (cn := _.nodes.get(cur as usize)) {
                    cur = cn.next_sibling;
                } else {
                    break;
                }
                idx += 1;
            }
        }
    }

    fn removeObjectChild(*_, obj_idx: usize, key: string): bool {
        if (obj := _.nodes.get(obj_idx)) {
            if (obj.kind != .Object) return false;
            let prev: i64 = -1;
            let cur = obj.first_child;
            while (cur >= 0) {
                const cur_u = cur as usize;
                if (cn := _.nodes.get(cur_u)) {
                    if (std.mem.eql(u8, _.slicePool(cn.key_start, cn.key_len), key)) {
                        if (prev < 0) {
                            if (obj_m := _.nodes.atMut(obj_idx)) {
                                obj_m.first_child = cn.next_sibling;
                            }
                        } else {
                            if (prev_m := _.nodes.atMut(prev as usize)) {
                                prev_m.next_sibling = cn.next_sibling;
                            }
                        }
                        return true;
                    }
                    prev = cur;
                    cur = cn.next_sibling;
                } else {
                    break;
                }
            }
        }
        return false;
    }

    /// Resets the DataModel to an empty root object `{}`.
    fn clear(*_): void ! DataModelError {
        _.nodes.clear();
        _.str_pool.clear();
        _.nodes.push(JsonNode{ kind: .Object }) catch return DataModelError.OutOfMemory;
        _.recordDirty("/")?;
    }

    /// Deletes a path (v1.0 `value: null` semantics):
    /// - `/` resets root to `{}`
    /// - Object key is removed while preserving siblings
    /// - Array element is replaced with `null` while preserving array length
    /// - Absent path is a no-op (does not auto-vivify parents)
    fn deletePath(*_, path: string): void ! DataModelError {
        if (path.len == 0 || std.mem.eql(u8, path, "/")) {
            _.clear()?;
            return;
        }
        let segs = _.parsePointerSegments(path)?;
        defer segs.deinit();
        if (segs.count() == 0) {
            _.clear()?;
            return;
        }
        // Check if path actually resolves; absent leaf is a no-op.
        if (_.resolveNodeIndex(path) == null) return;

        let cur_idx: usize = 0;
        let i: usize = 0;
        while (i + 1 < segs.count()) : (i += 1) {
            const seg = segs.get(i) orelse return;
            if (node := _.nodes.get(cur_idx)) {
                if (node.kind == .Object) {
                    cur_idx = _.findObjectChild(cur_idx, seg) orelse return;
                } else if (node.kind == .Array) {
                    const aidx = parseArrayIndex(seg) orelse return;
                    cur_idx = _.findArrayChild(cur_idx, aidx) orelse return;
                } else {
                    return;
                }
            } else {
                return;
            }
        }
        const leaf = segs.get(segs.count() - 1) orelse return;
        if (parent := _.nodes.get(cur_idx)) {
            if (parent.kind == .Object) {
                if (_.removeObjectChild(cur_idx, leaf)) {
                    _.recordDirty(path)?;
                }
            } else if (parent.kind == .Array) {
                if (aidx := parseArrayIndex(leaf)) {
                    const null_idx = _.allocNode(JsonNode{ kind: .Null })?;
                    _.setArrayChildAt(cur_idx, aidx, null_idx)?;
                    _.recordDirty(path)?;
                }
            }
        }
    }

    /// Sets `json_val` at RFC 6901 `path`, auto-vivifying missing intermediate containers.
    fn set(*_, path: string, json_val: string): void ! DataModelError {
        let pos: usize = 0;
        skipWs(json_val, *pos);
        const val_idx = _.parseJsonIntoPool(json_val, *pos, 0)?;
        skipWs(json_val, *pos);
        if (pos != json_val.len) return DataModelError.InvalidJson;

        const val_kind = (_.nodes.get(val_idx) orelse return DataModelError.InvalidJson).kind;

        if (path.len == 0 || std.mem.eql(u8, path, "/")) {
            if (val_kind == .Null) {
                _.clear()?;
                return;
            }
            if (val_node := _.nodes.get(val_idx)) {
                if (root_m := _.nodes.atMut(0)) {
                    root_m.* = val_node;
                    root_m.key_start = 0;
                    root_m.key_len = 0;
                    root_m.next_sibling = -1;
                }
            }
            _.recordDirty("/")?;
            return;
        }

        let segs = _.parsePointerSegments(path)?;
        defer segs.deinit();

        // v1.0 rule: null write deletes existing value or is a no-op if absent.
        if (val_kind == .Null) {
            _.deletePath(path)?;
            return;
        }

        let cur_idx: usize = 0;
        let i: usize = 0;
        while (i + 1 < segs.count()) : (i += 1) {
            const seg = segs.get(i) orelse return DataModelError.InvalidPointer;
            const next_seg = segs.get(i + 1) orelse return DataModelError.InvalidPointer;
            const cur_node = _.nodes.get(cur_idx) orelse return DataModelError.InvalidPointer;

            if (cur_node.kind == .Object) {
                if (existing := _.findObjectChild(cur_idx, seg)) {
                    const en = _.nodes.get(existing) orelse return DataModelError.InvalidPointer;
                    if (en.kind != .Object && en.kind != .Array) {
                        return DataModelError.TraversePrimitive;
                    }
                    cur_idx = existing;
                } else {
                    const child_kind: JsonKind = if (isValidArrayIndexToken(next_seg)) .Array else .Object;
                    const new_idx = _.allocNode(JsonNode{ kind: child_kind })?;
                    const ksp = _.internStr(seg)?;
                    _.setObjectChildExistingOrAppend(cur_idx, seg, ksp, new_idx);
                    cur_idx = new_idx;
                }
            } else if (cur_node.kind == .Array) {
                if (hasLeadingZeroDigits(seg)) return DataModelError.LeadingZeroArrayIndex;
                const aidx = parseArrayIndex(seg) orelse return DataModelError.NonNumericArraySegment;
                if (existing := _.findArrayChild(cur_idx, aidx)) {
                    const en = _.nodes.get(existing) orelse return DataModelError.InvalidPointer;
                    if (en.kind != .Object && en.kind != .Array) {
                        return DataModelError.TraversePrimitive;
                    }
                    cur_idx = existing;
                } else {
                    const child_kind: JsonKind = if (isValidArrayIndexToken(next_seg)) .Array else .Object;
                    const new_idx = _.allocNode(JsonNode{ kind: child_kind })?;
                    _.setArrayChildAt(cur_idx, aidx, new_idx)?;
                    cur_idx = new_idx;
                }
            } else {
                return DataModelError.TraversePrimitive;
            }
        }

        const leaf = segs.get(segs.count() - 1) orelse return DataModelError.InvalidPointer;
        const parent = _.nodes.get(cur_idx) orelse return DataModelError.InvalidPointer;
        if (parent.kind == .Object) {
            const ksp = _.internStr(leaf)?;
            _.setObjectChildExistingOrAppend(cur_idx, leaf, ksp, val_idx);
            _.recordDirty(path)?;
        } else if (parent.kind == .Array) {
            if (hasLeadingZeroDigits(leaf)) return DataModelError.LeadingZeroArrayIndex;
            const aidx = parseArrayIndex(leaf) orelse return DataModelError.NonNumericArraySegment;
            _.setArrayChildAt(cur_idx, aidx, val_idx)?;
            _.recordDirty(path)?;
        } else {
            return DataModelError.TraversePrimitive;
        }
    }

    /// Updates the data model from a JSON payload at `path`.
    /// When `path` is `/` or empty and `json_val` is a JSON object, merges each top-level key.
    fn updateFromJson(*_, path: string, json_val: string): void ! DataModelError {
        if (path.len == 0 || std.mem.eql(u8, path, "/")) {
            let pos: usize = 0;
            skipWs(json_val, *pos);
            if (pos < json_val.len && json_val[pos] == '{') {
                const obj_idx = _.parseJsonIntoPool(json_val, *pos, 0)?;
                skipWs(json_val, *pos);
                if (pos != json_val.len) return DataModelError.InvalidJson;

                if (root := _.nodes.get(0)) {
                    if (root.kind != .Object) {
                        if (rm := _.nodes.atMut(0)) {
                            rm.* = JsonNode{ kind: .Object };
                        }
                    }
                }
                if (obj := _.nodes.get(obj_idx)) {
                    let cur = obj.first_child;
                    while (cur >= 0) {
                        const cur_u = cur as usize;
                        const cn = _.nodes.get(cur_u) orelse break;
                        const next_sib = cn.next_sibling;
                        const key = _.slicePool(cn.key_start, cn.key_len);
                        if (isForbiddenKey(key)) return DataModelError.ForbiddenKey;

                        let key_escaped = escapePointerToken(_.alloc, key)?;
                        defer key_escaped.deinit();
                        let full_path = OwnedStr.init(_.alloc);
                        defer full_path.deinit();
                        full_path.appendByte('/') catch return DataModelError.OutOfMemory;
                        full_path.appendSlice(key_escaped.asSlice()) catch return DataModelError.OutOfMemory;

                        if (cn.kind == .Null) {
                            _.deletePath(full_path.asSlice())?;
                        } else {
                            const ksp = StrSpan{ start: cn.key_start, len: cn.key_len };
                            _.setObjectChildExistingOrAppend(0, key, ksp, cur_u);
                            _.recordDirty(full_path.asSlice())?;
                        }
                        cur = next_sib;
                    }
                }
                return;
            }
        }
        _.set(path, json_val)?;
    }

    /// Serializes the entire DataModel document to JSON.
    fn toJson(): OwnedStr ! DataModelError {
        let out = OwnedStr.init(_.alloc);
        errdefer out.deinit();
        _.writeNodeJson(0, *out, 0)?;
        return out;
    }

    fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.dirty_spans.deinit();
        _.dirty_buf.deinit();
        _.str_pool.deinit();
        _.nodes.deinit();
    }
}
