// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-structured-clone | Synced: 2026-12-03
// WHATWG Structured Clone value graph, binary tags, typed array kinds,
// transferable payloads, and error types.

import std from "std";
import { ManagedVec } from "cap:col";

pub err StructuredCloneError {
    OutOfMemory,
    DataCloneError,
    DetachedBufferError,
    InvalidWireFormat,
    UnsupportedVersion,
    UnexpectedEof,
    InvalidReference,
    InvalidTag,
    InvalidUtf8,
    DepthLimitExceeded,
    DuplicateTransfer,
    TransferNotFound,
    InvalidBounds,
}

// Wire protocol magic header ("CPSC") and version.
pub const WIRE_MAGIC: [4]u8 = ['C', 'P', 'S', 'C'];
pub const WIRE_VERSION: u16 = 1;
pub const MAX_CLONE_DEPTH: usize = 256;
pub const INVALID_NODE_ID: u32 = 0xFFFFFFFF;

// Binary wire tags covering all WHATWG Structured Clone primitive & compound types.
pub enum CloneTag: u8 {
    Undefined = 0x01,
    Null = 0x02,
    BoolFalse = 0x03,
    BoolTrue = 0x04,
    Int32 = 0x05,
    Float64 = 0x06,
    BigInt = 0x07,
    String = 0x08,
    Date = 0x09,
    RegExp = 0x0A,
    ArrayBuffer = 0x0B,
    TransferredArrayBuffer = 0x0C,
    TypedArray = 0x0D,
    DataView = 0x0E,
    Array = 0x0F,
    Object = 0x10,
    Map = 0x11,
    Set = 0x12,
    Error = 0x13,
    Blob = 0x14,
    File = 0x15,
    ObjectReference = 0x1E,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TypedArrayKind: u8 {
    Int8 = 1,
    Uint8 = 2,
    Uint8Clamped = 3,
    Int16 = 4,
    Uint16 = 5,
    Int32 = 6,
    Uint32 = 7,
    Float32 = 8,
    Float64 = 9,

    pub fn elementSize(): usize {
        return switch (_) {
            TypedArrayKind.Int8, TypedArrayKind.Uint8, TypedArrayKind.Uint8Clamped => 1,
            TypedArrayKind.Int16, TypedArrayKind.Uint16 => 2,
            TypedArrayKind.Int32, TypedArrayKind.Uint32, TypedArrayKind.Float32 => 4,
            TypedArrayKind.Float64 => 8,
        };
    }

    pub static fn fromByte(b: u8): TypedArrayKind! {
        return switch (b) {
            1 => TypedArrayKind.Int8,
            2 => TypedArrayKind.Uint8,
            3 => TypedArrayKind.Uint8Clamped,
            4 => TypedArrayKind.Int16,
            5 => TypedArrayKind.Uint16,
            6 => TypedArrayKind.Int32,
            7 => TypedArrayKind.Uint32,
            8 => TypedArrayKind.Float32,
            9 => TypedArrayKind.Float64,
            else => StructuredCloneError.InvalidTag,
        };
    }
}

pub enum CloneValueKind: u8 {
    Undefined = 1,
    Null = 2,
    Bool = 3,
    Int32 = 4,
    Float64 = 5,
    BigInt = 6,
    String = 7,
    Date = 8,
    RegExp = 9,
    ArrayBuffer = 10,
    TypedArray = 11,
    DataView = 12,
    Array = 13,
    Object = 14,
    Map = 15,
    Set = 16,
    Error = 17,
    Blob = 18,
    File = 19,
    NonCloneable = 20,

