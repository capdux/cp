// packages/asn1js/src/primitives.cp
// Primitive ASN.1 types: Primitive, EndOfContent, Null, Boolean, Integer, Enumerated,
// ObjectIdentifier, RelativeObjectIdentifier, and their Local*ValueBlock counterparts.

const std = @import("std");
import { isDigit, isSpace } from "cap:ascii";
import {
    TAG_CLASS_UNIVERSAL, TAG_END_OF_CONTENT, TAG_BOOLEAN, TAG_INTEGER, TAG_NULL,
    TAG_OBJECT_IDENTIFIER, TAG_ENUMERATED, TAG_RELATIVE_OID, MAX_SAFE_SID,
    U8List, Asn1Error, ViewWriter, bytesToHex, checkBufferParams, decodeBase128,
    encodeBase128, isMinimalSignedInt, bytesToSignedI64, signedI64ToBytes,
    bytesToBigIntDecimal, bigIntDecimalToBytes,
} from "./common.cp";
import { checkPrimitiveEncoding } from "./der.cp";
import { ParseContext, LocalBaseBlock, HexBlock, LocalIdentificationBlock, LocalLengthBlock, writeDefiniteTlv } from "./blocks.cp";

type SidList = std.ArrayListUnmanaged(LocalSidValueBlock);
type U128List = std.ArrayListUnmanaged(u128);

// ============================================================================
// Primitive, EndOfContent, Null
// ============================================================================

pub struct LocalPrimitiveValueBlock {
    hex: HexBlock = HexBlock{ is_hex_only: true },
    pub static fn init(): LocalPrimitiveValueBlock { return LocalPrimitiveValueBlock{}; }
    pub static fn blockName(): string { return "PrimitiveValueBlock"; }
    pub static fn initWithBytes(alloc: std.mem.Allocator, data: []const u8): LocalPrimitiveValueBlock! {
        return LocalPrimitiveValueBlock{ hex: try HexBlock.initWithBytes(alloc, data, true) };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hex.deinit(alloc); }
}

pub struct Primitive {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock{},
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalPrimitiveValueBlock = LocalPrimitiveValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn init(): Primitive { return Primitive{}; }
    pub static fn blockName(): string { return "PRIMITIVE"; }
    pub static fn initTagged(alloc: std.mem.Allocator, tag_class: i32, tag_number: i64, value_hex: []const u8): Primitive! {
        return Primitive{
            id_block: LocalIdentificationBlock.initWithTag(tag_class, tag_number, false),
            value_block: try LocalPrimitiveValueBlock.initWithBytes(alloc, value_hex),
        };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize): isize! {
        const eff_len: isize = if (_.len_block.is_indefinite_form) input_length else @intCast(_.len_block.length);
        const roff = try _.value_block.hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.base.error_msg = _.value_block.hex.base.error_msg; return -1; }
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        if (_.value_block.hex.base.error_msg.len == 0) _.base.block_length += _.value_block.hex.base.block_length;
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        _.value_block.hex.is_hex_only = true;
        const val_buf = try _.value_block.hex.toBER(alloc, size_only);
        defer { unsafe { alloc.free(val_buf); } }
        try writeDefiniteTlv(alloc, *_.id_block, *_.len_block, val_buf, size_only, writer);
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const hx = try bytesToHex(alloc, _.value_block.hex.value_hex_view);
        defer { unsafe { alloc.free(hx); } }
        return std.fmt.allocPrint(alloc, "PRIMITIVE : {s}", .{ hx });
    }
}

pub struct LocalEndOfContentValueBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    pub static fn init(): LocalEndOfContentValueBlock { return LocalEndOfContentValueBlock{}; }
    pub static fn blockName(): string { return "EndOfContentValueBlock"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); }
    pub fn fromBER(input_offset: isize): isize { return input_offset; }
    pub fn toBER(alloc: std.mem.Allocator): ([]u8)! { return unsafe { alloc.alloc(u8, 0) }; }
}

pub struct EndOfContent {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_END_OF_CONTENT, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalEndOfContentValueBlock = LocalEndOfContentValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn init(): EndOfContent { return EndOfContent{}; }
    pub static fn blockName(): string { return "EndOfContent"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc); }
    pub fn fromBER(*_, input_offset: isize): isize {
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        return _.value_block.fromBER(input_offset);
    }
    pub fn toBER(alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        * = size_only;
        let out = try unsafe { alloc.alloc(u8, 2) };
        out[0] = 0; out[1] = 0;
        return out;
    }
    pub fn toBERWithWriter(alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const buf = try _.toBER(alloc, size_only);
        defer { unsafe { alloc.free(buf); } }
        try writer.write(alloc, buf);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return unsafe { alloc.dupe(u8, "EndOfContent : ") }; }
}

