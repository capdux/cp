// packages/asn1js/src/strings.cp
// ASN.1 string blocks: Utf8String, BmpString, UniversalString, NumericString,
// PrintableString, TeletexString, VideotexString, IA5String, GraphicString,
// VisibleString, GeneralString, CharacterString, and Local*StringValueBlock helpers.

const std = @import("std");
import { isValidUtf8, decodeCodepoint, encodeCodepointLossy } from "cap:utf8";
import {
    TAG_UTF8_STRING,
    TAG_NUMERIC_STRING,
    TAG_PRINTABLE_STRING,
    TAG_TELETEX_STRING,
    TAG_VIDEOTEX_STRING,
    TAG_IA5_STRING,
    TAG_GRAPHIC_STRING,
    TAG_VISIBLE_STRING,
    TAG_GENERAL_STRING,
    TAG_UNIVERSAL_STRING,
    TAG_CHARACTER_STRING,
    TAG_BMP_STRING,
    MAX_CODE_POINT,
    REPLACEMENT_CODE_POINT,
    U8List,
    Asn1Error,
    BlockKind,
    ViewWriter,
} from "./common.cp";
import { ParseContext, HexBlock, BaseStringBlock } from "./blocks.cp";

pub struct LocalStringValueBlock {
    hex: HexBlock = HexBlock{ is_hex_only: true },
    value: []u8 = "",
    owns_value: bool = false,

    pub static fn init(): LocalStringValueBlock { return LocalStringValueBlock{}; }
    pub static fn blockName(): string { return "StringValueBlock"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.hex.deinit(alloc);
        if (_.owns_value && _.value.len > 0) unsafe { alloc.free(_.value); }
        _.value = "";
        _.owns_value = false;
    }
}

pub type LocalSimpleStringValueBlock = LocalStringValueBlock;

pub struct LocalSimpleStringBlock {
    inner: BaseStringBlock,

    pub static fn init(tag_number: i64, kind: BlockKind): LocalSimpleStringBlock {
        return LocalSimpleStringBlock{ inner: BaseStringBlock.init(tag_number, kind) };
    }

    pub static fn initWithValue(alloc: std.mem.Allocator, tag_number: i64, kind: BlockKind, value: string): LocalSimpleStringBlock! {
        let blk = LocalSimpleStringBlock.init(tag_number, kind);
        if (value.len > 0) try blk.fromString(alloc, value);
        return blk;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getValue(): string { return _.inner.getValue(); }
    pub fn setValue(*_, alloc: std.mem.Allocator, val: string): void! { try _.fromString(alloc, val); }
    pub fn fromBuffer(*_, alloc: std.mem.Allocator, input_buffer: []const u8): void! { try _.inner.setValue(alloc, input_buffer); }

    pub fn fromString(*_, alloc: std.mem.Allocator, input_string: string): void! {
        try _.inner.value_hex.setValueHex(alloc, input_string);
        try _.inner.setValue(alloc, input_string);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        _.inner.base.error_msg = "";
        const eff_len: isize = if (_.inner.len_block.is_indefinite_form) input_length else @intCast(_.inner.len_block.length);
        const roff = try _.inner.value_hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.inner.base.error_msg = _.inner.value_hex.base.error_msg; return -1; }
        const val_err = _.inner.checkValue(_.inner.value_hex.value_hex_view, context);
        if (val_err.len > 0) { _.inner.base.error_msg = val_err; return -1; }
        try _.fromBuffer(alloc, _.inner.value_hex.value_hex_view);
        if (ctx := context) { if (ctx.isDer() && _.inner.base.error_msg.len > 0) return -1; }
        _.inner.accumulateLengths();
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.inner.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        return _.inner.toBERWithWriter(alloc, size_only, writer);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.inner.onAsciiEncoding(alloc); }
}

// ============================================================================
// Utf8String (UNIVERSAL 12)
// ============================================================================

pub struct Utf8String {
    inner: BaseStringBlock = BaseStringBlock.init(TAG_UTF8_STRING, .Utf8String),

