// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/dispatchers/dispatcher.ts | Synced: 2026-12-01
// ============================================================================
// lib/rpc/dispatcher.cp — Stateful Object-Handle RPC Channel & GUID Registry
// Pure CP zero-dependency foundation for stateful remote object handles:
//   - DispatcherError & ObjectHandleMeta
//   - GuidObjectRegistry: parent-child cascading lifecycle registry (RAII, zero-leak)
//   - ChannelMessageKind & ChannelFrame: Playwright / JSON-RPC style wire messages
//   - ChannelWireCodec: 16-lane SIMD zero-alloc field extraction & low-alloc frame codec
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

type DispatcherVec16 = @Vector(16, u8);

// ============================================================================
// Error Set & Handle Metadata
// ============================================================================

pub err DispatcherError {
    OutOfMemory,
    ObjectNotFound,
    DuplicateGuid,
    BufferTooSmall,
    ProtocolError,
}

pub struct ObjectHandleMeta {
    pub guid: []const u8 = "",
    pub type_name: []const u8 = "",
    pub parent_guid: []const u8 = "",
    pub disposed: bool = false,
}

pub enum ChannelMessageKind {
    Command,
    Response,
    Event,
    Create,
    Dispose,
}

pub struct ChannelFrame {
    pub kind: ChannelMessageKind = ChannelMessageKind.Command,
    pub id_raw: []const u8 = "",
    pub guid: []const u8 = "",
    pub method: []const u8 = "",
    pub event: []const u8 = "",
    pub type_name: []const u8 = "",
    pub params_json: []const u8 = "{}",
    pub result_json: []const u8 = "",
    pub error_json: []const u8 = "",
}

// ============================================================================
// GuidObjectRegistry — Generic GUID Object Lifecycle & Cascading Tree
// ============================================================================

struct RegistryNode {
    meta: ObjectHandleMeta = ObjectHandleMeta{},
    child_guids: ManagedVec<[]const u8> = undefined,

    static fn init(alloc: std.mem.Allocator, guid: []const u8, type_name: []const u8, parent_guid: []const u8): RegistryNode {
        return RegistryNode{
            meta: ObjectHandleMeta{
                guid: guid,
                type_name: type_name,
                parent_guid: parent_guid,
                disposed: false,
            },
            child_guids: ManagedVec<[]const u8>.init(alloc),
        };
    }

    fn deinit(*_) {
        _.child_guids.deinit();
        _.meta.disposed = true;
    }
}

fn removeRegistryChildGuid(parent: *RegistryNode, target_guid: []const u8) {
    let i: usize = parent.child_guids.items.len;
    while (i > 0) {
        i -= 1;
        if (std.mem.eql(u8, parent.child_guids.items[i], target_guid)) {
            * = parent.child_guids.orderedRemove(i);
            return;
        }
    }
}

