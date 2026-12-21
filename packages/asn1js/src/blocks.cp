// packages/asn1js/src/blocks.cp
// Core ASN.1 block abstractions: ParseContext, LocalBaseBlock, HexBlock,
// LocalIdentificationBlock, LocalLengthBlock, LocalValueBlock, ValueBlock,
// BaseBlock, BaseStringBlock, and RawData.

const std = @import("std");
import {
    DEFAULT_MAX_DEPTH, DEFAULT_MAX_NODES, DEFAULT_MAX_CONTENT_LENGTH,
    MAX_NODES_EXCEEDED_ERROR, MAX_CONTENT_LENGTH_EXCEEDED_ERROR,
    TAG_CLASS_UNKNOWN, TAG_CLASS_UNIVERSAL, TAG_CLASS_APPLICATION,
    TAG_CLASS_CONTEXT_SPECIFIC, TAG_CLASS_PRIVATE,
    StrList, EncodingRules, BlockKind, blockKindName, ViewWriter,
    bytesEqual, bytesToHex, checkBufferParams, decodeBase128, encodeBase128,
    decodeUintBE, encodeUintBE,
} from "./common.cp";
import { DerIssue, DerDiagnostic, checkPrimitiveEncoding } from "./der.cp";

pub struct ParseOptions {
    max_depth: usize = DEFAULT_MAX_DEPTH,
    max_nodes: usize = DEFAULT_MAX_NODES,
    max_content_length: usize = DEFAULT_MAX_CONTENT_LENGTH,
    encoding_rules: EncodingRules = .BER,
    require_full_input: bool = false,
    parse_embedded: bool? = null,
    copy_input: bool = true,
    has_explicit_limits: bool = false,
}

pub struct NodePosition {
    tlv_offset: usize = 0,
    content_offset: usize = 0,
    depth: usize = 0,
}

pub struct HeuristicState {
    nodes_spent: usize = 0,
    max_nodes: usize = DEFAULT_MAX_NODES,
    active: bool = false,
}

pub struct ParseContext {
    depth: usize = 0,
    max_depth: usize = DEFAULT_MAX_DEPTH,
    nodes_count: usize = 0,
    max_nodes: usize = DEFAULT_MAX_NODES,
    max_content_length: usize = DEFAULT_MAX_CONTENT_LENGTH,
    encoding_rules: EncodingRules = .BER,
    parse_embedded: bool = true,
    base_offset: usize = 0,
    node: NodePosition? = null,
    diagnostic: DerDiagnostic? = null,
    heuristic: HeuristicState = HeuristicState{},
    resource_limit_exceeded: bool = false,

    pub static fn fromOptions(options: ParseOptions): ParseContext {
        return ParseContext{
            max_depth: options.max_depth,
            max_nodes: options.max_nodes,
            max_content_length: options.max_content_length,
            encoding_rules: options.encoding_rules,
            parse_embedded: options.parse_embedded orelse (options.encoding_rules != .DER),
            heuristic: HeuristicState{ max_nodes: options.max_nodes },
        };
    }

    pub fn isDer(): bool { return _.encoding_rules == .DER; }

    pub fn reportIssue(*_, issue: DerIssue): string {
        if (_.encoding_rules != .DER) return "";
        if (_.diagnostic == null) {
            let off = _.base_offset;
            let d = _.depth;
            let byte_off: usize? = null;
            if (n := _.node) {
                off = n.tlv_offset;
                d = n.depth;
                if (co := issue.content_offset) byte_off = n.content_offset + co;
            }
            _.diagnostic = DerDiagnostic{ code: issue.code, message: issue.message, offset: off, depth: d, byte_offset: byte_off };
        }
        return issue.message;
    }

    pub fn checkNodesLimit(*_): string? {
        if (_.encoding_rules == .DER && _.heuristic.active) {
            if (_.heuristic.nodes_spent >= _.heuristic.max_nodes) {
                _.resource_limit_exceeded = true;
                return MAX_NODES_EXCEEDED_ERROR;
            }
            _.heuristic.nodes_spent += 1;
            return null;
        }
        _.nodes_count += 1;
        if (_.nodes_count > _.max_nodes) {
            _.resource_limit_exceeded = true;
            return MAX_NODES_EXCEEDED_ERROR;
        }
        return null;
    }

    pub fn checkContentLengthLimit(*_, input_length: usize): string? {
        if (input_length > _.max_content_length) {
            _.resource_limit_exceeded = true;
            return MAX_CONTENT_LENGTH_EXCEEDED_ERROR;
        }
        return null;
    }
}