pub struct Null {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_NULL, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn init(): Null { return Null{}; }
    pub static fn blockName(): string { return "NULL"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        if (ctx := context) {
            if (ctx.isDer()) {
                if (!checkBufferParams(*_.base.error_msg, input_buffer, input_offset, input_length)) return -1;
                const u_off: usize = @intCast(input_offset);
                const u_len: usize = @intCast(input_length);
                if (issue := checkPrimitiveEncoding(5, false, input_buffer[u_off..(u_off + u_len)])) {
                    _.base.error_msg = ctx.reportIssue(issue);
                    return -1;
                }
            }
        }
        if (_.len_block.length > 0) try _.base.addWarning(alloc, "Non-zero length of value block for Null type");
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        const u_off: usize = @intCast(input_offset);
        const u_len: usize = @intCast(input_length);
        _.base.block_length += u_len;
        if (u_off + u_len > input_buffer.len) {
            _.base.error_msg = "End of input reached before message was fully decoded (inconsistent offset and length values)";
            return -1;
        }
        return @intCast(u_off + u_len);
    }

    pub fn toBER(alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let ret = try unsafe { alloc.alloc(u8, 2) };
        ret[0] = if (size_only) 0 else 0x05;
        ret[1] = 0x00;
        return ret;
    }
    pub fn toBERWithWriter(alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const ret = try _.toBER(alloc, size_only);
        defer { unsafe { alloc.free(ret); } }
        try writer.write(alloc, ret);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return unsafe { alloc.dupe(u8, "NULL") }; }
}

// ============================================================================
// Boolean
// ============================================================================

pub struct LocalBooleanValueBlock {
    hex: HexBlock = HexBlock{ is_hex_only: true },
    pub static fn initEmpty(): LocalBooleanValueBlock { return LocalBooleanValueBlock{}; }
    pub static fn blockName(): string { return "BooleanValueBlock"; }
    pub static fn init(alloc: std.mem.Allocator, val: bool): LocalBooleanValueBlock! {
        const raw: [1]u8 = [if (val) @as(u8, 0xFF) else @as(u8, 0x00)];
        return LocalBooleanValueBlock{ hex: try HexBlock.initWithBytes(alloc, raw[0..], true) };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hex.deinit(alloc); }
    pub fn getValue(): bool { for (octet of _.hex.value_hex_view) { if (octet > 0) return true; } return false; }
    pub fn setValue(*_, alloc: std.mem.Allocator, val: bool): void! {
        const raw: [1]u8 = [if (val) @as(u8, 0xFF) else @as(u8, 0x00)];
        try _.hex.setValueHex(alloc, raw[0..]);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        if (!checkBufferParams(*_.hex.base.error_msg, input_buffer, input_offset, input_length)) return -1;
        const u_off: usize = @intCast(input_offset);
        const u_len: usize = @intCast(input_length);
        try _.hex.setValueHex(alloc, input_buffer[u_off..(u_off + u_len)]);
        if (ctx := context) {
            if (ctx.isDer()) {
                if (issue := checkPrimitiveEncoding(1, false, _.hex.value_hex_view)) {
                    _.hex.base.error_msg = ctx.reportIssue(issue);
                    return -1;
                }
            }
        }
        if (u_len > 1) try _.hex.base.addWarning(alloc, "Boolean value encoded in more then 1 octet");
        _.hex.is_hex_only = true;
        if (u_len > 1 && !isMinimalSignedInt(_.hex.value_hex_view)) try _.hex.base.addWarning(alloc, "Needlessly long format");
        _.hex.base.block_length = u_len;
        return @intCast(u_off + u_len);
    }

    pub fn toBER(alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.hex.value_hex_view.len == 0) { let out = try unsafe { alloc.alloc(u8, 1) }; out[0] = 0; return out; }
        if (size_only) { let out = try unsafe { alloc.alloc(u8, _.hex.value_hex_view.len) }; @memset(out, 0); return out; }
        return unsafe { alloc.dupe(u8, _.hex.value_hex_view) };
    }
}

