const std = @import("std");
import {
    ObjectFlag, constantFromTag, symbolFromTag, errorKindFromTag,
    typedArrayFromTag, bigIntTypedArrayFromTag, temporalKindFromTag,
    isValidPropertyKey,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";
import { NO_VAL, ValuePool, ReferenceMap, PluginRegistry } from "./value.cp";
import {
    BINARY_MAGIC, MAX_REGEXP_SOURCE_LENGTH, BinTag, ByteReader,
} from "./binary_encoder.cp";

pub struct BinaryDecoderOptions {
    pub depth_limit: usize = 1000,
    pub max_array_length: usize = 1000000,
    pub max_array_buffer_length: usize = 64 * 1024 * 1024,
    pub max_regexp_source_length: usize = MAX_REGEXP_SOURCE_LENGTH,
    pub refs: (*const ReferenceMap)? = null,
    pub plugins: (*const PluginRegistry)? = null,
}

struct DecodedRefSlot {
    ref_id: u32,
    value_id: usize,
}

fn objectFlagFromByte(b: u8): !ObjectFlag {
    if (b == 0) return ObjectFlag.None;
    if (b == 1) return ObjectFlag.NonExtensible;
    if (b == 2) return ObjectFlag.Sealed;
    if (b == 3) return ObjectFlag.Frozen;
    return error.MalformedBinaryType;
}

pub struct BinaryDeserializer {
    pub allocator: std.mem.Allocator,
    pub pool: *ValuePool,
    pub options: BinaryDecoderOptions,
    pub ref_slots: std.ArrayList(DecodedRefSlot) = .empty,

    pub static fn init(allocator: std.mem.Allocator, pool: *ValuePool, options: BinaryDecoderOptions): BinaryDeserializer {
        return BinaryDeserializer{
            allocator: allocator,
            pool: pool,
            options: options,
        };
    }

    pub fn deinit(*_) {
        _.ref_slots.deinit(_.allocator);
    }

    fn registerRef(*_, ref_id: u32, value_id: usize): !void {
        let i: usize = 0;
        while (i < _.ref_slots.items.len) : (i += 1) {
            if (_.ref_slots.items[i].ref_id == ref_id) {
                _.ref_slots.items[i].value_id = value_id;
                return;
            }
        }
        try _.ref_slots.append(_.allocator, DecodedRefSlot{ ref_id: ref_id, value_id: value_id });
    }

    fn lookupRef(ref_id: u32): usize? {
        let i: usize = 0;
        while (i < _.ref_slots.items.len) : (i += 1) {
            if (_.ref_slots.items[i].ref_id == ref_id) return _.ref_slots.items[i].value_id;
        }
        return null;
    }

    pub fn decodeValue(*_, reader: *ByteReader, depth: usize): !usize {
        if (depth > _.options.depth_limit) return error.DepthLimit;
        const raw_tag = try reader.readByte();

        if (raw_tag == @intFromEnum(BinTag.Hole)) {
            return NO_VAL;
        }
        if (raw_tag == @intFromEnum(BinTag.Constant)) {
            const cb = try reader.readByte();
            const c = constantFromTag(cb) ?? return error.MalformedBinaryType;
            return try _.pool.addConstant(_.allocator, c);
        }
        if (raw_tag == @intFromEnum(BinTag.Number)) {
            const num = try reader.readF64();
            return try _.pool.addNumber(_.allocator, num);
        }
        if (raw_tag == @intFromEnum(BinTag.String)) {
            const s = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(s); } }
            return try _.pool.addString(_.allocator, s);
        }
        if (raw_tag == @intFromEnum(BinTag.BigInt)) {
            const s = try reader.readBigIntDecimalAlloc(_.allocator);
            defer { unsafe { _.allocator.free(s); } }
            return try _.pool.addBigInt(_.allocator, s);
        }
        if (raw_tag == @intFromEnum(BinTag.Ref)) {
            const rid = try reader.readU32();
            return _.lookupRef(rid) ?? return error.MissingBinaryRef;
        }
        if (raw_tag == @intFromEnum(BinTag.ExternalRef)) {
            const rid = try reader.readU32();
            const key = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(key); } }
            if (rmap := _.options.refs) {
                if (existing := rmap.getByKey(key)) {
                    try _.registerRef(rid, existing);
                    return existing;
                }
            }
            const vid = try _.pool.addReference(_.allocator, key);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.OpaqueRef)) {
            const rid = try reader.readU32();
            const key = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(key); } }
            const vid = try _.pool.addOpaqueReference(_.allocator, key);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.WKSymbol)) {
            const rid = try reader.readU32();
            const sb = try reader.readByte();
            const sym = symbolFromTag(sb) ?? return error.MalformedBinaryType;
            const vid = try _.pool.addWKSymbol(_.allocator, sym);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Date)) {
            const rid = try reader.readU32();
            const iso = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(iso); } }
            const vid = try _.pool.addDate(_.allocator, iso);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.RegExp)) {
            const rid = try reader.readU32();
            const src = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(src); } }
            if (src.len > _.options.max_regexp_source_length) return error.MalformedBinarySource;
            const flags = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(flags); } }
            const vid = try _.pool.addRegExp(_.allocator, src, flags);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Temporal)) {
            const rid = try reader.readU32();
            const tb = try reader.readByte();
            const tk = temporalKindFromTag(tb) ?? return error.MalformedBinaryType;
            const iso = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(iso); } }
            const vid = try _.pool.addTemporal(_.allocator, tk, iso);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.ArrayBuffer)) {
            const rid = try reader.readU32();
            const blen: usize = @intCast(try reader.readU32());
            if (blen > _.options.max_array_buffer_length) return error.ArrayBufferLengthLimit;
            const raw = try reader.readSlice(blen);
            const vid = try _.pool.addArrayBuffer(_.allocator, raw);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.TypedArray)) {
            const rid = try reader.readU32();
            const tb = try reader.readByte();
            const tag = typedArrayFromTag(tb) ?? return error.UnknownTypedArray;
            const boff: usize = @intCast(try reader.readU32());
            const blen: usize = @intCast(try reader.readU32());
            const buf_id = try _.decodeValue(reader, depth + 1);
            const vid = try _.pool.addTypedArray(_.allocator, tag, buf_id, boff, blen);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.BigIntTypedArray)) {
            const rid = try reader.readU32();
            const tb = try reader.readByte();
            const tag = bigIntTypedArrayFromTag(tb) ?? return error.UnknownTypedArray;
            const boff: usize = @intCast(try reader.readU32());
            const blen: usize = @intCast(try reader.readU32());
            const buf_id = try _.decodeValue(reader, depth + 1);
            const vid = try _.pool.addBigIntTypedArray(_.allocator, tag, buf_id, boff, blen);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.DataView)) {
            const rid = try reader.readU32();
            const boff: usize = @intCast(try reader.readU32());
            const blen: usize = @intCast(try reader.readU32());
            const buf_id = try _.decodeValue(reader, depth + 1);
            const vid = try _.pool.addDataView(_.allocator, buf_id, boff, blen);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Boxed)) {
            const rid = try reader.readU32();
            const inner_id = try _.decodeValue(reader, depth + 1);
            const vid = try _.pool.addBoxed(_.allocator, inner_id);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Promise)) {
            const rid = try reader.readU32();
            const resolved = (try reader.readByte()) != 0;
            const inner_id = try _.decodeValue(reader, depth + 1);
            const vid = try _.pool.addPromise(_.allocator, resolved, inner_id);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Custom)) {
            const rid = try reader.readU32();
            const tag = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(tag); } }
            if (preg := _.options.plugins) {
                if (!preg.has(tag)) return error.MissingPlugin;
            }
            const payload_id = try _.decodeValue(reader, depth + 1);
            const vid = try _.pool.addCustom(_.allocator, tag, payload_id);
            try _.registerRef(rid, vid);
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Array)) {
            const rid = try reader.readU32();
            const flag = try objectFlagFromByte(try reader.readByte());
            const count: usize = @intCast(try reader.readU32());
            if (count > _.options.max_array_length) return error.ArrayLengthLimit;
            const vid = try _.pool.addArray(_.allocator, flag);
            try _.registerRef(rid, vid);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const elem_id = try _.decodeValue(reader, depth + 1);
                try _.pool.arrayPush(_.allocator, vid, elem_id);
            }
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Object) || raw_tag == @intFromEnum(BinTag.NullObject)) {
            const rid = try reader.readU32();
            const flag = try objectFlagFromByte(try reader.readByte());
            const count: usize = @intCast(try reader.readU32());
            const vid = try _.pool.addObject(_.allocator, raw_tag == @intFromEnum(BinTag.NullObject), flag);
            try _.registerRef(rid, vid);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const key = try reader.readStringAlloc(_.allocator);
                defer { unsafe { _.allocator.free(key); } }
                const val_id = try _.decodeValue(reader, depth + 1);
                if (isValidPropertyKey(key)) {
                    try _.pool.objectSet(_.allocator, vid, key, val_id);
                }
            }
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Set)) {
            const rid = try reader.readU32();
            const count: usize = @intCast(try reader.readU32());
            const vid = try _.pool.addSet(_.allocator);
            try _.registerRef(rid, vid);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const elem_id = try _.decodeValue(reader, depth + 1);
                try _.pool.setAdd(_.allocator, vid, elem_id);
            }
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Map)) {
            const rid = try reader.readU32();
            const count: usize = @intCast(try reader.readU32());
            const vid = try _.pool.addMap(_.allocator);
            try _.registerRef(rid, vid);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const kid = try _.decodeValue(reader, depth + 1);
                const val_id = try _.decodeValue(reader, depth + 1);
                try _.pool.mapSet(_.allocator, vid, kid, val_id);
            }
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Error)) {
            const rid = try reader.readU32();
            const ek_byte = try reader.readByte();
            const ek = errorKindFromTag(ek_byte) ?? return error.MalformedBinaryType;
            const name = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(name); } }
            const msg = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(msg); } }
            const vid = try _.pool.addError(_.allocator, ek, name, msg);
            try _.registerRef(rid, vid);
            const pcount: usize = @intCast(try reader.readU32());
            let i: usize = 0;
            while (i < pcount) : (i += 1) {
                const key = try reader.readStringAlloc(_.allocator);
                defer { unsafe { _.allocator.free(key); } }
                const val_id = try _.decodeValue(reader, depth + 1);
                if (isValidPropertyKey(key)) {
                    try _.pool.objectSet(_.allocator, vid, key, val_id);
                }
            }
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.AggregateError)) {
            const rid = try reader.readU32();
            const name = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(name); } }
            const msg = try reader.readStringAlloc(_.allocator);
            defer { unsafe { _.allocator.free(msg); } }
            const vid = try _.pool.addAggregateError(_.allocator, name, msg);
            try _.registerRef(rid, vid);
            const ecount: usize = @intCast(try reader.readU32());
            let i: usize = 0;
            while (i < ecount) : (i += 1) {
                const eid = try _.decodeValue(reader, depth + 1);
                try _.pool.arrayPush(_.allocator, vid, eid);
            }
            const pcount: usize = @intCast(try reader.readU32());
            i = 0;
            while (i < pcount) : (i += 1) {
                const key = try reader.readStringAlloc(_.allocator);
                defer { unsafe { _.allocator.free(key); } }
                const val_id = try _.decodeValue(reader, depth + 1);
                if (isValidPropertyKey(key)) {
                    try _.pool.objectSet(_.allocator, vid, key, val_id);
                }
            }
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Sequence)) {
            const rid = try reader.readU32();
            const count: usize = @intCast(try reader.readU32());
            const vid = try _.pool.addSequence(_.allocator);
            try _.registerRef(rid, vid);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const elem_id = try _.decodeValue(reader, depth + 1);
                try _.pool.arrayPush(_.allocator, vid, elem_id);
            }
            return vid;
        }
        if (raw_tag == @intFromEnum(BinTag.Stream)) {
            const rid = try reader.readU32();
            const is_live = (try reader.readByte()) != 0;
            const count: usize = @intCast(try reader.readU32());
            const vid = try _.pool.addStream(_.allocator, is_live);
            try _.registerRef(rid, vid);
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const elem_id = try _.decodeValue(reader, depth + 1);
                try _.pool.arrayPush(_.allocator, vid, elem_id);
            }
            return vid;
        }
        return error.UnknownBinaryType;
    }

    pub fn deserialize(*_, data: []const u8): !usize {
        if (_.options.depth_limit == 0 || _.options.max_array_length == 0 || _.options.max_array_buffer_length == 0) {
            return error.InvalidBinaryLimit;
        }
        let reader = ByteReader.init(data);
        const magic = try reader.readSlice(4);
        if (!std.mem.eql(u8, magic, &BINARY_MAGIC)) return error.MalformedBinarySource;
        const root_id = try _.decodeValue(&reader, 0);
        const eos = try reader.readByte();
        if (eos != @intFromEnum(BinTag.EndOfStream)) return error.MalformedBinarySource;
        return root_id;
    }
}

pub fn binaryDeserialize(
    allocator: std.mem.Allocator,
    data: []const u8,
    out_pool: *ValuePool,
    options: BinaryDecoderOptions,
): !usize {
    let decoder = BinaryDeserializer.init(allocator, out_pool, options);
    defer decoder.deinit();
    return try decoder.deserialize(data);
}