pub struct LocalBaseBlock {
    block_length: usize = 0,
    error_msg: string = "",
    warnings: StrList = StrList.empty,
    value_before_decode: []u8 = "",
    owns_before_decode: bool = false,

    pub static fn init(): LocalBaseBlock { return LocalBaseBlock{}; }
    pub static fn blockName(): string { return "baseBlock"; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.warnings.deinit(alloc);
        if (_.owns_before_decode && _.value_before_decode.len > 0) unsafe { alloc.free(_.value_before_decode); }
        _.value_before_decode = "";
        _.owns_before_decode = false;
    }

    pub fn addWarning(*_, alloc: std.mem.Allocator, msg: string): void! { try _.warnings.append(alloc, msg); }

    pub fn setValueBeforeDecode(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        if (_.owns_before_decode && _.value_before_decode.len > 0) unsafe { alloc.free(_.value_before_decode); }
        if (data.len == 0) { _.value_before_decode = ""; _.owns_before_decode = false; return; }
        _.value_before_decode = try unsafe { alloc.dupe(u8, data) };
        _.owns_before_decode = true;
    }
}

pub struct HexBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    is_hex_only: bool = false,
    value_hex_view: []u8 = "",
    owns_value_hex: bool = false,

    pub static fn init(): HexBlock { return HexBlock{}; }
    pub static fn blockName(): string { return "hexBlock"; }
    pub static fn initWithBytes(alloc: std.mem.Allocator, data: []const u8, is_hex_only: bool): HexBlock! {
        let blk = HexBlock{ is_hex_only: is_hex_only };
        try blk.setValueHex(alloc, data);
        return blk;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc);
        if (_.owns_value_hex && _.value_hex_view.len > 0) unsafe { alloc.free(_.value_hex_view); }
        _.value_hex_view = "";
        _.owns_value_hex = false;
    }

    pub fn setValueHex(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        const copy: []u8 = if (data.len > 0) try unsafe { alloc.dupe(u8, data) } else "";
        if (_.owns_value_hex && _.value_hex_view.len > 0) unsafe { alloc.free(_.value_hex_view); }
        _.value_hex_view = copy;
        _.owns_value_hex = data.len > 0;
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize): isize! {
        if (!checkBufferParams(*_.base.error_msg, input_buffer, input_offset, input_length)) return -1;
        const u_off: usize = @intCast(input_offset);
        const u_len: usize = @intCast(input_length);
        try _.setValueHex(alloc, input_buffer[u_off..(u_off + u_len)]);
        if (_.value_hex_view.len == 0) { try _.base.addWarning(alloc, "Zero buffer length"); return input_offset; }
        _.base.block_length = u_len;
        return @intCast(u_off + u_len);
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (!_.is_hex_only) { _.base.error_msg = "Flag 'isHexOnly' is not set, abort"; return unsafe { alloc.alloc(u8, 0) }; }
        if (size_only) { let out = try unsafe { alloc.alloc(u8, _.value_hex_view.len) }; @memset(out, 0); return out; }
        return unsafe { alloc.dupe(u8, _.value_hex_view) };
    }

    pub fn toHex(alloc: std.mem.Allocator): ([]u8)! { return bytesToHex(alloc, _.value_hex_view); }
}

pub struct LocalIdentificationBlock {
    hex: HexBlock = HexBlock{},
    tag_class: i32 = TAG_CLASS_UNKNOWN,
    tag_number: i64 = -1,
    is_constructed: bool = false,