pub struct Boolean {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_BOOLEAN, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalBooleanValueBlock = LocalBooleanValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn initEmpty(): Boolean { return Boolean{}; }
    pub static fn blockName(): string { return "BOOLEAN"; }
    pub static fn init(alloc: std.mem.Allocator, val: bool): Boolean! { return Boolean{ value_block: try LocalBooleanValueBlock.init(alloc, val) }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc); }
    pub fn getValue(): bool { return _.value_block.getValue(); }
    pub fn setValue(*_, alloc: std.mem.Allocator, val: bool): void! { try _.value_block.setValue(alloc, val); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        const eff_len: isize = if (_.len_block.is_indefinite_form) input_length else @intCast(_.len_block.length);
        const roff = try _.value_block.fromBER(alloc, input_buffer, input_offset, eff_len, context);
        if (roff == -1) { _.base.error_msg = _.value_block.hex.base.error_msg; return -1; }
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        if (_.value_block.hex.base.error_msg.len == 0) _.base.block_length += _.value_block.hex.base.block_length;
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const val_buf = try _.value_block.toBER(alloc, size_only);
        defer { unsafe { alloc.free(val_buf); } }
        try writeDefiniteTlv(alloc, *_.id_block, *_.len_block, val_buf, size_only, writer);
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "BOOLEAN : {s}", .{ if (_.getValue()) "true" else "false" });
    }
}

// ============================================================================
// Integer & Enumerated
// ============================================================================

pub struct LocalIntegerValueBlock {
    hex: HexBlock = HexBlock{},
    value_dec: i64 = 0,

    pub static fn initEmpty(): LocalIntegerValueBlock { return LocalIntegerValueBlock{}; }
    pub static fn blockName(): string { return "IntegerValueBlock"; }
    pub static fn initDec(alloc: std.mem.Allocator, value: i64): LocalIntegerValueBlock! {
        let blk = LocalIntegerValueBlock{};
        try blk.setValueDec(alloc, value);
        return blk;
    }
    pub static fn initHex(alloc: std.mem.Allocator, value_hex: []const u8): LocalIntegerValueBlock! {
        let blk = LocalIntegerValueBlock{};
        try blk.hex.setValueHex(alloc, value_hex);
        try blk.syncFromHex(alloc);
        return blk;
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hex.deinit(alloc); }

    pub fn syncFromHex(*_, alloc: std.mem.Allocator): void! {
        const view = _.hex.value_hex_view;
        if (view.len > 8) {
            try _.hex.base.addWarning(alloc, "Too big Integer for decoding, hex only");
            _.hex.is_hex_only = true;
            _.value_dec = 0;
        } else {
            _.hex.is_hex_only = false;
            if (view.len > 0) {
                if (!isMinimalSignedInt(view)) try _.hex.base.addWarning(alloc, "Needlessly long format");
                _.value_dec = bytesToSignedI64(view) orelse 0;
            } else { _.value_dec = 0; }
        }
    }

    pub fn setValueDec(*_, alloc: std.mem.Allocator, v: i64): void! {
        const encoded = try signedI64ToBytes(alloc, v);
        defer { unsafe { alloc.free(encoded); } }
        try _.hex.setValueHex(alloc, encoded);
        _.hex.is_hex_only = false;
        _.value_dec = v;
    }