    pub fn isReferenceTrackable(): bool {
        return switch (_) {
            CloneValueKind.Date,
            CloneValueKind.RegExp,
            CloneValueKind.ArrayBuffer,
            CloneValueKind.TypedArray,
            CloneValueKind.DataView,
            CloneValueKind.Array,
            CloneValueKind.Object,
            CloneValueKind.Map,
            CloneValueKind.Set,
            CloneValueKind.Error,
            CloneValueKind.Blob,
            CloneValueKind.File => true,
            else => false,
        };
    }
}

pub struct ObjectProperty {
    pub key: []u8 = "",
    pub value_node: u32 = INVALID_NODE_ID,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MapEntry {
    pub key_node: u32 = INVALID_NODE_ID,
    pub value_node: u32 = INVALID_NODE_ID,
}

pub struct CloneNode {
    pub kind: CloneValueKind = CloneValueKind.Undefined,
    pub bool_val: bool = false,
    pub i32_val: i32 = 0,
    pub f64_val: f64 = 0.0,
    // BigInt: sign + little-endian unsigned magnitude bytes
    pub bigint_negative: bool = false,
    // Primary byte payload: String UTF-8, BigInt magnitude, ArrayBuffer data,
    // RegExp pattern, Error name, Blob/File bytes, NonCloneable label
    pub bytes: []u8 = "",
    // Secondary byte payload: RegExp flags, Error message, Blob/File mime_type
    pub aux_bytes: []u8 = "",
    // Tertiary byte payload: Error stack, File name
    pub extra_bytes: []u8 = "",
    // Numeric metadata: File last_modified (ms)
    pub timestamp_ms: i64 = 0,
    // Blob/File logical size
    pub logical_size: u64 = 0,
    // ArrayBuffer detached state
    pub detached: bool = false,
    // TypedArray / DataView fields
    pub typed_array_kind: TypedArrayKind = TypedArrayKind.Uint8,
    pub buffer_node: u32 = INVALID_NODE_ID,
    pub byte_offset: usize = 0,
    pub byte_length: usize = 0,
    // Container fields
    pub list_items: ManagedVec<u32> = undefined,
    pub obj_props: ManagedVec<ObjectProperty> = undefined,
    pub map_entries: ManagedVec<MapEntry> = undefined,

    pub static fn init(alloc: std.mem.Allocator, kind: CloneValueKind): CloneNode {
        return CloneNode {
            kind: kind,
            list_items: ManagedVec<u32>.init(alloc),
            obj_props: ManagedVec<ObjectProperty>.init(alloc),
            map_entries: ManagedVec<MapEntry>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.bytes.len > 0) alloc.free(_.bytes);
            if (_.aux_bytes.len > 0) alloc.free(_.aux_bytes);
            if (_.extra_bytes.len > 0) alloc.free(_.extra_bytes);
        }
        _.list_items.deinit();
        let i: usize = 0;
        while (i < _.obj_props.items.len) : (i += 1) {
            if (_.obj_props.items[i].key.len > 0) {
                unsafe {
                    alloc.free(_.obj_props.items[i].key);
                }
            }
        }
        _.obj_props.deinit();
        _.map_entries.deinit();
    }

    pub fn getProperty(key: []const u8): u32? {
        let i: usize = 0;
        while (i < _.obj_props.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.obj_props.items[i].key, key)) {
                return _.obj_props.items[i].value_node;
            }
        }
        return null;
    }

    pub fn toBigIntI64(): i64 {
        let mag: u64 = 0;
        let i: usize = 0;
        while (i < _.bytes.len && i < 8) : (i += 1) {
            const shift: u6 = @intCast(i * 8);
            mag |= (@as(u64, _.bytes[i]) << shift);
        }
        if (_.bigint_negative) {
            if (mag == 0) return 0;
            const signed_mag: i64 = @intCast(mag);
            return -signed_mag;
        }
        return @intCast(mag);
    }
}

/// Arena-backed object graph representing JS/CP structured clone values.
/// Supports arbitrary cyclic references, shared references, and transferable ArrayBuffers.
pub struct CloneGraph {
    pub alloc: std.mem.Allocator,
    pub nodes: ManagedVec<CloneNode> = undefined,