    pub static fn init(): LocalIdentificationBlock { return LocalIdentificationBlock{}; }
    pub static fn blockName(): string { return "identificationBlock"; }
    pub static fn initWithTag(tag_class: i32, tag_number: i64, is_constructed: bool): LocalIdentificationBlock {
        return LocalIdentificationBlock{ tag_class: tag_class, tag_number: tag_number, is_constructed: is_constructed };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hex.deinit(alloc); }
    pub fn blockLength(): usize { return _.hex.base.block_length; }
    pub fn errorMsg(): string { return _.hex.base.error_msg; }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let first_octet: u8 = switch (_.tag_class) {
            TAG_CLASS_UNIVERSAL => 0x00, TAG_CLASS_APPLICATION => 0x40,
            TAG_CLASS_CONTEXT_SPECIFIC => 0x80, TAG_CLASS_PRIVATE => 0xC0,
            else => { _.hex.base.error_msg = "Unknown tag class"; return unsafe { alloc.alloc(u8, 0) }; },
        };
        if (_.is_constructed) first_octet |= 0x20;
        if (_.tag_number >= 0 && _.tag_number < 31 && !_.hex.is_hex_only) {
            let ret = try unsafe { alloc.alloc(u8, 1) };
            ret[0] = if (size_only) 0 else (first_octet | u8(@as(u64, @intCast(_.tag_number)) & 31));
            return ret;
        }
        if (!_.hex.is_hex_only) {
            if (_.tag_number < 0) { _.hex.base.error_msg = "Error during encoding tag number"; return unsafe { alloc.alloc(u8, 0) }; }
            const encoded = try encodeBase128(alloc, @intCast(_.tag_number));
            defer { unsafe { alloc.free(encoded); } }
            let ret = try unsafe { alloc.alloc(u8, encoded.len + 1) };
            ret[0] = first_octet | 31;
            if (!size_only) {
                for (i of 0..(encoded.len - 1)) ret[i + 1] = encoded[i] | 0x80;
                ret[encoded.len] = encoded[encoded.len - 1];
            } else { @memset(ret[1..], 0); }
            return ret;
        }
        const cur = _.hex.value_hex_view;
        let ret = try unsafe { alloc.alloc(u8, cur.len + 1) };
        ret[0] = first_octet | 31;
        if (!size_only && cur.len > 0) {
            for (i of 0..(cur.len - 1)) ret[i + 1] = cur[i] | 0x80;
            ret[cur.len] = cur[cur.len - 1];
        } else if (cur.len > 0) { @memset(ret[1..], 0); }
        return ret;
    }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize, context: *ParseContext?): isize! {
        if (!checkBufferParams(*_.hex.base.error_msg, input_buffer, input_offset, input_length)) return -1;
        const u_off: usize = @intCast(input_offset);
        const u_len: usize = @intCast(input_length);
        if (u_len == 0) { _.hex.base.error_msg = "Zero buffer length"; return -1; }
        const first = input_buffer[u_off];
        _.tag_class = switch (first & 0xC0) {
            0x00 => TAG_CLASS_UNIVERSAL, 0x40 => TAG_CLASS_APPLICATION,
            0x80 => TAG_CLASS_CONTEXT_SPECIFIC, 0xC0 => TAG_CLASS_PRIVATE,
            else => { _.hex.base.error_msg = "Unknown tag class"; return -1; },
        };
        _.is_constructed = (first & 0x20) == 0x20;
        _.hex.is_hex_only = false;
        const tag_mask = first & 31;
        if (tag_mask != 31) {
            _.tag_number = i64(tag_mask);
            _.hex.base.block_length = 1;
        } else {
            let count: usize = 0;
            while (true) {
                const idx = count + 1;
                if (idx >= u_len) { _.hex.base.error_msg = "End of input reached before message was fully decoded"; return -1; }
                count += 1;
                if ((input_buffer[u_off + idx] & 0x80) == 0) break;
            }
            _.hex.base.block_length = count + 1;
            let digits = try unsafe { alloc.alloc(u8, count) };
            defer { unsafe { alloc.free(digits); } }
            let i: usize = 0; while (i < count) : (i += 1) digits[i] = input_buffer[u_off + i + 1] & 0x7F;
            try _.hex.setValueHex(alloc, digits);
            const decoded_opt = if (_.hex.base.block_length <= 9) decodeBase128(digits) else null;
            if (tn := decoded_opt) { _.tag_number = @intCast(tn); } else {
                _.hex.is_hex_only = true;
                _.tag_number = -1;
                try _.hex.base.addWarning(alloc, "Tag too long, represented as hex-coded");
            }
        }
        const is_der = if (ctx := context) ctx.isDer() else false;
        if (!is_der && _.tag_class == TAG_CLASS_UNIVERSAL && _.is_constructed) {
            switch (_.tag_number) {
                1, 2, 5, 6, 9, 13, 14, 23, 24, 31, 32, 33, 34 => {
                    _.hex.base.error_msg = "Constructed encoding used for primitive type";
                    return -1;
                },
                else => {},
            }
        }
        return @intCast(u_off + _.hex.base.block_length);
    }
}

