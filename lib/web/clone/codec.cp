// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-structured-clone | Synced: 2026-12-03
// WHATWG Structured Clone binary encoder/decoder with full reference graph
// (cyclic & shared references), typed arrays/DataView, and Transferable support.

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    StructuredCloneError,
    WIRE_MAGIC,
    WIRE_VERSION,
    MAX_CLONE_DEPTH,
    INVALID_NODE_ID,
    CloneTag,
    TypedArrayKind,
    CloneValueKind,
    CloneNode,
    CloneGraph,
    TransferredArrayBuffer,
    StructuredCloneBytes,
    DecodedClone,
} from "./types.cp";

struct ByteWriter {
    alloc: std.mem.Allocator,
    buf: OwnedBytes = undefined,

    static fn init(alloc: std.mem.Allocator): ByteWriter {
        return ByteWriter { alloc: alloc, buf: OwnedBytes.init(alloc) };
    }

    fn deinit(*_) {
        _.buf.deinit();
    }

    fn writeU8(*_, v: u8): void! {
        _.buf.appendByte(v) catch return StructuredCloneError.OutOfMemory;
    }

    fn writeU16(*_, v: u16): void! {
        let tmp: [2]u8 = [0, 0];
        std.mem.writeInt(u16, &tmp, v, .little);
        _.buf.appendSlice(tmp[0..]) catch return StructuredCloneError.OutOfMemory;
    }

    fn writeU32(*_, v: u32): void! {
        let tmp: [4]u8 = [0, 0, 0, 0];
        std.mem.writeInt(u32, &tmp, v, .little);
        _.buf.appendSlice(tmp[0..]) catch return StructuredCloneError.OutOfMemory;
    }

    fn writeI32(*_, v: i32): void! {
        let tmp: [4]u8 = [0, 0, 0, 0];
        std.mem.writeInt(i32, &tmp, v, .little);
        _.buf.appendSlice(tmp[0..]) catch return StructuredCloneError.OutOfMemory;
    }

    fn writeU64(*_, v: u64): void! {
        let tmp: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u64, &tmp, v, .little);
        _.buf.appendSlice(tmp[0..]) catch return StructuredCloneError.OutOfMemory;
    }

    fn writeI64(*_, v: i64): void! {
        let tmp: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(i64, &tmp, v, .little);
        _.buf.appendSlice(tmp[0..]) catch return StructuredCloneError.OutOfMemory;
    }

    fn writeF64(*_, v: f64): void! {
        const bits: u64 = @bitCast(v);
        _.writeU64(bits)?;
    }

    fn writeBytes(*_, data: []const u8): void! {
        _.writeU32(@intCast(data.len))?;
        if (data.len > 0) {
            _.buf.appendSlice(data) catch return StructuredCloneError.OutOfMemory;
        }
    }

    fn toOwnedSlice(*_): []u8! {
        return _.buf.toOwnedSlice() catch return StructuredCloneError.OutOfMemory;
    }
}

struct ByteReader {
    data: []const u8,
    pos: usize = 0,

    static fn init(data: []const u8): ByteReader {
        return ByteReader { data: data, pos: 0 };
    }

    fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    fn readU8(*_): u8! {
        if (_.remaining() < 1) return StructuredCloneError.UnexpectedEof;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16(*_): u16! {
        if (_.remaining() < 2) return StructuredCloneError.UnexpectedEof;
        const v = std.mem.readInt(u16, _.data[_.pos .. _.pos + 2][0..2], .little);
        _.pos += 2;
        return v;
    }

    fn readU32(*_): u32! {
        if (_.remaining() < 4) return StructuredCloneError.UnexpectedEof;
        const v = std.mem.readInt(u32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readI32(*_): i32! {
        if (_.remaining() < 4) return StructuredCloneError.UnexpectedEof;
        const v = std.mem.readInt(i32, _.data[_.pos .. _.pos + 4][0..4], .little);
        _.pos += 4;
        return v;
    }

    fn readU64(*_): u64! {
        if (_.remaining() < 8) return StructuredCloneError.UnexpectedEof;
        const v = std.mem.readInt(u64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readI64(*_): i64! {
        if (_.remaining() < 8) return StructuredCloneError.UnexpectedEof;
        const v = std.mem.readInt(i64, _.data[_.pos .. _.pos + 8][0..8], .little);
        _.pos += 8;
        return v;
    }

    fn readF64(*_): f64! {
        const bits = _.readU64()?;
        return @bitCast(bits);
    }

    fn readBytesSlice(*_): []const u8! {
        const len: usize = @intCast(_.readU32()?);
        if (_.remaining() < len) return StructuredCloneError.UnexpectedEof;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }
}

struct TransferBinding {
    node_id: u32,
    transfer_id: u32,
    captured: bool = false,
}

struct EncoderState {
    alloc: std.mem.Allocator,
    graph: *const CloneGraph,
    writer: ByteWriter,
    ref_ids: []u32,
    next_ref_id: u32 = 0,
    transfers: ManagedVec<TransferBinding> = undefined,
    captured_buffers: ManagedVec<TransferredArrayBuffer> = undefined,

    fn findTransfer(*_, node_id: u32): (*TransferBinding)? {
        let i: usize = 0;
        while (i < _.transfers.items.len) : (i += 1) {
            if (_.transfers.items[i].node_id == node_id) {
                return &_.transfers.items[i];
            }
        }
        return null;
    }

    fn captureTransfer(*_, binding: *TransferBinding, bytes: []const u8): void! {
        if (binding.captured) return;
        let dup: []u8 = [];
        if (bytes.len > 0) {
            dup = unsafe { _.alloc.dupe(u8, bytes) } catch return StructuredCloneError.OutOfMemory;
        }
        _.captured_buffers.push(TransferredArrayBuffer {
            transfer_id: binding.transfer_id,
            bytes: dup,
        }) catch {
            if (dup.len > 0) {
                unsafe {
                    _.alloc.free(dup);
                }
            }
            return StructuredCloneError.OutOfMemory;
        };
        binding.captured = true;
    }

    fn encodeNode(*_, node_id: u32, depth: usize): void! {
        if (depth > MAX_CLONE_DEPTH) return StructuredCloneError.DepthLimitExceeded;
        const node = _.graph.getNode(node_id)?;

        // Check if this object was already serialized (cyclic or shared reference).
        if (node.kind.isReferenceTrackable()) {
            const existing = _.ref_ids[node_id];
            if (existing != INVALID_NODE_ID) {
                _.writer.writeU8(@intFromEnum(CloneTag.ObjectReference))?;
                _.writer.writeU32(existing)?;
                return;
            }
        }

        switch (node.kind) {
            CloneValueKind.Undefined => {
                _.writer.writeU8(@intFromEnum(CloneTag.Undefined))?;
            },
            CloneValueKind.Null => {
                _.writer.writeU8(@intFromEnum(CloneTag.Null))?;
            },
            CloneValueKind.Bool => {
                if (node.bool_val) {
                    _.writer.writeU8(@intFromEnum(CloneTag.BoolTrue))?;
                } else {
                    _.writer.writeU8(@intFromEnum(CloneTag.BoolFalse))?;
                }
            },
            CloneValueKind.Int32 => {
                _.writer.writeU8(@intFromEnum(CloneTag.Int32))?;
                _.writer.writeI32(node.i32_val)?;
            },
            CloneValueKind.Float64 => {
                _.writer.writeU8(@intFromEnum(CloneTag.Float64))?;
                _.writer.writeF64(node.f64_val)?;
            },
            CloneValueKind.BigInt => {
                _.writer.writeU8(@intFromEnum(CloneTag.BigInt))?;
                _.writer.writeU8(if (node.bigint_negative) 1 else 0)?;
                _.writer.writeBytes(node.bytes)?;
            },
            CloneValueKind.String => {
                _.writer.writeU8(@intFromEnum(CloneTag.String))?;
                _.writer.writeBytes(node.bytes)?;
            },
            CloneValueKind.Date => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.Date))?;
                _.writer.writeF64(node.f64_val)?;
            },
            CloneValueKind.RegExp => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.RegExp))?;
                _.writer.writeBytes(node.bytes)?;
                _.writer.writeBytes(node.aux_bytes)?;
            },
            CloneValueKind.ArrayBuffer => {
                if (node.detached) {
                    return StructuredCloneError.DetachedBufferError;
                }
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                if (binding := _.findTransfer(node_id)) {
                    _.captureTransfer(binding, node.bytes)?;
                    _.writer.writeU8(@intFromEnum(CloneTag.TransferredArrayBuffer))?;
                    _.writer.writeU32(binding.transfer_id)?;
                } else {
                    _.writer.writeU8(@intFromEnum(CloneTag.ArrayBuffer))?;
                    _.writer.writeBytes(node.bytes)?;
                }
            },
            CloneValueKind.TypedArray => {
                const buf = _.graph.getNode(node.buffer_node)?;
                if (buf.kind != CloneValueKind.ArrayBuffer) {
                    return StructuredCloneError.DataCloneError;
                }
                if (buf.detached) {
                    return StructuredCloneError.DetachedBufferError;
                }
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.TypedArray))?;
                _.writer.writeU8(@intFromEnum(node.typed_array_kind))?;
                _.writer.writeU64(@intCast(node.byte_offset))?;
                _.writer.writeU64(@intCast(node.byte_length))?;
                _.encodeNode(node.buffer_node, depth + 1)?;
            },
            CloneValueKind.DataView => {
                const buf = _.graph.getNode(node.buffer_node)?;
                if (buf.kind != CloneValueKind.ArrayBuffer) {
                    return StructuredCloneError.DataCloneError;
                }
                if (buf.detached) {
                    return StructuredCloneError.DetachedBufferError;
                }
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.DataView))?;
                _.writer.writeU64(@intCast(node.byte_offset))?;
                _.writer.writeU64(@intCast(node.byte_length))?;
                _.encodeNode(node.buffer_node, depth + 1)?;
            },
            CloneValueKind.Array => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.Array))?;
                _.writer.writeU32(@intCast(node.list_items.items.len))?;
                let i: usize = 0;
                while (i < node.list_items.items.len) : (i += 1) {
                    _.encodeNode(node.list_items.items[i], depth + 1)?;
                }
            },
            CloneValueKind.Object => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.Object))?;
                _.writer.writeU32(@intCast(node.obj_props.items.len))?;
                let i: usize = 0;
                while (i < node.obj_props.items.len) : (i += 1) {
                    _.writer.writeBytes(node.obj_props.items[i].key)?;
                    _.encodeNode(node.obj_props.items[i].value_node, depth + 1)?;
                }
            },
            CloneValueKind.Map => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.Map))?;
                _.writer.writeU32(@intCast(node.map_entries.items.len))?;
                let i: usize = 0;
                while (i < node.map_entries.items.len) : (i += 1) {
                    _.encodeNode(node.map_entries.items[i].key_node, depth + 1)?;
                    _.encodeNode(node.map_entries.items[i].value_node, depth + 1)?;
                }
            },
            CloneValueKind.Set => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.Set))?;
                _.writer.writeU32(@intCast(node.list_items.items.len))?;
                let i: usize = 0;
                while (i < node.list_items.items.len) : (i += 1) {
                    _.encodeNode(node.list_items.items[i], depth + 1)?;
                }
            },
            CloneValueKind.Error => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.Error))?;
                _.writer.writeBytes(node.bytes)?;
                _.writer.writeBytes(node.aux_bytes)?;
                _.writer.writeBytes(node.extra_bytes)?;
            },
            CloneValueKind.Blob => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.Blob))?;
                _.writer.writeU64(node.logical_size)?;
                _.writer.writeBytes(node.aux_bytes)?;
                _.writer.writeBytes(node.bytes)?;
            },
            CloneValueKind.File => {
                _.ref_ids[node_id] = _.next_ref_id;
                _.next_ref_id += 1;
                _.writer.writeU8(@intFromEnum(CloneTag.File))?;
                _.writer.writeU64(node.logical_size)?;
                _.writer.writeI64(node.timestamp_ms)?;
                _.writer.writeBytes(node.extra_bytes)?;
                _.writer.writeBytes(node.aux_bytes)?;
                _.writer.writeBytes(node.bytes)?;
            },
            CloneValueKind.NonCloneable => {
                return StructuredCloneError.DataCloneError;
            },
        }
    }
}