    pub fn fromDER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, expected_length: usize): isize! {
        const offset = try _.fromBER(alloc, input_buffer, input_offset, input_length, null);
        if (offset == -1) return -1;
        const view = _.hex.value_hex_view;
        if (view.len >= 2 && view[0] == 0 && (view[1] & 0x80) != 0) {
            const stripped = try unsafe { alloc.dupe(u8, view[1..]) };
            defer { unsafe { alloc.free(stripped); } }
            try _.hex.setValueHex(alloc, stripped);
        } else if (expected_length != 0 && view.len < expected_length) {
            let target_len = expected_length;
            if (target_len - view.len > 1) target_len = view.len + 1;
            const diff = target_len - view.len;
            if (diff < view.len) {
                const sub = try unsafe { alloc.dupe(u8, view[diff..]) };
                defer { unsafe { alloc.free(sub); } }
                try _.hex.setValueHex(alloc, sub);
            }
        }
        return offset;
    }

    pub fn toDER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        const view = _.hex.value_hex_view;
        if (view.len > 0 && (view[0] & 0x80) != 0) {
            let updated = try unsafe { alloc.alloc(u8, view.len + 1) };
            defer { unsafe { alloc.free(updated); } }
            updated[0] = 0;
            @memcpy(updated[1..], view);
            try _.hex.setValueHex(alloc, updated);
        } else if (view.len >= 2 && view[0] == 0 && (view[1] & 0x80) == 0) {
            const stripped = try unsafe { alloc.dupe(u8, view[1..]) };
            defer { unsafe { alloc.free(stripped); } }
            try _.hex.setValueHex(alloc, stripped);
        }
        return _.toBER(alloc, size_only);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        const roff = try _.hex.fromBER(alloc, input_buffer, input_offset, input_length);
        if (roff == -1) return -1;
        if (ctx := context) {
            if (ctx.isDer()) {
                if (issue := checkPrimitiveEncoding(2, false, _.hex.value_hex_view)) {
                    _.hex.base.error_msg = ctx.reportIssue(issue);
                    return -1;
                }
            }
        }
        try _.syncFromHex(alloc);
        return roff;
    }

    pub fn toBER(alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.hex.value_hex_view.len == 0) { let out = try unsafe { alloc.alloc(u8, 1) }; out[0] = 0; return out; }
        if (size_only) { let out = try unsafe { alloc.alloc(u8, _.hex.value_hex_view.len) }; @memset(out, 0); return out; }
        return unsafe { alloc.dupe(u8, _.hex.value_hex_view) };
    }

    pub fn toString(alloc: std.mem.Allocator): ([]u8)! { return bytesToBigIntDecimal(alloc, _.hex.value_hex_view); }
}

pub struct Integer {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_INTEGER, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalIntegerValueBlock = LocalIntegerValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn initEmpty(): Integer { return Integer{}; }
    pub static fn blockName(): string { return "INTEGER"; }
    pub static fn init(alloc: std.mem.Allocator, value: i64): Integer! { return Integer{ value_block: try LocalIntegerValueBlock.initDec(alloc, value) }; }
    pub static fn initHex(alloc: std.mem.Allocator, value_hex: []const u8): Integer! { return Integer{ value_block: try LocalIntegerValueBlock.initHex(alloc, value_hex) }; }
    pub static fn fromBigIntDecimal(alloc: std.mem.Allocator, dec_str: string): Integer! {
        const raw = try bigIntDecimalToBytes(alloc, dec_str);
        defer { unsafe { alloc.free(raw); } }
        return Integer.initHex(alloc, raw);
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc); }
    pub fn toBigIntDecimal(alloc: std.mem.Allocator): ([]u8)! { return _.value_block.toString(alloc); }
    pub fn convertToDER(alloc: std.mem.Allocator): Integer! {
        let out = try Integer.initHex(alloc, _.value_block.hex.value_hex_view);
        const tmp = try out.value_block.toDER(alloc, false);
        unsafe { alloc.free(tmp); }
        return out;
    }
    pub fn convertFromDER(alloc: std.mem.Allocator): Integer! {
        const view = _.value_block.hex.value_hex_view;
        return Integer.initHex(alloc, if (view.len > 1 && view[0] == 0) view[1..] else view);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        const eff_len: isize = if (_.len_block.is_indefinite_form) input_length else @intCast(_.len_block.length);
        const roff = try _.value_block.fromBER(alloc, input_buffer, input_offset, eff_len, context);
        if (roff == -1) { _.base.error_msg = _.value_block.hex.base.error_msg; return -1; }
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        if (_.value_block.hex.base.error_msg.len == 0) _.base.block_length += _.value_block.hex.base.block_length;
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const val_buf = try _.value_block.toBER(alloc, size_only);
        defer { unsafe { alloc.free(val_buf); } }
        try writeDefiniteTlv(alloc, *_.id_block, *_.len_block, val_buf, size_only, writer);
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const dec_buf = try _.value_block.toString(alloc);
        defer { unsafe { alloc.free(dec_buf); } }
        return std.fmt.allocPrint(alloc, "INTEGER : {s}", .{ dec_buf });
    }
}

pub struct Enumerated {
    inner: Integer = Integer{ id_block: LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_ENUMERATED, false) },
    pub static fn initEmpty(): Enumerated { return Enumerated{}; }
    pub static fn blockName(): string { return "ENUMERATED"; }
    pub static fn init(alloc: std.mem.Allocator, value: i64): Enumerated! {
        let e = Enumerated{ inner: try Integer.init(alloc, value) };
        e.inner.id_block.tag_class = TAG_CLASS_UNIVERSAL;
        e.inner.id_block.tag_number = TAG_ENUMERATED;
        return e;
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.inner.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.inner.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.inner.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const dec_buf = try _.inner.value_block.toString(alloc);
        defer { unsafe { alloc.free(dec_buf); } }
        return std.fmt.allocPrint(alloc, "ENUMERATED : {s}", .{ dec_buf });
    }
}