pub struct LocalLengthBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    is_indefinite_form: bool = false,
    long_form_used: bool = false,
    length: usize = 0,

    pub static fn init(): LocalLengthBlock { return LocalLengthBlock{}; }
    pub static fn blockName(): string { return "lengthBlock"; }
    pub static fn initDefinite(length: usize): LocalLengthBlock { return LocalLengthBlock{ long_form_used: length > 127, length: length }; }
    pub static fn initIndefinite(): LocalLengthBlock { return LocalLengthBlock{ is_indefinite_form: true }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize): isize! {
        if (!checkBufferParams(*_.base.error_msg, input_buffer, input_offset, input_length)) return -1;
        const u_off: usize = @intCast(input_offset);
        const u_len: usize = @intCast(input_length);
        if (u_len == 0) { _.base.error_msg = "Zero buffer length"; return -1; }
        const first = input_buffer[u_off];
        if (first == 0xFF) { _.base.error_msg = "Length block 0xFF is reserved by standard"; return -1; }
        _.is_indefinite_form = (first == 0x80);
        if (_.is_indefinite_form) { _.base.block_length = 1; return @intCast(u_off + 1); }
        _.long_form_used = (first & 0x80) != 0;
        if (!_.long_form_used) { _.length = usize(first); _.base.block_length = 1; return @intCast(u_off + 1); }
        const count = usize(first & 0x7F);
        if (count > 8) { _.base.error_msg = "Too big integer"; return -1; }
        if (count + 1 > u_len) { _.base.error_msg = "End of input reached before message was fully decoded"; return -1; }
        const len_view = input_buffer[(u_off + 1)..(u_off + 1 + count)];
        if (len_view[0] == 0) try _.base.addWarning(alloc, "Needlessly long encoded length");
        const decoded = decodeUintBE(len_view) orelse { _.base.error_msg = "Too big integer"; return -1; };
        _.length = @intCast(decoded);
        if (_.long_form_used && _.length <= 127) try _.base.addWarning(alloc, "Unnecessary usage of long length form");
        _.base.block_length = count + 1;
        return @intCast(u_off + _.base.block_length);
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.length > 127) _.long_form_used = true;
        if (_.is_indefinite_form) {
            let ret = try unsafe { alloc.alloc(u8, 1) };
            ret[0] = if (size_only) 0 else 0x80;
            return ret;
        }
        if (_.long_form_used) {
            const encoded = try encodeUintBE(alloc, @intCast(_.length));
            defer { unsafe { alloc.free(encoded); } }
            let ret = try unsafe { alloc.alloc(u8, encoded.len + 1) };
            if (size_only) { @memset(ret, 0); return ret; }
            ret[0] = u8(encoded.len) | 0x80;
            @memcpy(ret[1..], encoded);
            return ret;
        }
        let ret = try unsafe { alloc.alloc(u8, 1) };
        ret[0] = if (size_only) 0 else u8(_.length);
        return ret;
    }
}

pub fn writeDefiniteTlv(
    alloc: std.mem.Allocator,
    id_block: *LocalIdentificationBlock,
    len_block: *LocalLengthBlock,
    val_buf: []const u8,
    size_only: bool,
    writer: *ViewWriter
): void! {
    const id_buf = try id_block.toBER(alloc, size_only);
    defer { unsafe { alloc.free(id_buf); } }
    try writer.write(alloc, id_buf);
    len_block.length = val_buf.len;
    const len_buf = try len_block.toBER(alloc, size_only);
    defer { unsafe { alloc.free(len_buf); } }
    try writer.write(alloc, len_buf);
    try writer.write(alloc, val_buf);
}

pub struct LocalValueBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    pub static fn init(): LocalValueBlock { return LocalValueBlock{}; }
    pub static fn blockName(): string { return "valueBlock"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); }
}

pub type ValueBlock = LocalValueBlock;

pub struct BaseBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock{},
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_hex: HexBlock = HexBlock{},
    name: string = "",
    optional: bool = false,
    kind: BlockKind = .BaseBlock,

    pub static fn init(): BaseBlock { return BaseBlock{}; }
    pub static fn initTagged(tag_class: i32, tag_number: i64, is_constructed: bool, kind: BlockKind): BaseBlock {
        return BaseBlock{ id_block: LocalIdentificationBlock.initWithTag(tag_class, tag_number, is_constructed), kind: kind };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_hex.deinit(alloc); }
    pub fn blockName(): string { return blockKindName(_.kind); }

    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: isize, input_length: isize): isize! {
        const eff_len: isize = if (_.len_block.is_indefinite_form) input_length else @intCast(_.len_block.length);
        const roff = try _.value_hex.fromBER(alloc, input_buffer, input_offset, eff_len);
        if (roff == -1) { _.base.error_msg = _.value_hex.base.error_msg; return -1; }
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        if (_.value_hex.base.error_msg.len == 0) _.base.block_length += _.value_hex.base.block_length;
        return roff;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const val_buf = try _.value_hex.toBER(alloc, size_only);
        defer { unsafe { alloc.free(val_buf); } }
        if (_.len_block.is_indefinite_form) {
            const id_buf = try _.id_block.toBER(alloc, size_only);
            defer { unsafe { alloc.free(id_buf); } }
            try writer.write(alloc, id_buf);
            try writer.writeByte(alloc, if (size_only) 0 else 0x80);
            try writer.write(alloc, val_buf);
            try writer.writeZeros(alloc, 2);
        } else {
            try writeDefiniteTlv(alloc, *_.id_block, *_.len_block, val_buf, size_only, writer);
        }
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        const hx = try bytesToHex(alloc, _.value_hex.value_hex_view);
        defer { unsafe { alloc.free(hx); } }
        return std.fmt.allocPrint(alloc, "{s} : {s}", .{ _.blockName(), hx });
    }

    pub fn isEqual(*_, other: *BaseBlock, alloc: std.mem.Allocator): bool! {
        if (_.kind != other.kind) return false;
        const a = try _.toBER(alloc, false);
        defer { unsafe { alloc.free(a); } }
        const b = try other.toBER(alloc, false);
        defer { unsafe { alloc.free(b); } }
        return bytesEqual(a, b);
    }
}