    pub static fn initEmpty(): Utf8String { return Utf8String{}; }
    pub static fn blockName(): string { return "UTF8String"; }
    pub static fn init(alloc: std.mem.Allocator, value: string): Utf8String! {
        let s = Utf8String{};
        if (value.len > 0) try s.fromString(alloc, value);
        return s;
    }
    pub static fn initTagged(alloc: std.mem.Allocator, tag_number: i64, kind: BlockKind, value: string): Utf8String! {
        let s = Utf8String{ inner: BaseStringBlock.init(tag_number, kind) };
        if (value.len > 0) try s.fromString(alloc, value);
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getValue(): string { return _.inner.getValue(); }
    pub fn setValue(*_, alloc: std.mem.Allocator, val: string): void! { try _.fromString(alloc, val); }

    pub fn fromBuffer(*_, alloc: std.mem.Allocator, input_buffer: []const u8): void! {
        try _.inner.value_hex.setValueHex(alloc, input_buffer);
        const buf = _.inner.value_hex.value_hex_view;
        if (!isValidUtf8(buf)) try _.inner.base.addWarning(alloc, "Invalid UTF-8 sequence, using raw string");
        try _.inner.setValue(alloc, buf);
    }

    pub fn fromString(*_, alloc: std.mem.Allocator, input_string: string): void! {
        if (!isValidUtf8(input_string)) return Asn1Error.InvalidUtf8;
        try _.inner.value_hex.setValueHex(alloc, input_string);
        try _.inner.setValue(alloc, input_string);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        _.inner.base.error_msg = "";
        const eff_len: isize = if (_.inner.len_block.is_indefinite_form) input_length else @intCast(_.inner.len_block.length);
        const roff = try _.inner.value_hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.inner.base.error_msg = _.inner.value_hex.base.error_msg; return -1; }
        const val_err = _.inner.checkValue(_.inner.value_hex.value_hex_view, context);
        if (val_err.len > 0) { _.inner.base.error_msg = val_err; return -1; }
        try _.fromBuffer(alloc, _.inner.value_hex.value_hex_view);
        if (ctx := context) { if (ctx.isDer() && _.inner.base.error_msg.len > 0) return -1; }
        _.inner.accumulateLengths();
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.inner.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        return _.inner.toBERWithWriter(alloc, size_only, writer);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.inner.onAsciiEncoding(alloc); }
}

pub type LocalUtf8StringValueBlock = Utf8String;

// ============================================================================
// BmpString (UNIVERSAL 30, UTF-16BE)
// ============================================================================

pub struct BmpString {
    inner: BaseStringBlock = BaseStringBlock.init(TAG_BMP_STRING, .BmpString),

    pub static fn initEmpty(): BmpString { return BmpString{}; }
    pub static fn blockName(): string { return "BMPString"; }
    pub static fn init(alloc: std.mem.Allocator, value: string): BmpString! {
        let s = BmpString{};
        if (value.len > 0) try s.fromString(alloc, value);
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getValue(): string { return _.inner.getValue(); }

    pub fn checkValue(view: []const u8, context: *ParseContext?): string {
        if (ctx := context) {
            if (ctx.isDer()) {
                const err = _.inner.checkValue(view, context);
                if (err.len > 0) return err;
            }
        }
        return if (view.len % 2 != 0) "BMPString value length must be a multiple of 2" else "";
    }

    pub fn fromBuffer(*_, alloc: std.mem.Allocator, input_buffer: []const u8): void! {
        try _.inner.value_hex.setValueHex(alloc, input_buffer);
        const buf = _.inner.value_hex.value_hex_view;
        let out = U8List.empty;
        defer out.deinit(alloc);
        let tmp: [4]u8 = [0; 4];
        let i: usize = 0;
        while (i + 1 < buf.len) : (i += 2) {
            const unit: u32 = (u32(buf[i]) << 8) | u32(buf[i + 1]);
            let cp: u32 = unit;
            if (unit >= 0xD800 && unit <= 0xDBFF && i + 3 < buf.len) {
                const low: u32 = (u32(buf[i + 2]) << 8) | u32(buf[i + 3]);
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    cp = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                    i += 2;
                } else {
                    cp = REPLACEMENT_CODE_POINT;
                }
            } else if (unit >= 0xD800 && unit <= 0xDFFF) {
                cp = REPLACEMENT_CODE_POINT;
            }
            const n = encodeCodepointLossy(cp, tmp[0..]);
            try out.appendSlice(alloc, tmp[0..n]);
        }
        try _.inner.setValue(alloc, out.items);
    }