pub struct GuidObjectRegistry {
    allocator: std.mem.Allocator = undefined,
    nodes: ManagedVec<*RegistryNode> = undefined,
    owned_strings: ManagedVec<[]u8> = undefined,
    next_seq: u64 = 1,
    disposed_total: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): GuidObjectRegistry {
        return GuidObjectRegistry{
            allocator: alloc,
            nodes: ManagedVec<*RegistryNode>.init(alloc),
            owned_strings: ManagedVec<[]u8>.init(alloc),
            next_seq: 1,
            disposed_total: 0,
        };
    }

    pub fn deinit(*_) {
        for (node of _.nodes.items) {
            node.deinit();
            unsafe { _.allocator.destroy(node); }
        }
        _.nodes.deinit();

        unsafe {
            for (s of _.owned_strings.items) {
                _.allocator.free(s);
            }
        }
        _.owned_strings.deinit();
    }

    ~init() {
        _.deinit();
    }

    /// Intern a string slice into the registry's owned arena so returned metadata slices
    /// remain valid until `deinit()`.
    pub fn intern(*_, s: []const u8): ([]const u8)!DispatcherError {
        if (s.len == 0) return "";
        const duped = unsafe { _.allocator.dupe(u8, s) catch return DispatcherError.OutOfMemory };
        _.owned_strings.push(duped) catch {
            unsafe { _.allocator.free(duped); }
            return DispatcherError.OutOfMemory;
        };
        return duped;
    }

    /// Format a fresh monotonically unique GUID (`<prefix>@<seq>`) into a caller-provided stack buffer.
    pub fn nextGuid(*_, prefix: []const u8, out_buf: []u8): ([]const u8)!DispatcherError {
        const seq = _.next_seq;
        _.next_seq += 1;
        return std.fmt.bufPrint(out_buf, "{s}@{d}", .{ prefix, seq }) catch return DispatcherError.BufferTooSmall;
    }

    fn findNodeIndex(guid: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.nodes.items[i].meta.guid, guid)) {
                return i;
            }
        }
        return null;
    }

    fn findNode(guid: []const u8): (*RegistryNode)? {
        if (idx := _.findNodeIndex(guid)) {
            return _.nodes.items[idx];
        }
        return null;
    }

    /// Register a new stateful object handle under `parent_guid` (empty string for root).
    /// Returns `DispatcherError.DuplicateGuid` if `guid` is already active in the registry.
    pub fn registerObject(
        *_,
        guid: []const u8,
        type_name: []const u8,
        parent_guid: []const u8,
    ): ObjectHandleMeta!DispatcherError {
        if (guid.len == 0) return DispatcherError.ProtocolError;
        if (_.findNodeIndex(guid) != null) return DispatcherError.DuplicateGuid;

        const interned_guid = _.intern(guid)?;
        const interned_type = _.intern(type_name)?;
        const interned_parent = _.intern(parent_guid)?;

        let node = unsafe { _.allocator.create(RegistryNode) catch return DispatcherError.OutOfMemory };
        node.* = RegistryNode.init(_.allocator, interned_guid, interned_type, interned_parent);

        _.nodes.push(node) catch {
            node.deinit();
            unsafe { _.allocator.destroy(node); }
            return DispatcherError.OutOfMemory;
        };

        if (interned_parent.len > 0) {
            if (parent := _.findNode(interned_parent)) {
                parent.child_guids.push(interned_guid) catch {
                    * = _.nodes.pop();
                    node.deinit();
                    unsafe { _.allocator.destroy(node); }
                    return DispatcherError.OutOfMemory;
                };
            }
        }

        return node.meta;
    }

    /// Look up active object handle metadata by GUID. Returns `null` if not found or disposed.
    pub fn findObject(guid: []const u8): ObjectHandleMeta? {
        if (node := _.findNode(guid)) {
            if (!node.meta.disposed) {
                return node.meta;
            }
        }
        return null;
    }

    pub fn contains(guid: []const u8): bool {
        return _.findObject(guid) != null;
    }

    pub fn childCount(guid: []const u8): usize {
        if (node := _.findNode(guid)) {
            return node.child_guids.items.len;
        }
        return 0;
    }

    /// Reparent an existing active object to `new_parent_guid`.
    pub fn adopt(*_, new_parent_guid: []const u8, child_guid: []const u8): bool {
        const child = _.findNode(child_guid) orelse return false;
        const new_parent = _.findNode(new_parent_guid) orelse return false;
        if (std.mem.eql(u8, child.meta.parent_guid, new_parent_guid)) return true;

        if (child.meta.parent_guid.len > 0) {
            if (old_parent := _.findNode(child.meta.parent_guid)) {
                removeRegistryChildGuid(old_parent, child.meta.guid);
            }
        }
        new_parent.child_guids.push(child.meta.guid) catch return false;
        child.meta.parent_guid = new_parent.meta.guid;
        return true;
    }

    /// Dispose all descendants of `parent_guid` in post-order while keeping `parent_guid` alive.
    /// Returns total number of disposed descendant objects.
    pub fn disposeChildren(*_, parent_guid: []const u8): usize {
        const parent = _.findNode(parent_guid) orelse return 0;
        let total: usize = 0;
        while (parent.child_guids.items.len > 0) {
            const child_guid = parent.child_guids.pop() orelse break;
            total += _.disposeObject(child_guid);
        }
        return total;
    }

    /// Recursively dispose `guid` and all its descendants in post-order (children first).
    /// Idempotent: disposing a missing or already-disposed GUID returns 0.
    pub fn disposeObject(*_, guid: []const u8): usize {
        const idx = _.findNodeIndex(guid) orelse return 0;
        let node = _.nodes.items[idx];
        if (node.meta.disposed) return 0;
        node.meta.disposed = true;

        let total: usize = 0;
        while (node.child_guids.items.len > 0) {
            const child_guid = node.child_guids.pop() orelse break;
            total += _.disposeObject(child_guid);
        }

        if (node.meta.parent_guid.len > 0) {
            if (parent := _.findNode(node.meta.parent_guid)) {
                removeRegistryChildGuid(parent, node.meta.guid);
            }
        }

        if (cur_idx := _.findNodeIndex(node.meta.guid)) {
            * = _.nodes.orderedRemove(cur_idx);
        }
        node.deinit();
        unsafe { _.allocator.destroy(node); }

        total += 1;
        _.disposed_total += 1;
        return total;
    }

    /// Number of currently active (non-disposed) object handles in the registry.
    pub fn activeCount(): usize {
        return _.nodes.items.len;
    }

    /// Cumulative number of disposed object handles since registry creation.
    pub fn disposedCount(): usize {
        return _.disposed_total;
    }
}