pub struct BaseStringBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock{},
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_hex: HexBlock = HexBlock{ is_hex_only: true },
    value: []u8 = "",
    owns_value: bool = false,
    name: string = "",
    optional: bool = false,
    kind: BlockKind = .BaseBlock,

    pub static fn init(tag_number: i64, kind: BlockKind): BaseStringBlock {
        return BaseStringBlock{
            id_block: LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, tag_number, false),
            value_hex: HexBlock{ is_hex_only: true },
            kind: kind,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_hex.deinit(alloc);
        if (_.owns_value && _.value.len > 0) unsafe { alloc.free(_.value); }
        _.value = "";
        _.owns_value = false;
    }

    pub fn getValue(): string { return _.value; }

    pub fn setValue(*_, alloc: std.mem.Allocator, val: string): void! {
        if (_.owns_value && _.value.len > 0) unsafe { alloc.free(_.value); }
        if (val.len == 0) { _.value = ""; _.owns_value = false; return; }
        _.value = try unsafe { alloc.dupe(u8, val) };
        _.owns_value = true;
    }

    pub fn checkValue(view: []const u8, context: *ParseContext?): string {
        if (ctx := context) {
            if (ctx.isDer()) {
                if (issue := checkPrimitiveEncoding(_.id_block.tag_number, _.id_block.is_constructed, view)) return ctx.reportIssue(issue);
            }
        }
        return "";
    }

    pub fn accumulateLengths(*_) {
        if (_.id_block.errorMsg().len == 0) _.base.block_length += _.id_block.blockLength();
        if (_.len_block.base.error_msg.len == 0) _.base.block_length += _.len_block.base.block_length;
        if (_.value_hex.base.error_msg.len == 0) _.base.block_length += _.value_hex.base.block_length;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        _.value_hex.is_hex_only = true;
        const val_buf = try _.value_hex.toBER(alloc, size_only);
        defer { unsafe { alloc.free(val_buf); } }
        try writeDefiniteTlv(alloc, *_.id_block, *_.len_block, val_buf, size_only, writer);
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s} : '{s}'", .{ blockKindName(_.kind), _.value });
    }
}

pub struct RawData {
    data_view: []u8 = "",
    owns_data: bool = false,

    pub static fn init(): RawData { return RawData{}; }
    pub static fn initWithData(alloc: std.mem.Allocator, data: []const u8): RawData! {
        let r = RawData{};
        try r.setData(alloc, data);
        return r;
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owns_data && _.data_view.len > 0) unsafe { alloc.free(_.data_view); }
        _.data_view = "";
        _.owns_data = false;
    }
    pub fn setData(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        if (_.owns_data && _.data_view.len > 0) unsafe { alloc.free(_.data_view); }
        if (data.len == 0) { _.data_view = ""; _.owns_data = false; return; }
        _.data_view = try unsafe { alloc.dupe(u8, data) };
        _.owns_data = true;
    }
    pub fn fromBER(*_, alloc: std.mem.Allocator, input_buffer: []const u8, input_offset: usize, input_length: usize): usize! {
        try _.setData(alloc, input_buffer[input_offset..(input_offset + input_length)]);
        return input_offset + input_length;
    }
    pub fn toBER(alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (size_only) { let out = try unsafe { alloc.alloc(u8, _.data_view.len) }; @memset(out, 0); return out; }
        return unsafe { alloc.dupe(u8, _.data_view) };
    }
}