    pub static fn init(alloc: std.mem.Allocator): CloneGraph {
        return CloneGraph {
            alloc: alloc,
            nodes: ManagedVec<CloneNode>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].deinit(_.alloc);
        }
        _.nodes.deinit();
    }

    fn pushNode(*_, node: CloneNode): u32! {
        const id: u32 = @intCast(_.nodes.items.len);
        _.nodes.push(node) catch return StructuredCloneError.OutOfMemory;
        return id;
    }

    fn dupeBytes(*_, src: []const u8): []u8! {
        if (src.len == 0) return "";
        return unsafe { _.alloc.dupe(u8, src) } catch return StructuredCloneError.OutOfMemory;
    }

    pub fn getNode(id: u32): (*const CloneNode)! {
        const items = _.nodes.items;
        if (id >= items.len) return StructuredCloneError.InvalidReference;
        return &items[id];
    }

    pub fn getNodeMut(*_, id: u32): (*CloneNode)! {
        if (id >= _.nodes.items.len) return StructuredCloneError.InvalidReference;
        return &_.nodes.items[id];
    }

    pub fn addUndefined(*_): u32! {
        return _.pushNode(CloneNode.init(_.alloc, CloneValueKind.Undefined));
    }

    pub fn addNull(*_): u32! {
        return _.pushNode(CloneNode.init(_.alloc, CloneValueKind.Null));
    }

    pub fn addBool(*_, v: bool): u32! {
        let node = CloneNode.init(_.alloc, CloneValueKind.Bool);
        node.bool_val = v;
        return _.pushNode(node);
    }

    pub fn addInt32(*_, v: i32): u32! {
        let node = CloneNode.init(_.alloc, CloneValueKind.Int32);
        node.i32_val = v;
        return _.pushNode(node);
    }

    pub fn addFloat64(*_, v: f64): u32! {
        let node = CloneNode.init(_.alloc, CloneValueKind.Float64);
        node.f64_val = v;
        return _.pushNode(node);
    }

    pub fn addBigInt(*_, negative: bool, magnitude_le: []const u8): u32! {
        const dup = _.dupeBytes(magnitude_le)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.BigInt);
        node.bigint_negative = negative && dup.len > 0;
        node.bytes = dup;
        return _.pushNode(node);
    }

    pub fn addBigIntI64(*_, v: i64): u32! {
        if (v == 0) {
            return _.addBigInt(false, "");
        }
        const neg = v < 0;
        let abs_v: u64 = if (neg) @intCast(-v) else @intCast(v);
        let tmp: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        let len: usize = 0;
        while (abs_v > 0) {
            tmp[len] = @intCast(abs_v & 0xFF);
            abs_v >>= 8;
            len += 1;
        }
        return _.addBigInt(neg, tmp[0..len]);
    }

    pub fn addString(*_, s: []const u8): u32! {
        const dup = _.dupeBytes(s)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.String);
        node.bytes = dup;
        return _.pushNode(node);
    }

    pub fn addDate(*_, epoch_ms: f64): u32! {
        let node = CloneNode.init(_.alloc, CloneValueKind.Date);
        node.f64_val = epoch_ms;
        return _.pushNode(node);
    }

    pub fn addRegExp(*_, pattern: []const u8, flags: []const u8): u32! {
        const p = _.dupeBytes(pattern)?;
        errdefer {
            if (p.len > 0) {
                unsafe {
                    _.alloc.free(p);
                }
            }
        }
        const f = _.dupeBytes(flags)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.RegExp);
        node.bytes = p;
        node.aux_bytes = f;
        return _.pushNode(node);
    }

    pub fn addArrayBuffer(*_, data: []const u8): u32! {
        const dup = _.dupeBytes(data)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.ArrayBuffer);
        node.bytes = dup;
        node.byte_length = dup.len;
        node.detached = false;
        return _.pushNode(node);
    }

    pub fn detachArrayBuffer(*_, id: u32): void! {
        let node = _.getNodeMut(id)?;
        if (node.kind != CloneValueKind.ArrayBuffer) {
            return StructuredCloneError.DataCloneError;
        }
        if (node.bytes.len > 0) {
            unsafe {
                _.alloc.free(node.bytes);
            }
            node.bytes = "";
        }
        node.byte_length = 0;
        node.detached = true;
    }

    pub fn isDetached(id: u32): bool! {
        const node = _.getNode(id)?;
        if (node.kind == CloneValueKind.ArrayBuffer) {
            return node.detached;
        }
        if (node.kind == CloneValueKind.TypedArray || node.kind == CloneValueKind.DataView) {
            const buf = _.getNode(node.buffer_node)?;
            return buf.detached;
        }
        return false;
    }

    pub fn addTypedArray(*_, kind: TypedArrayKind, buffer_node: u32, byte_offset: usize, byte_length: usize): u32! {
        const buf = _.getNode(buffer_node)?;
        if (buf.kind != CloneValueKind.ArrayBuffer) {
            return StructuredCloneError.DataCloneError;
        }
        const elem_size = kind.elementSize();
        if (byte_offset % elem_size != 0 || byte_length % elem_size != 0) {
            return StructuredCloneError.InvalidBounds;
        }
        if (!buf.detached && (byte_offset > buf.bytes.len || byte_length > buf.bytes.len - byte_offset)) {
            return StructuredCloneError.InvalidBounds;
        }
        let node = CloneNode.init(_.alloc, CloneValueKind.TypedArray);
        node.typed_array_kind = kind;
        node.buffer_node = buffer_node;
        node.byte_offset = byte_offset;
        node.byte_length = byte_length;
        return _.pushNode(node);
    }

    pub fn addDataView(*_, buffer_node: u32, byte_offset: usize, byte_length: usize): u32! {
        const buf = _.getNode(buffer_node)?;
        if (buf.kind != CloneValueKind.ArrayBuffer) {
            return StructuredCloneError.DataCloneError;
        }
        if (!buf.detached && (byte_offset > buf.bytes.len || byte_length > buf.bytes.len - byte_offset)) {
            return StructuredCloneError.InvalidBounds;
        }
        let node = CloneNode.init(_.alloc, CloneValueKind.DataView);
        node.buffer_node = buffer_node;
        node.byte_offset = byte_offset;
        node.byte_length = byte_length;
        return _.pushNode(node);
    }

    pub fn addArray(*_): u32! {
        return _.pushNode(CloneNode.init(_.alloc, CloneValueKind.Array));
    }

    pub fn arrayPush(*_, arr_id: u32, elem_id: u32): void! {
        let node = _.getNodeMut(arr_id)?;
        if (node.kind != CloneValueKind.Array) return StructuredCloneError.DataCloneError;
        node.list_items.push(elem_id) catch return StructuredCloneError.OutOfMemory;
    }

    pub fn addObject(*_): u32! {
        return _.pushNode(CloneNode.init(_.alloc, CloneValueKind.Object));
    }

    pub fn objectSet(*_, obj_id: u32, key: []const u8, val_id: u32): void! {
        let node = _.getNodeMut(obj_id)?;
        if (node.kind != CloneValueKind.Object) return StructuredCloneError.DataCloneError;
        let i: usize = 0;
        while (i < node.obj_props.items.len) : (i += 1) {
            if (std.mem.eql(u8, node.obj_props.items[i].key, key)) {
                node.obj_props.items[i].value_node = val_id;
                return;
            }
        }
        const k = _.dupeBytes(key)?;
        node.obj_props.push(ObjectProperty {
            key: k,
            value_node: val_id,
        }) catch {
            if (k.len > 0) {
                unsafe {
                    _.alloc.free(k);
                }
            }
            return StructuredCloneError.OutOfMemory;
        };
    }

    pub fn addMap(*_): u32! {
        return _.pushNode(CloneNode.init(_.alloc, CloneValueKind.Map));
    }

    pub fn mapSet(*_, map_id: u32, key_id: u32, val_id: u32): void! {
        let node = _.getNodeMut(map_id)?;
        if (node.kind != CloneValueKind.Map) return StructuredCloneError.DataCloneError;
        node.map_entries.push(MapEntry {
            key_node: key_id,
            value_node: val_id,
        }) catch return StructuredCloneError.OutOfMemory;
    }

    pub fn addSet(*_): u32! {
        return _.pushNode(CloneNode.init(_.alloc, CloneValueKind.Set));
    }

    pub fn setAdd(*_, set_id: u32, elem_id: u32): void! {
        let node = _.getNodeMut(set_id)?;
        if (node.kind != CloneValueKind.Set) return StructuredCloneError.DataCloneError;
        node.list_items.push(elem_id) catch return StructuredCloneError.OutOfMemory;
    }

    pub fn addError(*_, name: []const u8, message: []const u8, stack: []const u8): u32! {
        const n = _.dupeBytes(name)?;
        errdefer {
            if (n.len > 0) {
                unsafe {
                    _.alloc.free(n);
                }
            }
        }
        const m = _.dupeBytes(message)?;
        errdefer {
            if (m.len > 0) {
                unsafe {
                    _.alloc.free(m);
                }
            }
        }
        const s = _.dupeBytes(stack)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.Error);
        node.bytes = n;
        node.aux_bytes = m;
        node.extra_bytes = s;
        return _.pushNode(node);
    }

    pub fn addBlob(*_, mime_type: []const u8, logical_size: u64, data: []const u8): u32! {
        const d = _.dupeBytes(data)?;
        errdefer {
            if (d.len > 0) {
                unsafe {
                    _.alloc.free(d);
                }
            }
        }
        const mime = _.dupeBytes(mime_type)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.Blob);
        node.bytes = d;
        node.aux_bytes = mime;
        node.logical_size = logical_size;
        return _.pushNode(node);
    }

    pub fn addFile(*_, name: []const u8, mime_type: []const u8, logical_size: u64, last_modified: i64, data: []const u8): u32! {
        const d = _.dupeBytes(data)?;
        errdefer {
            if (d.len > 0) {
                unsafe {
                    _.alloc.free(d);
                }
            }
        }
        const mime = _.dupeBytes(mime_type)?;
        errdefer {
            if (mime.len > 0) {
                unsafe {
                    _.alloc.free(mime);
                }
            }
        }
        const fname = _.dupeBytes(name)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.File);
        node.bytes = d;
        node.aux_bytes = mime;
        node.extra_bytes = fname;
        node.logical_size = logical_size;
        node.timestamp_ms = last_modified;
        return _.pushNode(node);
    }

    pub fn addNonCloneable(*_, label: []const u8): u32! {
        const dup = _.dupeBytes(label)?;
        let node = CloneNode.init(_.alloc, CloneValueKind.NonCloneable);
        node.bytes = dup;
        return _.pushNode(node);
    }
}