// ============================================================================
// Internal 16-Lane SIMD JSON Scanning Helpers
// ============================================================================

fn skipWs(data: []const u8, start: usize): usize {
    let i = start;
    while (i < data.len) {
        const b = data[i];
        if (b == ' ' || b == '\t' || b == '\r' || b == '\n') {
            i += 1;
        } else {
            break;
        }
    }
    return i;
}

fn scanStringClosingQuote(data: []const u8, open_quote: usize): usize? {
    let pos = open_quote + 1;
    while (pos < data.len) {
        if (hit := ChannelWireCodec.scanJsonStringEnd(data, pos)) {
            if (data[hit] == '\\') {
                pos = hit + 2;
                continue;
            }
            return hit;
        }
        return null;
    }
    return null;
}

fn skipJsonValue(data: []const u8, start: usize): usize? {
    const pos = skipWs(data, start);
    if (pos >= data.len) return null;
    const ch = data[pos];
    if (ch == '"') {
        const close_q = scanStringClosingQuote(data, pos) orelse return null;
        return close_q + 1;
    }
    if (ch == '{' || ch == '[') {
        let depth: usize = 0;
        let cur = pos;
        while (cur < data.len) {
            const hit = ChannelWireCodec.findJsonStructural(data, cur) orelse return null;
            const b = data[hit];
            if (b == '"') {
                const close_q = scanStringClosingQuote(data, hit) orelse return null;
                cur = close_q + 1;
                continue;
            }
            if (b == '{' || b == '[') {
                depth += 1;
            } else if (b == '}' || b == ']') {
                if (depth == 0) return null;
                depth -= 1;
                if (depth == 0) return hit + 1;
            }
            cur = hit + 1;
        }
        return null;
    }
    let cur = pos;
    while (cur < data.len) {
        const b = data[cur];
        if (b == ',' || b == '}' || b == ']' || b == ' ' || b == '\t' || b == '\r' || b == '\n') {
            break;
        }
        cur += 1;
    }
    return cur;
}

struct BufWriter {
    buf: []u8 = undefined,
    pos: usize = 0,

    fn writeBytes(*_, s: []const u8): void!DispatcherError {
        if (_.pos + s.len > _.buf.len) return DispatcherError.BufferTooSmall;
        @memcpy(_.buf[_.pos..(_.pos + s.len)], s);
        _.pos += s.len;
    }