/// Serialize a root node in `graph` to WHATWG Structured Clone wire bytes.
/// Any ArrayBuffer listed in `transfer_list` is moved into the output payload
/// and detached in `graph` upon successful serialization.
pub fn structuredSerialize(
    alloc: std.mem.Allocator,
    graph: *CloneGraph,
    root_id: u32,
    transfer_list: []const u32,
): StructuredCloneBytes! {
    const node_count = graph.nodes.items.len;
    if (root_id >= node_count) return StructuredCloneError.InvalidReference;

    let ref_ids = ManagedVec<u32>.init(alloc);
    ref_ids.reserve(node_count) catch return StructuredCloneError.OutOfMemory;
    let idx: usize = 0;
    while (idx < node_count) : (idx += 1) {
        ref_ids.push(INVALID_NODE_ID) catch return StructuredCloneError.OutOfMemory;
    }

    let state = EncoderState {
        alloc: alloc,
        graph: graph,
        writer: ByteWriter.init(alloc),
        ref_ids: ref_ids.asMutSlice(),
        next_ref_id: 0,
        transfers: ManagedVec<TransferBinding>.init(alloc),
        captured_buffers: ManagedVec<TransferredArrayBuffer>.init(alloc),
    };
    defer state.writer.deinit();
    defer state.transfers.deinit();
    errdefer {
        let j: usize = 0;
        while (j < state.captured_buffers.items.len) : (j += 1) {
            state.captured_buffers.items[j].deinit(alloc);
        }
        state.captured_buffers.deinit();
    }

    // Validate transfer list: no duplicates, must be non-detached ArrayBuffer.
    let t: usize = 0;
    while (t < transfer_list.len) : (t += 1) {
        const tid = transfer_list[t];
        const tnode = graph.getNode(tid)?;
        if (tnode.kind != CloneValueKind.ArrayBuffer) {
            return StructuredCloneError.DataCloneError;
        }
        if (tnode.detached) {
            return StructuredCloneError.DetachedBufferError;
        }
        if (state.findTransfer(tid) != null) {
            return StructuredCloneError.DuplicateTransfer;
        }
        state.transfers.push(TransferBinding {
            node_id: tid,
            transfer_id: @intCast(t),
            captured: false,
        }) catch return StructuredCloneError.OutOfMemory;
    }

    // Write wire header: Magic ("CPSC") + Version (u16) + Flags (u16)
    state.writer.writeU8(WIRE_MAGIC[0])?;
    state.writer.writeU8(WIRE_MAGIC[1])?;
    state.writer.writeU8(WIRE_MAGIC[2])?;
    state.writer.writeU8(WIRE_MAGIC[3])?;
    state.writer.writeU16(WIRE_VERSION)?;
    state.writer.writeU16(0)?;

    state.encodeNode(root_id, 0)?;

    // Capture any listed transferables not directly reachable from root (per WHATWG spec,
    // all items in transfer list are detached on success).
    let ti: usize = 0;
    while (ti < state.transfers.items.len) : (ti += 1) {
        if (!state.transfers.items[ti].captured) {
            const tnode = graph.getNode(state.transfers.items[ti].node_id)?;
            state.captureTransfer(&state.transfers.items[ti], tnode.bytes)?;
        }
    }

    const wire_bytes = state.writer.toOwnedSlice()?;

    // Detach all transferred ArrayBuffers in source graph now that serialization succeeded.
    let di: usize = 0;
    while (di < transfer_list.len) : (di += 1) {
        graph.detachArrayBuffer(transfer_list[di])?;
    }

    return StructuredCloneBytes {
        alloc: alloc,
        wire_bytes: wire_bytes,
        transferred_array_buffers: state.captured_buffers,
        transferred_message_ports: ManagedVec<u64>.init(alloc),
    };
}