    pub fn fromString(*_, alloc: std.mem.Allocator, input_string: string): void! {
        let out = U8List.empty;
        defer out.deinit(alloc);
        let i: usize = 0;
        while (i < input_string.len) {
            const decoded = decodeCodepoint(input_string, i);
            i += if (decoded.len > 0) decoded.len else 1;
            const cp: u32 = decoded.codepoint;
            if (cp <= 0xFFFF) {
                try out.append(alloc, u8((cp >> 8) & 0xFF));
                try out.append(alloc, u8(cp & 0xFF));
            } else {
                const adj: u32 = cp - 0x10000;
                const hi: u32 = @as(u32, 0xD800) + (adj >> 10);
                const lo: u32 = @as(u32, 0xDC00) + (adj & 0x3FF);
                try out.append(alloc, u8((hi >> 8) & 0xFF));
                try out.append(alloc, u8(hi & 0xFF));
                try out.append(alloc, u8((lo >> 8) & 0xFF));
                try out.append(alloc, u8(lo & 0xFF));
            }
        }
        try _.inner.value_hex.setValueHex(alloc, out.items);
        try _.inner.setValue(alloc, input_string);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        _.inner.base.error_msg = "";
        const eff_len: isize = if (_.inner.len_block.is_indefinite_form) input_length else @intCast(_.inner.len_block.length);
        const roff = try _.inner.value_hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.inner.base.error_msg = _.inner.value_hex.base.error_msg; return -1; }
        const val_err = _.checkValue(_.inner.value_hex.value_hex_view, context);
        if (val_err.len > 0) { _.inner.base.error_msg = val_err; return -1; }
        try _.fromBuffer(alloc, _.inner.value_hex.value_hex_view);
        _.inner.accumulateLengths();
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.inner.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        return _.inner.toBERWithWriter(alloc, size_only, writer);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.inner.onAsciiEncoding(alloc); }
}

pub type LocalBmpStringValueBlock = BmpString;

// ============================================================================
// UniversalString (UNIVERSAL 28, UTF-32BE)
// ============================================================================

pub struct UniversalString {
    inner: BaseStringBlock = BaseStringBlock.init(TAG_UNIVERSAL_STRING, .UniversalString),

    pub static fn initEmpty(): UniversalString { return UniversalString{}; }
    pub static fn blockName(): string { return "UniversalString"; }
    pub static fn init(alloc: std.mem.Allocator, value: string): UniversalString! {
        let s = UniversalString{};
        if (value.len > 0) try s.fromString(alloc, value);
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn getValue(): string { return _.inner.getValue(); }

    pub fn checkValue(view: []const u8, context: *ParseContext?): string {
        if (ctx := context) {
            if (ctx.isDer()) {
                const err = _.inner.checkValue(view, context);
                if (err.len > 0) return err;
            }
        }
        return if (view.len % 4 != 0) "UniversalString value length must be a multiple of 4" else "";
    }

    pub fn fromBuffer(*_, alloc: std.mem.Allocator, input_buffer: []const u8): void! {
        try _.inner.value_hex.setValueHex(alloc, input_buffer);
        const buf = _.inner.value_hex.value_hex_view;
        let out = U8List.empty;
        defer out.deinit(alloc);
        let tmp: [4]u8 = [0; 4];
        const count = buf.len / 4;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const off = i * 4;
            let cp: u32 = (u32(buf[off]) << 24) | (u32(buf[off + 1]) << 16) |
                (u32(buf[off + 2]) << 8) | u32(buf[off + 3]);
            if (cp > MAX_CODE_POINT) {
                try _.inner.base.addWarning(alloc, "Code point outside Unicode range, using U+FFFD");
                cp = REPLACEMENT_CODE_POINT;
            } else if (cp >= 0xD800 && cp <= 0xDFFF) {
                if (cp <= 0xDBFF && i + 1 < count) {
                    const noff = (i + 1) * 4;
                    const next: u32 = (u32(buf[noff]) << 24) | (u32(buf[noff + 1]) << 16) |
                        (u32(buf[noff + 2]) << 8) | u32(buf[noff + 3]);
                    if (next >= 0xDC00 && next <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (next - 0xDC00);
                        i += 1;
                    } else {
                        try _.inner.base.addWarning(alloc, "Code point is a lone surrogate, using U+FFFD");
                        cp = REPLACEMENT_CODE_POINT;
                    }
                } else {
                    try _.inner.base.addWarning(alloc, "Code point is a lone surrogate, using U+FFFD");
                    cp = REPLACEMENT_CODE_POINT;
                }
            }
            const n = encodeCodepointLossy(cp, tmp[0..]);
            try out.appendSlice(alloc, tmp[0..n]);
        }
        try _.inner.setValue(alloc, out.items);
    }