    fn writeByte(*_, b: u8): void!DispatcherError {
        if (_.pos >= _.buf.len) return DispatcherError.BufferTooSmall;
        _.buf[_.pos] = b;
        _.pos += 1;
    }

    fn writeJsonString(*_, s: []const u8): void!DispatcherError {
        _.writeByte('"')?;
        for (ch of s) {
            if (ch == '"') {
                _.writeBytes("\\\"")?;
            } else if (ch == '\\') {
                _.writeBytes("\\\\")?;
            } else if (ch == '\n') {
                _.writeBytes("\\n")?;
            } else if (ch == '\r') {
                _.writeBytes("\\r")?;
            } else if (ch == '\t') {
                _.writeBytes("\\t")?;
            } else {
                _.writeByte(ch)?;
            }
        }
        _.writeByte('"')?;
    }

    fn writeInt(*_, v: i64): void!DispatcherError {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return DispatcherError.BufferTooSmall;
        _.writeBytes(formatted)?;
    }

    fn slice(): []const u8 {
        return _.buf[0.._.pos];
    }
}

fn appendEscapedJsonString(out: *OwnedBytes, s: []const u8): void!DispatcherError {
    out.appendByte('"') catch return DispatcherError.OutOfMemory;
    for (ch of s) {
        if (ch == '"') {
            out.appendSlice("\\\"") catch return DispatcherError.OutOfMemory;
        } else if (ch == '\\') {
            out.appendSlice("\\\\") catch return DispatcherError.OutOfMemory;
        } else if (ch == '\n') {
            out.appendSlice("\\n") catch return DispatcherError.OutOfMemory;
        } else if (ch == '\r') {
            out.appendSlice("\\r") catch return DispatcherError.OutOfMemory;
        } else if (ch == '\t') {
            out.appendSlice("\\t") catch return DispatcherError.OutOfMemory;
        } else {
            out.appendByte(ch) catch return DispatcherError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return DispatcherError.OutOfMemory;
}

// ============================================================================
// ChannelWireCodec — Zero-Alloc / Low-Alloc Playwright & JSON-RPC Wire Codec
// ============================================================================

pub struct ChannelWireCodec {
    /// 16-lane SIMD scanner: finds the next '"' or '\\' byte starting from `start`.
    pub static fn scanJsonStringEnd(data: []const u8, start: usize): usize? {
        let i: usize = start;
        const v_quote: DispatcherVec16 = @splat('"');
        const v_bslash: DispatcherVec16 = @splat('\\');
        while (i + 16 <= data.len) : (i += 16) {
            const chunk: DispatcherVec16 = data[i..][0..16].*;
            const mask = (chunk == v_quote) | (chunk == v_bslash);
            if (@reduce(.Or, mask)) {
                let k: usize = 0;
                while (k < 16) : (k += 1) {
                    const b = data[i + k];
                    if (b == '"' || b == '\\') return i + k;
                }
            }
        }
        while (i < data.len) : (i += 1) {
            const b = data[i];
            if (b == '"' || b == '\\') return i;
        }
        return null;
    }

    /// 16-lane SIMD scanner: finds the next structural JSON delimiter (`"`, `{`, `}`, `[`, `]`, `,`, `:`).
    pub static fn findJsonStructural(data: []const u8, start: usize): usize? {
        let i: usize = start;
        const v_quote: DispatcherVec16 = @splat('"');
        const v_lbrace: DispatcherVec16 = @splat('{');
        const v_rbrace: DispatcherVec16 = @splat('}');
        const v_lbrack: DispatcherVec16 = @splat('[');
        const v_rbrack: DispatcherVec16 = @splat(']');
        const v_comma: DispatcherVec16 = @splat(',');
        const v_colon: DispatcherVec16 = @splat(':');

        while (i + 16 <= data.len) : (i += 16) {
            const chunk: DispatcherVec16 = data[i..][0..16].*;
            const mask =
                (chunk == v_quote) |
                (chunk == v_lbrace) |
                (chunk == v_rbrace) |
                (chunk == v_lbrack) |
                (chunk == v_rbrack) |
                (chunk == v_comma) |
                (chunk == v_colon);
            if (@reduce(.Or, mask)) {
                let k: usize = 0;
                while (k < 16) : (k += 1) {
                    const b = data[i + k];
                    if (b == '"' || b == '{' || b == '}' || b == '[' || b == ']' || b == ',' || b == ':') {
                        return i + k;
                    }
                }
            }
        }
        while (i < data.len) : (i += 1) {
            const b = data[i];
            if (b == '"' || b == '{' || b == '}' || b == '[' || b == ']' || b == ',' || b == ':') {
                return i;
            }
        }
        return null;
    }

    /// Zero-alloc 16-lane SIMD top-level JSON object field extractor.
    /// When `unquote` is true and the value is a JSON string, surrounding quotes are stripped.
    pub static fn extractField(json: []const u8, key: []const u8, unquote: bool): ([]const u8)? {
        let pos = skipWs(json, 0);
        if (pos >= json.len || json[pos] != '{') return null;
        pos += 1;

        while (pos < json.len) {
            pos = skipWs(json, pos);
            if (pos >= json.len || json[pos] == '}') return null;
            if (json[pos] == ',') {
                pos += 1;
                continue;
            }
            if (json[pos] != '"') return null;
            const key_end = scanStringClosingQuote(json, pos) orelse return null;
            const found_key = json[(pos + 1)..key_end];

            pos = skipWs(json, key_end + 1);
            if (pos >= json.len || json[pos] != ':') return null;
            pos = skipWs(json, pos + 1);
            if (pos >= json.len) return null;

            const val_start = pos;
            const val_end = skipJsonValue(json, val_start) orelse return null;
            if (std.mem.eql(u8, found_key, key)) {
                if (unquote && val_end >= val_start + 2 && json[val_start] == '"' && json[val_end - 1] == '"') {
                    return json[(val_start + 1)..(val_end - 1)];
                }
                return json[val_start..val_end];
            }
            pos = val_end;
        }
        return null;
    }

    /// Extract an integer field from a top-level JSON object using 16-lane SIMD scanning.
    pub static fn extractInt(json: []const u8, key: []const u8): i64? {
        const raw = ChannelWireCodec.extractField(json, key, true) orelse return null;
        if (raw.len == 0) return null;
        return std.fmt.parseInt(i64, raw, 10) catch null;
    }

    /// Extract a boolean field from a top-level JSON object using 16-lane SIMD scanning.
    pub static fn extractBool(json: []const u8, key: []const u8): bool? {
        const raw = ChannelWireCodec.extractField(json, key, false) orelse return null;
        if (std.mem.eql(u8, raw, "true")) return true;
        if (std.mem.eql(u8, raw, "false")) return false;
        return null;
    }

    // ------------------------------------------------------------------------
    // Zero-Alloc Frame Construction (caller-supplied stack buffer)
    // ------------------------------------------------------------------------

    /// Construct a command frame `{id?, guid, method, params}` directly into `out_buf`.
    pub static fn encodeCommandBuf(
        out_buf: []u8,
        id_raw: []const u8,
        guid: []const u8,
        method: []const u8,
        params_json: []const u8,
    ): ([]const u8)!DispatcherError {
        if (method.len == 0) return DispatcherError.ProtocolError;
        const effective_params = if (params_json.len > 0) params_json else "{}";

        let w = BufWriter{ buf: out_buf, pos: 0 };
        w.writeByte('{')?;
        if (id_raw.len > 0) {
            w.writeBytes("\"id\":")?;
            w.writeBytes(id_raw)?;
            w.writeByte(',')?;
        }
        w.writeBytes("\"guid\":")?;
        w.writeJsonString(guid)?;
        w.writeBytes(",\"method\":")?;
        w.writeJsonString(method)?;
        w.writeBytes(",\"params\":")?;
        w.writeBytes(effective_params)?;
        w.writeByte('}')?;
        return w.slice();
    }

    /// Construct an event frame `{guid, event, params}` directly into `out_buf`.
    pub static fn encodeEventBuf(
        out_buf: []u8,
        guid: []const u8,
        event: []const u8,
        params_json: []const u8,
    ): ([]const u8)!DispatcherError {
        if (event.len == 0) return DispatcherError.ProtocolError;
        const effective_params = if (params_json.len > 0) params_json else "{}";

        let w = BufWriter{ buf: out_buf, pos: 0 };
        w.writeBytes("{\"guid\":")?;
        w.writeJsonString(guid)?;
        w.writeBytes(",\"event\":")?;
        w.writeJsonString(event)?;
        w.writeBytes(",\"params\":")?;
        w.writeBytes(effective_params)?;
        w.writeByte('}')?;
        return w.slice();
    }

    /// Construct a Playwright-style `__create__` lifecycle notification frame into `out_buf`.
    pub static fn encodeCreateBuf(
        out_buf: []u8,
        parent_guid: []const u8,
        guid: []const u8,
        type_name: []const u8,
        initializer_json: []const u8,
    ): ([]const u8)!DispatcherError {
        if (guid.len == 0 || type_name.len == 0) return DispatcherError.ProtocolError;
        const effective_init = if (initializer_json.len > 0) initializer_json else "{}";

        let w = BufWriter{ buf: out_buf, pos: 0 };
        w.writeBytes("{\"guid\":")?;
        w.writeJsonString(parent_guid)?;
        w.writeBytes(",\"method\":\"__create__\",\"params\":{\"type\":")?;
        w.writeJsonString(type_name)?;
        w.writeBytes(",\"guid\":")?;
        w.writeJsonString(guid)?;
        w.writeBytes(",\"initializer\":")?;
        w.writeBytes(effective_init)?;
        w.writeBytes("}}")?;
        return w.slice();
    }

    /// Construct a Playwright-style `__dispose__` lifecycle notification frame into `out_buf`.
    pub static fn encodeDisposeBuf(
        out_buf: []u8,
        guid: []const u8,
        reason: []const u8,
    ): ([]const u8)!DispatcherError {
        if (guid.len == 0) return DispatcherError.ProtocolError;

        let w = BufWriter{ buf: out_buf, pos: 0 };
        w.writeBytes("{\"guid\":")?;
        w.writeJsonString(guid)?;
        w.writeBytes(",\"method\":\"__dispose__\",\"params\":{")?;
        if (reason.len > 0) {
            w.writeBytes("\"reason\":")?;
            w.writeJsonString(reason)?;
        }
        w.writeBytes("}}")?;
        return w.slice();
    }

    /// Construct a success response frame `{id, result}` directly into `out_buf`.
    pub static fn encodeResponseResultBuf(
        out_buf: []u8,
        id_raw: []const u8,
        result_json: []const u8,
    ): ([]const u8)!DispatcherError {
        if (id_raw.len == 0) return DispatcherError.ProtocolError;
        const effective_result = if (result_json.len > 0) result_json else "{}";

        let w = BufWriter{ buf: out_buf, pos: 0 };
        w.writeBytes("{\"id\":")?;
        w.writeBytes(id_raw)?;
        w.writeBytes(",\"result\":")?;
        w.writeBytes(effective_result)?;
        w.writeByte('}')?;
        return w.slice();
    }

    /// Construct an error response frame `{id, error: {code, name, message}}` directly into `out_buf`.
    pub static fn encodeResponseErrorBuf(
        out_buf: []u8,
        id_raw: []const u8,
        code: i64,
        name: []const u8,
        message: []const u8,
    ): ([]const u8)!DispatcherError {
        if (id_raw.len == 0) return DispatcherError.ProtocolError;

        let w = BufWriter{ buf: out_buf, pos: 0 };
        w.writeBytes("{\"id\":")?;
        w.writeBytes(id_raw)?;
        w.writeBytes(",\"error\":{\"code\":")?;
        w.writeInt(code)?;
        w.writeBytes(",\"name\":")?;
        w.writeJsonString(name)?;
        w.writeBytes(",\"message\":")?;
        w.writeJsonString(message)?;
        w.writeBytes("}}")?;
        return w.slice();
    }

    // ------------------------------------------------------------------------
    // Low-Alloc Frame Construction (heap-allocated exact output slice)
    // ------------------------------------------------------------------------

    pub static fn encodeCommandAlloc(
        alloc: std.mem.Allocator,
        id_raw: []const u8,
        guid: []const u8,
        method: []const u8,
        params_json: []const u8,
    ): ([]u8)!DispatcherError {
        if (method.len == 0) return DispatcherError.ProtocolError;
        const effective_params = if (params_json.len > 0) params_json else "{}";

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendByte('{') catch return DispatcherError.OutOfMemory;
        if (id_raw.len > 0) {
            out.appendSlice("\"id\":") catch return DispatcherError.OutOfMemory;
            out.appendSlice(id_raw) catch return DispatcherError.OutOfMemory;
            out.appendByte(',') catch return DispatcherError.OutOfMemory;
        }
        out.appendSlice("\"guid\":") catch return DispatcherError.OutOfMemory;
        appendEscapedJsonString(&out, guid)?;
        out.appendSlice(",\"method\":") catch return DispatcherError.OutOfMemory;
        appendEscapedJsonString(&out, method)?;
        out.appendSlice(",\"params\":") catch return DispatcherError.OutOfMemory;
        out.appendSlice(effective_params) catch return DispatcherError.OutOfMemory;
        out.appendByte('}') catch return DispatcherError.OutOfMemory;

        return out.toOwnedSlice() catch return DispatcherError.OutOfMemory;
    }

    pub static fn encodeEventAlloc(
        alloc: std.mem.Allocator,
        guid: []const u8,
        event: []const u8,
        params_json: []const u8,
    ): ([]u8)!DispatcherError {
        if (event.len == 0) return DispatcherError.ProtocolError;
        const effective_params = if (params_json.len > 0) params_json else "{}";

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"guid\":") catch return DispatcherError.OutOfMemory;
        appendEscapedJsonString(&out, guid)?;
        out.appendSlice(",\"event\":") catch return DispatcherError.OutOfMemory;
        appendEscapedJsonString(&out, event)?;
        out.appendSlice(",\"params\":") catch return DispatcherError.OutOfMemory;
        out.appendSlice(effective_params) catch return DispatcherError.OutOfMemory;
        out.appendByte('}') catch return DispatcherError.OutOfMemory;

        return out.toOwnedSlice() catch return DispatcherError.OutOfMemory;
    }

    pub static fn encodeResponseResultAlloc(
        alloc: std.mem.Allocator,
        id_raw: []const u8,
        result_json: []const u8,
    ): ([]u8)!DispatcherError {
        if (id_raw.len == 0) return DispatcherError.ProtocolError;
        const effective_result = if (result_json.len > 0) result_json else "{}";
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendFmt("{{\"id\":{s},\"result\":{s}}}", .{ id_raw, effective_result }) catch return DispatcherError.OutOfMemory;
        return out.toOwnedSlice() catch return DispatcherError.OutOfMemory;
    }

    pub static fn encodeResponseErrorAlloc(
        alloc: std.mem.Allocator,
        id_raw: []const u8,
        code: i64,
        name: []const u8,
        message: []const u8,
    ): ([]u8)!DispatcherError {
        if (id_raw.len == 0) return DispatcherError.ProtocolError;

        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"id\":") catch return DispatcherError.OutOfMemory;
        out.appendSlice(id_raw) catch return DispatcherError.OutOfMemory;
        out.appendSlice(",\"error\":{\"code\":") catch return DispatcherError.OutOfMemory;
        let num_buf: [32]u8 = undefined;
        const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{code}) catch return DispatcherError.OutOfMemory;
        out.appendSlice(num_str) catch return DispatcherError.OutOfMemory;
        out.appendSlice(",\"name\":") catch return DispatcherError.OutOfMemory;
        appendEscapedJsonString(&out, name)?;
        out.appendSlice(",\"message\":") catch return DispatcherError.OutOfMemory;
        appendEscapedJsonString(&out, message)?;
        out.appendSlice("}}") catch return DispatcherError.OutOfMemory;

        return out.toOwnedSlice() catch return DispatcherError.OutOfMemory;
    }

    /// Splice `"id":<id_raw>,` at the front of an already-serialized JSON object envelope
    /// (e.g. `{"result":{...}}` -> `{"id":1,"result":{...}}`).
    pub static fn spliceResponseIdAlloc(
        alloc: std.mem.Allocator,
        id_raw: []const u8,
        body_json: []const u8,
    ): ([]u8)!DispatcherError {
        if (body_json.len >= 2 && body_json[0] == '{') {
            let out = OwnedBytes.init(alloc);
            errdefer out.deinit();
            out.appendFmt("{{\"id\":{s},{s}", .{ id_raw, body_json[1..] }) catch return DispatcherError.OutOfMemory;
            return out.toOwnedSlice() catch return DispatcherError.OutOfMemory;
        }
        return unsafe { alloc.dupe(u8, body_json) catch return DispatcherError.OutOfMemory };
    }

    // ------------------------------------------------------------------------
    // Zero-Alloc Frame Parsing (borrows slices directly from `frame_json`)
    // ------------------------------------------------------------------------

    /// Parse a Playwright / JSON-RPC channel frame into a zero-copy `ChannelFrame`.
    pub static fn parseFrame(frame_json: []const u8): ChannelFrame!DispatcherError {
        const start = skipWs(frame_json, 0);
        if (start >= frame_json.len || frame_json[start] != '{') {
            return DispatcherError.ProtocolError;
        }

        const id_raw = ChannelWireCodec.extractField(frame_json, "id", false) orelse "";
        const guid = ChannelWireCodec.extractField(frame_json, "guid", true) orelse "";
        const params = ChannelWireCodec.extractField(frame_json, "params", false) orelse "{}";

        if (method := ChannelWireCodec.extractField(frame_json, "method", true)) {
            if (std.mem.eql(u8, method, "__create__")) {
                const created_guid = ChannelWireCodec.extractField(params, "guid", true) orelse "";
                const created_type = ChannelWireCodec.extractField(params, "type", true) orelse "";
                return ChannelFrame{
                    kind: ChannelMessageKind.Create,
                    id_raw: id_raw,
                    guid: if (created_guid.len > 0) created_guid else guid,
                    method: method,
                    type_name: created_type,
                    params_json: params,
                };
            }
            if (std.mem.eql(u8, method, "__dispose__")) {
                return ChannelFrame{
                    kind: ChannelMessageKind.Dispose,
                    id_raw: id_raw,
                    guid: guid,
                    method: method,
                    params_json: params,
                };
            }
            return ChannelFrame{
                kind: ChannelMessageKind.Command,
                id_raw: id_raw,
                guid: guid,
                method: method,
                params_json: params,
            };
        }

        if (event := ChannelWireCodec.extractField(frame_json, "event", true)) {
            return ChannelFrame{
                kind: ChannelMessageKind.Event,
                id_raw: id_raw,
                guid: guid,
                event: event,
                params_json: params,
            };
        }

        const result_json = ChannelWireCodec.extractField(frame_json, "result", false) orelse "";
        const error_json = ChannelWireCodec.extractField(frame_json, "error", false) orelse "";
        if (result_json.len > 0 || error_json.len > 0) {
            return ChannelFrame{
                kind: ChannelMessageKind.Response,
                id_raw: id_raw,
                guid: guid,
                result_json: result_json,
                error_json: error_json,
            };
        }

        return DispatcherError.ProtocolError;
    }
}