struct DecoderState {
    alloc: std.mem.Allocator,
    reader: ByteReader,
    payload: *const StructuredCloneBytes,
    graph: CloneGraph,
    ref_table: ManagedVec<u32> = undefined,

    fn registerRef(*_, node_id: u32): void! {
        _.ref_table.push(node_id) catch return StructuredCloneError.OutOfMemory;
    }

    fn findTransferredBytes(transfer_id: u32): ([]const u8)! {
        let i: usize = 0;
        while (i < _.payload.transferred_array_buffers.items.len) : (i += 1) {
            if (_.payload.transferred_array_buffers.items[i].transfer_id == transfer_id) {
                return _.payload.transferred_array_buffers.items[i].bytes;
            }
        }
        return StructuredCloneError.TransferNotFound;
    }

    fn decodeNode(*_, depth: usize): u32! {
        if (depth > MAX_CLONE_DEPTH) return StructuredCloneError.DepthLimitExceeded;
        const tag_byte = _.reader.readU8()?;

        if (tag_byte == @intFromEnum(CloneTag.ObjectReference)) {
            const ref_id = _.reader.readU32()?;
            if (ref_id >= _.ref_table.items.len) {
                return StructuredCloneError.InvalidReference;
            }
            return _.ref_table.items[ref_id];
        }
        if (tag_byte == @intFromEnum(CloneTag.Undefined)) {
            return _.graph.addUndefined();
        }
        if (tag_byte == @intFromEnum(CloneTag.Null)) {
            return _.graph.addNull();
        }
        if (tag_byte == @intFromEnum(CloneTag.BoolFalse)) {
            return _.graph.addBool(false);
        }
        if (tag_byte == @intFromEnum(CloneTag.BoolTrue)) {
            return _.graph.addBool(true);
        }
        if (tag_byte == @intFromEnum(CloneTag.Int32)) {
            const v = _.reader.readI32()?;
            return _.graph.addInt32(v);
        }
        if (tag_byte == @intFromEnum(CloneTag.Float64)) {
            const v = _.reader.readF64()?;
            return _.graph.addFloat64(v);
        }
        if (tag_byte == @intFromEnum(CloneTag.BigInt)) {
            const neg_byte = _.reader.readU8()?;
            const mag = _.reader.readBytesSlice()?;
            return _.graph.addBigInt(neg_byte != 0, mag);
        }
        if (tag_byte == @intFromEnum(CloneTag.String)) {
            const s = _.reader.readBytesSlice()?;
            return _.graph.addString(s);
        }
        if (tag_byte == @intFromEnum(CloneTag.Date)) {
            const ms = _.reader.readF64()?;
            const id = _.graph.addDate(ms)?;
            _.registerRef(id)?;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.RegExp)) {
            const pattern = _.reader.readBytesSlice()?;
            const flags = _.reader.readBytesSlice()?;
            const id = _.graph.addRegExp(pattern, flags)?;
            _.registerRef(id)?;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.ArrayBuffer)) {
            const data = _.reader.readBytesSlice()?;
            const id = _.graph.addArrayBuffer(data)?;
            _.registerRef(id)?;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.TransferredArrayBuffer)) {
            const transfer_id = _.reader.readU32()?;
            const bytes = _.findTransferredBytes(transfer_id)?;
            const id = _.graph.addArrayBuffer(bytes)?;
            _.registerRef(id)?;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.TypedArray)) {
            const kind_byte = _.reader.readU8()?;
            const kind = TypedArrayKind.fromByte(kind_byte)?;
            const byte_offset: usize = @intCast(_.reader.readU64()?);
            const byte_length: usize = @intCast(_.reader.readU64()?);
            const elem_size = kind.elementSize();
            if (byte_offset % elem_size != 0 || byte_length % elem_size != 0) {
                return StructuredCloneError.InvalidBounds;
            }
            // Pre-allocate and register ref BEFORE decoding backing buffer.
            const id: u32 = @intCast(_.graph.nodes.items.len);
            let ta_init = CloneNode.init(_.alloc, CloneValueKind.TypedArray);
            ta_init.typed_array_kind = kind;
            ta_init.buffer_node = INVALID_NODE_ID;
            ta_init.byte_offset = byte_offset;
            ta_init.byte_length = byte_length;
            _.graph.nodes.push(ta_init) catch return StructuredCloneError.OutOfMemory;
            _.registerRef(id)?;

            const buf_id = _.decodeNode(depth + 1)?;
            const buf_node = _.graph.getNode(buf_id)?;
            if (buf_node.kind != CloneValueKind.ArrayBuffer) {
                return StructuredCloneError.InvalidWireFormat;
            }
            if (byte_offset > buf_node.bytes.len || byte_length > buf_node.bytes.len - byte_offset) {
                return StructuredCloneError.InvalidBounds;
            }
            let ta_node = _.graph.getNodeMut(id)?;
            ta_node.buffer_node = buf_id;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.DataView)) {
            const byte_offset: usize = @intCast(_.reader.readU64()?);
            const byte_length: usize = @intCast(_.reader.readU64()?);
            const id: u32 = @intCast(_.graph.nodes.items.len);
            let dv_init = CloneNode.init(_.alloc, CloneValueKind.DataView);
            dv_init.buffer_node = INVALID_NODE_ID;
            dv_init.byte_offset = byte_offset;
            dv_init.byte_length = byte_length;
            _.graph.nodes.push(dv_init) catch return StructuredCloneError.OutOfMemory;
            _.registerRef(id)?;

            const buf_id = _.decodeNode(depth + 1)?;
            const buf_node = _.graph.getNode(buf_id)?;
            if (buf_node.kind != CloneValueKind.ArrayBuffer) {
                return StructuredCloneError.InvalidWireFormat;
            }
            if (byte_offset > buf_node.bytes.len || byte_length > buf_node.bytes.len - byte_offset) {
                return StructuredCloneError.InvalidBounds;
            }
            let dv_node = _.graph.getNodeMut(id)?;
            dv_node.buffer_node = buf_id;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.Array)) {
            const count = _.reader.readU32()?;
            // Pre-create and register ref BEFORE decoding elements for cycle support.
            const id = _.graph.addArray()?;
            _.registerRef(id)?;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const elem_id = _.decodeNode(depth + 1)?;
                _.graph.arrayPush(id, elem_id)?;
            }
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.Object)) {
            const count = _.reader.readU32()?;
            const id = _.graph.addObject()?;
            _.registerRef(id)?;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const key = _.reader.readBytesSlice()?;
                const val_id = _.decodeNode(depth + 1)?;
                _.graph.objectSet(id, key, val_id)?;
            }
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.Map)) {
            const count = _.reader.readU32()?;
            const id = _.graph.addMap()?;
            _.registerRef(id)?;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const k_id = _.decodeNode(depth + 1)?;
                const v_id = _.decodeNode(depth + 1)?;
                _.graph.mapSet(id, k_id, v_id)?;
            }
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.Set)) {
            const count = _.reader.readU32()?;
            const id = _.graph.addSet()?;
            _.registerRef(id)?;
            let i: u32 = 0;
            while (i < count) : (i += 1) {
                const elem_id = _.decodeNode(depth + 1)?;
                _.graph.setAdd(id, elem_id)?;
            }
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.Error)) {
            const name = _.reader.readBytesSlice()?;
            const message = _.reader.readBytesSlice()?;
            const stack = _.reader.readBytesSlice()?;
            const id = _.graph.addError(name, message, stack)?;
            _.registerRef(id)?;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.Blob)) {
            const logical_size = _.reader.readU64()?;
            const mime = _.reader.readBytesSlice()?;
            const data = _.reader.readBytesSlice()?;
            const id = _.graph.addBlob(mime, logical_size, data)?;
            _.registerRef(id)?;
            return id;
        }
        if (tag_byte == @intFromEnum(CloneTag.File)) {
            const logical_size = _.reader.readU64()?;
            const last_modified = _.reader.readI64()?;
            const fname = _.reader.readBytesSlice()?;
            const mime = _.reader.readBytesSlice()?;
            const data = _.reader.readBytesSlice()?;
            const id = _.graph.addFile(fname, mime, logical_size, last_modified, data)?;
            _.registerRef(id)?;
            return id;
        }
        return StructuredCloneError.InvalidTag;
    }
}