// ============================================================================
// ObjectIdentifier & RelativeObjectIdentifier
// ============================================================================

fn parseOidComponentU128(part: []const u8): u128? {
    let start: usize = 0;
    let end: usize = part.len;
    while (start < end && isSpace(part[start])) start += 1;
    while (end > start && isSpace(part[end - 1])) end -= 1;
    if (start >= end) return null;
    const s = part[start..end];
    let idx: usize = 0;
    if (s[0] == '+') { idx = 1; } else if (s[0] == '-') {
        idx = 1;
        if (idx >= s.len) return null;
        while (idx < s.len) : (idx += 1) { if (s[idx] != '0') return null; }
        return 0;
    }
    if (idx >= s.len) return null;
    let acc: u128 = 0;
    while (idx < s.len) : (idx += 1) {
        if (!isDigit(s[idx])) return null;
        const mul_res = @mulWithOverflow(acc, 10);
        if (mul_res[1] != 0) return null;
        const add_res = @addWithOverflow(mul_res[0], u128(s[idx] - '0'));
        if (add_res[1] != 0) return null;
        acc = add_res[0];
    }
    return acc;
}

pub struct LocalSidValueBlock {
    hex: HexBlock = HexBlock{},
    value_dec: i64 = -1,
    value_u128: u128 = 0,
    is_first_sid: bool = false,

    pub static fn init(is_first_sid: bool): LocalSidValueBlock { return LocalSidValueBlock{ is_first_sid: is_first_sid }; }
    pub static fn blockName(): string { return "sidBlock"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hex.deinit(alloc); }

    pub fn setValueU128(*_, alloc: std.mem.Allocator, value: u128): void! {
        const digits = try encodeBase128(alloc, value);
        defer { unsafe { alloc.free(digits); } }
        try _.hex.setValueHex(alloc, digits);
        _.hex.base.block_length = digits.len;
        _.hex.base.error_msg = "";
        _.value_u128 = value;
        if (value <= MAX_SAFE_SID) { _.value_dec = @intCast(value); _.hex.is_hex_only = false; } else {
            _.value_dec = -1; _.hex.is_hex_only = true;
            try _.hex.base.addWarning(alloc, "Too big SID for decoding, hex only");
        }
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize): isize! {
        if (input_length == 0) return input_offset;
        if (!checkBufferParams(*_.hex.base.error_msg, input_buffer, input_offset, input_length)) return -1;
        const u_off: usize = @intCast(input_offset);
        const u_len: usize = @intCast(input_length);
        const int_buf = input_buffer[u_off..(u_off + u_len)];
        let sid_len: usize = 0;
        while (sid_len < u_len) {
            const octet = int_buf[sid_len];
            sid_len += 1;
            if ((octet & 0x80) == 0) break;
        }
        if ((int_buf[sid_len - 1] & 0x80) != 0) {
            _.hex.base.error_msg = "End of input reached before message was fully decoded";
            return -1;
        }
        _.hex.base.block_length = sid_len;
        let digits = try unsafe { alloc.alloc(u8, sid_len) };
        defer { unsafe { alloc.free(digits); } }
        for (i of 0..sid_len) digits[i] = int_buf[i] & 0x7F;
        try _.hex.setValueHex(alloc, digits);
        if (sid_len > 1 && digits[0] == 0) try _.hex.base.addWarning(alloc, "Needlessly long format of SID encoding");
        if (decoded := decodeBase128(digits)) {
            _.value_u128 = decoded;
            if (decoded <= MAX_SAFE_SID) { _.value_dec = @intCast(decoded); _.hex.is_hex_only = false; } else {
                _.value_dec = -1; _.hex.is_hex_only = true;
                try _.hex.base.addWarning(alloc, "Too big SID for decoding, hex only");
            }
        } else {
            _.value_dec = -1; _.hex.is_hex_only = true;
            try _.hex.base.addWarning(alloc, "Too big SID for decoding, hex only");
        }
        return @intCast(u_off + sid_len);
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.hex.is_hex_only) {
            const cur = _.hex.value_hex_view;
            if (cur.len == 0) return unsafe { alloc.alloc(u8, 0) };
            let out = try unsafe { alloc.alloc(u8, cur.len) };
            if (size_only) { @memset(out, 0); return out; }
            for (i of 0..(cur.len - 1)) out[i] = cur[i] | 0x80;
            out[cur.len - 1] = cur[cur.len - 1];
            return out;
        }
        if (_.value_dec < 0) { _.hex.base.error_msg = "Error during encoding SID value"; return unsafe { alloc.alloc(u8, 0) }; }
        const encoded = try encodeBase128(alloc, @intCast(_.value_dec));
        defer { unsafe { alloc.free(encoded); } }
        let out = try unsafe { alloc.alloc(u8, encoded.len) };
        if (size_only) { @memset(out, 0); return out; }
        for (i of 0..(encoded.len - 1)) out[i] = encoded[i] | 0x80;
        out[encoded.len - 1] = encoded[encoded.len - 1];
        return out;
    }

    pub fn toString(alloc: std.mem.Allocator): ([]u8)! {
        const val: u128 = if (!_.hex.is_hex_only && _.value_dec >= 0) @intCast(_.value_dec) else _.value_u128;
        if (!_.is_first_sid) return std.fmt.allocPrint(alloc, "{d}", .{ val });
        if (val < 40) return std.fmt.allocPrint(alloc, "0.{d}", .{ val });
        if (val < 80) return std.fmt.allocPrint(alloc, "1.{d}", .{ val - 40 });
        return std.fmt.allocPrint(alloc, "2.{d}", .{ val - 80 });
    }
}