/// Sender-side bytes for a transferred ArrayBuffer (mirrors moli-structured-clone).
pub struct TransferredArrayBuffer {
    pub transfer_id: u32 = 0,
    pub bytes: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            unsafe {
                alloc.free(_.bytes);
            }
        }
        _.bytes = "";
    }
}

/// Serialized structured clone payload plus transferred host-object metadata.
pub struct StructuredCloneBytes {
    pub alloc: std.mem.Allocator,
    pub wire_bytes: []u8 = "",
    pub transferred_array_buffers: ManagedVec<TransferredArrayBuffer> = undefined,
    pub transferred_message_ports: ManagedVec<u64> = undefined,

    pub static fn initEmpty(alloc: std.mem.Allocator): StructuredCloneBytes {
        return StructuredCloneBytes {
            alloc: alloc,
            wire_bytes: "",
            transferred_array_buffers: ManagedVec<TransferredArrayBuffer>.init(alloc),
            transferred_message_ports: ManagedVec<u64>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        if (_.wire_bytes.len > 0) {
            unsafe {
                _.alloc.free(_.wire_bytes);
            }
            _.wire_bytes = "";
        }
        let i: usize = 0;
        while (i < _.transferred_array_buffers.items.len) : (i += 1) {
            _.transferred_array_buffers.items[i].deinit(_.alloc);
        }
        _.transferred_array_buffers.deinit();
        _.transferred_message_ports.deinit();
    }
}

/// Immutable serialized snapshot with identity (mirrors SerializedScriptValue).
pub struct SerializedScriptValue {
    pub snapshot_id: u64 = 0,
    pub payload: StructuredCloneBytes,

    pub static fn fromPayload(snapshot_id: u64, payload: StructuredCloneBytes): SerializedScriptValue {
        return SerializedScriptValue {
            snapshot_id: snapshot_id,
            payload: payload,
        };
    }

    pub fn bytes(): []const u8 {
        return _.payload.wire_bytes;
    }

    pub fn equals(other: *const SerializedScriptValue): bool {
        return _.snapshot_id == other.snapshot_id;
    }

    pub fn deinit(*_) {
        _.payload.deinit();
    }
}

pub struct DecodedClone {
    pub graph: CloneGraph,
    pub root: u32 = INVALID_NODE_ID,

    pub fn deinit(*_) {
        _.graph.deinit();
    }
}