/// Deserialize a `StructuredCloneBytes` payload into an independent `CloneGraph`.
pub fn structuredDeserialize(
    alloc: std.mem.Allocator,
    payload: *const StructuredCloneBytes,
): DecodedClone! {
    let state = DecoderState {
        alloc: alloc,
        reader: ByteReader.init(payload.wire_bytes),
        payload: payload,
        graph: CloneGraph.init(alloc),
        ref_table: ManagedVec<u32>.init(alloc),
    };
    defer state.ref_table.deinit();
    errdefer state.graph.deinit();

    // Validate header: Magic + Version + Flags
    if (state.reader.remaining() < 8) return StructuredCloneError.InvalidWireFormat;
    const m0 = state.reader.readU8()?;
    const m1 = state.reader.readU8()?;
    const m2 = state.reader.readU8()?;
    const m3 = state.reader.readU8()?;
    if (m0 != WIRE_MAGIC[0] || m1 != WIRE_MAGIC[1] || m2 != WIRE_MAGIC[2] || m3 != WIRE_MAGIC[3]) {
        return StructuredCloneError.InvalidWireFormat;
    }
    const version = state.reader.readU16()?;
    if (version != WIRE_VERSION) {
        return StructuredCloneError.UnsupportedVersion;
    }
    const _flags = state.reader.readU16()?;
    * = _flags;

    const root = state.decodeNode(0)?;
    if (state.reader.remaining() != 0) {
        return StructuredCloneError.InvalidWireFormat;
    }

    return DecodedClone {
        graph: state.graph,
        root: root,
    };
}

/// Convenience one-shot WHATWG `structuredClone(value, { transfer })`.
pub fn structuredClone(
    alloc: std.mem.Allocator,
    graph: *CloneGraph,
    root_id: u32,
    transfer_list: []const u32,
): DecodedClone! {
    let payload = structuredSerialize(alloc, graph, root_id, transfer_list)?;
    defer payload.deinit();
    return structuredDeserialize(alloc, &payload);
}