pub type LocalRelativeSidValueBlock = LocalSidValueBlock;

fn decodeOidSids(alloc: std.mem.Allocator, base: *LocalBaseBlock, sids: *SidList, universal_tag: i64, is_absolute: bool, buf: []const u8, off: isize, len: isize, context: *ParseContext?): isize! {
    if (ctx := context) {
        if (ctx.isDer()) {
            if (!checkBufferParams(*base.error_msg, buf, off, len)) return -1;
            const u_off: usize = @intCast(off);
            const u_len: usize = @intCast(len);
            if (issue := checkPrimitiveEncoding(universal_tag, false, buf[u_off..(u_off + u_len)])) {
                base.error_msg = ctx.reportIssue(issue);
                return -1;
            }
        }
    }
    let roff = off;
    let rem = len;
    while (rem > 0) {
        let sid = LocalSidValueBlock.init(is_absolute && sids.items.len == 0);
        roff = try sid.fromBER(alloc, buf, roff, rem);
        if (roff == -1) {
            const err = sid.hex.base.error_msg;
            sid.deinit(alloc);
            base.error_msg = err;
            return -1;
        }
        const slen = sid.hex.base.block_length;
        base.block_length += slen;
        rem -= @as(isize, @intCast(slen));
        try sids.append(alloc, sid);
    }
    return roff;
}

fn encodeOidSids(alloc: std.mem.Allocator, base: *LocalBaseBlock, sids: *SidList, strict: bool, size_only: bool): ([]u8)! {
    if (strict && sids.items.len == 0) { base.error_msg = "OID value is empty"; return Asn1Error.StrictOidError; }
    let writer = ViewWriter.init();
    defer writer.deinit(alloc);
    for (i of 0..sids.items.len) {
        const buf = try sids.items[i].toBER(alloc, size_only);
        defer { unsafe { alloc.free(buf); } }
        if (buf.len == 0) {
            base.error_msg = "Error during encoding SID value";
            if (strict) return Asn1Error.StrictOidError;
            return unsafe { alloc.alloc(u8, 0) };
        }
        try writer.write(alloc, buf);
    }
    return writer.final(alloc);
}

fn formatOidSids(alloc: std.mem.Allocator, sids: []const LocalSidValueBlock): ([]u8)! {
    let out = U8List.empty;
    errdefer out.deinit(alloc);
    for (i of 0..sids.len) {
        if (i > 0) try out.append(alloc, '.');
        const part = try sids[i].toString(alloc);
        defer { unsafe { alloc.free(part); } }
        try out.appendSlice(alloc, part);
    }
    return out.toOwnedSlice(alloc);
}

fn resetSidList(alloc: std.mem.Allocator, base: *LocalBaseBlock, sids: *SidList) {
    for (i of 0..sids.items.len) sids.items[i].deinit(alloc);
    sids.clearRetainingCapacity();
    base.error_msg = "";
    base.warnings.clearRetainingCapacity();
    base.block_length = 0;
}

pub struct LocalObjectIdentifierValueBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    value: SidList = SidList.empty,
    strict: bool = false,

    pub static fn init(): LocalObjectIdentifierValueBlock { return LocalObjectIdentifierValueBlock{}; }
    pub static fn blockName(): string { return "ObjectIdentifierValueBlock"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { resetSidList(alloc, *_.base, *_.value); _.value.deinit(alloc); _.base.deinit(alloc); }
    pub fn reset(*_, alloc: std.mem.Allocator) { resetSidList(alloc, *_.base, *_.value); }

    pub fn fromString(*_, alloc: std.mem.Allocator, oid_str: string): void! {
        _.reset(alloc);
        let comps = U128List.empty;
        defer comps.deinit(alloc);
        let start: usize = 0;
        let i: usize = 0;
        while (i <= oid_str.len) : (i += 1) {
            if (i == oid_str.len || oid_str[i] == '.') {
                const parsed = parseOidComponentU128(oid_str[start..i]) orelse {
                    _.base.error_msg = "Object identifier must contain at least two non-negative decimal components";
                    if (_.strict) return Asn1Error.StrictOidError;
                    return;
                };
                try comps.append(alloc, parsed);
                start = i + 1;
            }
        }
        if (comps.items.len < 2) {
            _.base.error_msg = "Object identifier must contain at least two non-negative decimal components";
            if (_.strict) return Asn1Error.StrictOidError;
            return;
        }
        const root = comps.items[0];
        const second = comps.items[1];
        if (root > 2 || (root < 2 && second > 39)) {
            _.base.error_msg = "Invalid first two object identifier components";
            if (_.strict) return Asn1Error.StrictOidError;
            return;
        }
        let first_sid = LocalSidValueBlock.init(true);
        try first_sid.setValueU128(alloc, root * 40 + second);
        try _.value.append(alloc, first_sid);
        for (idx of 2..comps.items.len) {
            let sid = LocalSidValueBlock.init(false);
            try sid.setValueU128(alloc, comps.items[idx]);
            try _.value.append(alloc, sid);
        }
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! {
        _.reset(alloc);
        const roff = try decodeOidSids(alloc, *_.base, *_.value, 6, true, buf, off, len, ctx);
        if (roff == -1) { const err = _.base.error_msg; _.reset(alloc); _.base.error_msg = err; }
        return roff;
    }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return encodeOidSids(alloc, *_.base, *_.value, _.strict, size_only); }
    pub fn toString(alloc: std.mem.Allocator): ([]u8)! { return formatOidSids(alloc, _.value.items); }
}

pub struct ObjectIdentifier {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_OBJECT_IDENTIFIER, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalObjectIdentifierValueBlock = LocalObjectIdentifierValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn initEmpty(): ObjectIdentifier { return ObjectIdentifier{}; }
    pub static fn blockName(): string { return "OBJECT IDENTIFIER"; }
    pub static fn init(alloc: std.mem.Allocator, oid_str: string): ObjectIdentifier! {
        let oid = ObjectIdentifier{};
        if (oid_str.len > 0) try oid.setValue(alloc, oid_str);
        return oid;
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc); }
    pub fn syncError(*_) {
        if (_.id_block.errorMsg().len > 0) _.base.error_msg = _.id_block.errorMsg()
        else if (_.len_block.base.error_msg.len > 0) _.base.error_msg = _.len_block.base.error_msg
        else _.base.error_msg = _.value_block.base.error_msg;
    }
    pub fn getValue(alloc: std.mem.Allocator): ([]u8)! { return _.value_block.toString(alloc); }
    pub fn setValue(*_, alloc: std.mem.Allocator, oid_str: string): void! { try _.value_block.fromString(alloc, oid_str); _.syncError(); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! {
        _.base.block_length = 0;
        const eff_len: isize = if (_.len_block.is_indefinite_form) len else @intCast(_.len_block.length);
        const roff = try _.value_block.fromBER(alloc, buf, off, eff_len, ctx);
        _.syncError();
        if (roff == -1) return -1;
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        if (_.value_block.base.error_msg.len == 0) _.base.block_length += _.value_block.base.block_length;
        return roff;
    }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const val_buf = try _.value_block.toBER(alloc, size_only);
        defer { unsafe { alloc.free(val_buf); } }
        _.syncError();
        try writeDefiniteTlv(alloc, *_.id_block, *_.len_block, val_buf, size_only, writer);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const s = try _.value_block.toString(alloc);
        defer { unsafe { alloc.free(s); } }
        return std.fmt.allocPrint(alloc, "OBJECT IDENTIFIER : {s}", .{ if (s.len > 0) s else "empty" });
    }
}