    pub fn fromString(*_, alloc: std.mem.Allocator, input_string: string): void! {
        let out = U8List.empty;
        defer out.deinit(alloc);
        let i: usize = 0;
        while (i < input_string.len) {
            const decoded = decodeCodepoint(input_string, i);
            i += if (decoded.len > 0) decoded.len else 1;
            const cp = decoded.codepoint;
            try out.append(alloc, u8((cp >> 24) & 0xFF));
            try out.append(alloc, u8((cp >> 16) & 0xFF));
            try out.append(alloc, u8((cp >> 8) & 0xFF));
            try out.append(alloc, u8(cp & 0xFF));
        }
        try _.inner.value_hex.setValueHex(alloc, out.items);
        try _.inner.setValue(alloc, input_string);
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        _.inner.base.error_msg = "";
        const eff_len: isize = if (_.inner.len_block.is_indefinite_form) input_length else @intCast(_.inner.len_block.length);
        const roff = try _.inner.value_hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.inner.base.error_msg = _.inner.value_hex.base.error_msg; return -1; }
        const val_err = _.checkValue(_.inner.value_hex.value_hex_view, context);
        if (val_err.len > 0) { _.inner.base.error_msg = val_err; return -1; }
        try _.fromBuffer(alloc, _.inner.value_hex.value_hex_view);
        _.inner.accumulateLengths();
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.inner.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        return _.inner.toBERWithWriter(alloc, size_only, writer);
    }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.inner.onAsciiEncoding(alloc); }
}

pub type LocalUniversalStringValueBlock = UniversalString;

// ============================================================================
// Standard Simple String Types (Tags 18, 19, 20, 21, 22, 25, 26, 27, 29)
// ============================================================================

pub struct NumericString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_NUMERIC_STRING, .NumericString),
    pub static fn initEmpty(): NumericString { return NumericString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): NumericString! {
        return NumericString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_NUMERIC_STRING, .NumericString, value) };
    }
    pub static fn blockName(): string { return "NumericString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct PrintableString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_PRINTABLE_STRING, .PrintableString),
    pub static fn initEmpty(): PrintableString { return PrintableString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): PrintableString! {
        return PrintableString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_PRINTABLE_STRING, .PrintableString, value) };
    }
    pub static fn blockName(): string { return "PrintableString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct TeletexString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_TELETEX_STRING, .TeletexString),
    pub static fn initEmpty(): TeletexString { return TeletexString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): TeletexString! {
        return TeletexString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_TELETEX_STRING, .TeletexString, value) };
    }
    pub static fn blockName(): string { return "TeletexString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct VideotexString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_VIDEOTEX_STRING, .VideotexString),
    pub static fn initEmpty(): VideotexString { return VideotexString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): VideotexString! {
        return VideotexString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_VIDEOTEX_STRING, .VideotexString, value) };
    }
    pub static fn blockName(): string { return "VideotexString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct IA5String {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_IA5_STRING, .IA5String),
    pub static fn initEmpty(): IA5String { return IA5String{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): IA5String! {
        return IA5String{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_IA5_STRING, .IA5String, value) };
    }
    pub static fn blockName(): string { return "IA5String"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct GraphicString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_GRAPHIC_STRING, .GraphicString),
    pub static fn initEmpty(): GraphicString { return GraphicString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): GraphicString! {
        return GraphicString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_GRAPHIC_STRING, .GraphicString, value) };
    }
    pub static fn blockName(): string { return "GraphicString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct VisibleString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_VISIBLE_STRING, .VisibleString),
    pub static fn initEmpty(): VisibleString { return VisibleString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): VisibleString! {
        return VisibleString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_VISIBLE_STRING, .VisibleString, value) };
    }
    pub static fn blockName(): string { return "VisibleString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct GeneralString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_GENERAL_STRING, .GeneralString),
    pub static fn initEmpty(): GeneralString { return GeneralString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): GeneralString! {
        return GeneralString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_GENERAL_STRING, .GeneralString, value) };
    }
    pub static fn blockName(): string { return "GeneralString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}

pub struct CharacterString {
    block: LocalSimpleStringBlock = LocalSimpleStringBlock.init(TAG_CHARACTER_STRING, .CharacterString),
    pub static fn initEmpty(): CharacterString { return CharacterString{}; }
    pub static fn init(alloc: std.mem.Allocator, value: string): CharacterString! {
        return CharacterString{ block: try LocalSimpleStringBlock.initWithValue(alloc, TAG_CHARACTER_STRING, .CharacterString, value) };
    }
    pub static fn blockName(): string { return "CharacterString"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.block.deinit(alloc); }
    pub fn getValue(): string { return _.block.getValue(); }
    pub fn fromBER(*_, alloc: std.mem.Allocator, buf: []const u8, off: isize, len: isize, ctx: *ParseContext?): isize! { return _.block.fromBER(alloc, buf, off, len, ctx); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.block.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.block.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.block.onAsciiEncoding(alloc); }
}