pub struct LocalRelativeObjectIdentifierValueBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    value: SidList = SidList.empty,
    strict: bool = false,

    pub static fn init(): LocalRelativeObjectIdentifierValueBlock { return LocalRelativeObjectIdentifierValueBlock{}; }
    pub static fn blockName(): string { return "RelativeObjectIdentifierValueBlock"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { resetSidList(alloc, *_.base, *_.value); _.value.deinit(alloc); _.base.deinit(alloc); }
    pub fn reset(*_, alloc: std.mem.Allocator) { resetSidList(alloc, *_.base, *_.value); }

    pub fn fromString(*_, alloc: std.mem.Allocator, oid_str: string): bool! {
        _.reset(alloc);
        if (oid_str.len == 0) {
            _.base.error_msg = "Relative object identifier must contain non-negative decimal components";
            if (_.strict) return Asn1Error.StrictOidError;
            return false;
        }
        let start: usize = 0;
        let i: usize = 0;
        while (i <= oid_str.len) : (i += 1) {
            if (i == oid_str.len || oid_str[i] == '.') {
                const parsed = parseOidComponentU128(oid_str[start..i]) orelse {
                    _.reset(alloc);
                    _.base.error_msg = "Relative object identifier must contain non-negative decimal components";
                    if (_.strict) return Asn1Error.StrictOidError;
                    return false;
                };
                let sid = LocalRelativeSidValueBlock.init(false);
                try sid.setValueU128(alloc, parsed);
                try _.value.append(alloc, sid);
                start = i + 1;
            }
        }
        return true;
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! {
        _.reset(alloc);
        const roff = try decodeOidSids(alloc, *_.base, *_.value, 13, false, buf, off, len, ctx);
        if (roff == -1) { const err = _.base.error_msg; _.reset(alloc); _.base.error_msg = err; }
        return roff;
    }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return encodeOidSids(alloc, *_.base, *_.value, _.strict, size_only); }
    pub fn toString(alloc: std.mem.Allocator): ([]u8)! { return formatOidSids(alloc, _.value.items); }
}

pub struct RelativeObjectIdentifier {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_RELATIVE_OID, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalRelativeObjectIdentifierValueBlock = LocalRelativeObjectIdentifierValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn initEmpty(): RelativeObjectIdentifier { return RelativeObjectIdentifier{}; }
    pub static fn blockName(): string { return "RelativeObjectIdentifier"; }
    pub static fn init(alloc: std.mem.Allocator, oid_str: string): RelativeObjectIdentifier! {
        let oid = RelativeObjectIdentifier{};
        if (oid_str.len > 0) try oid.setValue(alloc, oid_str);
        return oid;
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc); }
    pub fn syncError(*_) {
        if (_.id_block.errorMsg().len > 0) _.base.error_msg = _.id_block.errorMsg()
        else if (_.len_block.base.error_msg.len > 0) _.base.error_msg = _.len_block.base.error_msg
        else _.base.error_msg = _.value_block.base.error_msg;
    }
    pub fn getValue(alloc: std.mem.Allocator): ([]u8)! { return _.value_block.toString(alloc); }
    pub fn setValue(*_, alloc: std.mem.Allocator, oid_str: string): void! { * = try _.value_block.fromString(alloc, oid_str); _.syncError(); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! {
        _.base.block_length = 0;
        const eff_len: isize = if (_.len_block.is_indefinite_form) len else @intCast(_.len_block.length);
        const roff = try _.value_block.fromBER(alloc, buf, off, eff_len, ctx);
        _.syncError();
        if (roff == -1) return -1;
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        if (_.value_block.base.error_msg.len == 0) _.base.block_length += _.value_block.base.block_length;
        return roff;
    }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const val_buf = try _.value_block.toBER(alloc, size_only);
        defer { unsafe { alloc.free(val_buf); } }
        _.syncError();
        try writeDefiniteTlv(alloc, *_.id_block, *_.len_block, val_buf, size_only, writer);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const s = try _.value_block.toString(alloc);
        defer { unsafe { alloc.free(s); } }
        return std.fmt.allocPrint(alloc, "RelativeObjectIdentifier : {s}", .{ if (s.len > 0) s else "empty" });
    }
}
