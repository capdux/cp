// packages/asn1js/src/parser.cp
// Recursive BER/DER decoder (fromBER, fromDER, toBER) with resource limits,
// DER strict header/form/content validation, indefinite-length EOC handling,
// and embedded ASN.1 heuristic parsing for OctetString and BitString.

const std = @import("std");
import { MAX_DEPTH_EXCEEDED_ERROR, TAG_CLASS_UNIVERSAL, checkBufferParams } from "./common.cp";
import { DerDiagnostic, checkDerHeader, checkDerForm, checkPrimitiveEncoding } from "./der.cp";
import { ParseOptions, ParseContext, NodePosition, LocalIdentificationBlock, LocalLengthBlock, BaseBlock } from "./blocks.cp";
import { Primitive, EndOfContent, Null, Boolean, Integer, Enumerated, ObjectIdentifier, RelativeObjectIdentifier } from "./primitives.cp";
import {
    Utf8String, BmpString, UniversalString, NumericString, PrintableString,
    TeletexString, VideotexString, IA5String, GraphicString, VisibleString,
    GeneralString, CharacterString,
} from "./strings.cp";
import { UTCTime, GeneralizedTime, DATE, TimeOfDay, DateTime, Duration, TIME } from "./time.cp";
import { LocalConstructedValueBlock, Constructed, Sequence, Asn1Set, OctetString, BitString, Asn1Node } from "./constructed.cp";

pub struct FromBerResult {
    offset: isize,
    result: Asn1Node,
    diagnostic: DerDiagnostic? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) { _.result.deinit(alloc); }
}

fn makeErrorResult(err_msg: string, diagnostic: DerDiagnostic?): FromBerResult {
    let blk = BaseBlock.init();
    blk.base.error_msg = err_msg;
    return FromBerResult{ offset: -1, result: Asn1Node{ BaseBlock: blk }, diagnostic: diagnostic };
}

fn checkLen(indefinite_length: bool, length: isize): isize {
    return if (indefinite_length) 1 else length;
}

fn decodeConstructedValueBlock(
    alloc: std.mem.Allocator,
    vb: *LocalConstructedValueBlock,
    input_buffer: []const u8,
    input_offset: isize,
    input_length: isize,
    context: *ParseContext
): isize! {
    if (!checkBufferParams(*vb.base.error_msg, input_buffer, input_offset, input_length)) return -1;
    const u_off: usize = @intCast(input_offset);
    const u_len: usize = @intCast(input_length);
    try vb.base.setValueBeforeDecode(alloc, input_buffer[u_off..(u_off + u_len)]);
    if (u_len == 0) {
        try vb.base.addWarning(alloc, "Zero buffer length");
        return input_offset;
    }

    let current_offset = input_offset;
    let rem_len = input_length;
    while (checkLen(vb.is_indefinite_form, rem_len) > 0) {
        let child_res = try localFromBERWithChildContext(alloc, input_buffer, current_offset, rem_len, context);
        if (child_res.offset == -1) {
            vb.base.error_msg = child_res.result.errorMsg();
            for (w of child_res.result.baseMut().warnings.items) try vb.base.addWarning(alloc, w);
            child_res.deinit(alloc);
            return -1;
        }
        current_offset = child_res.offset;
        const child_len = child_res.result.blockLength();
        vb.base.block_length += child_len;
        rem_len -= @as(isize, @intCast(child_len));
        const is_eoc = (child_res.result.blockKind() == .EndOfContent);
        try vb.push(alloc, child_res.result);
        if (vb.is_indefinite_form && is_eoc) break;
    }

    if (vb.is_indefinite_form) {
        if (vb.value.items.len > 0) {
            const last = vb.value.items[vb.value.items.len - 1];
            if (last.blockKind() == .EndOfContent) {
                * = vb.value.pop();
                last.deinit(alloc);
                unsafe { alloc.destroy(last); }
            } else {
                try vb.base.addWarning(alloc, "No EndOfContent block encoded");
            }
        } else {
            try vb.base.addWarning(alloc, "No EndOfContent block encoded");
        }
    }
    return current_offset;
}

fn decodeConstructedBlock(
    alloc: std.mem.Allocator,
    c: *Constructed,
    input_buffer: []const u8,
    input_offset: isize,
    input_length: isize,
    context: *ParseContext
): isize! {
    c.value_block.is_indefinite_form = c.len_block.is_indefinite_form;
    const eff_len: isize = if (c.len_block.is_indefinite_form) input_length else @intCast(c.len_block.length);
    const roff = try decodeConstructedValueBlock(alloc, *c.value_block, input_buffer, input_offset, eff_len, context);
    if (roff == -1) { c.base.error_msg = c.value_block.base.error_msg; return -1; }
    if (c.id_block.errorMsg().len == 0) c.base.block_length += c.id_block.blockLength();
    if (c.len_block.base.error_msg.len == 0) c.base.block_length += c.len_block.base.block_length;
    if (c.value_block.base.error_msg.len == 0) c.base.block_length += c.value_block.base.block_length;
    return roff;
}

fn tryParseEmbedded(
    alloc: std.mem.Allocator,
    buf: []const u8,
    embedded_base_offset: usize,
    context: *ParseContext
): Asn1Node?! {
    if (buf.len == 0) return null;
    if (context.isDer() && context.heuristic.nodes_spent >= context.heuristic.max_nodes) return null;
    const saved_node = context.node;
    const saved_diag = context.diagnostic;
    const saved_depth = context.depth;
    const saved_base = context.base_offset;
    const saved_limit = context.resource_limit_exceeded;
    const saved_active = context.heuristic.active;

    if (context.isDer()) {
        context.heuristic.active = true;
        context.diagnostic = null;
    }
    context.base_offset = embedded_base_offset;

    let res = try localFromBERWithChildContext(alloc, buf, 0, @as(isize, @intCast(buf.len)), context);

    context.node = saved_node;
    context.diagnostic = saved_diag;
    context.depth = saved_depth;
    context.base_offset = saved_base;
    context.resource_limit_exceeded = saved_limit;
    context.heuristic.active = saved_active;

    if (res.offset != -1 && res.offset == @as(isize, @intCast(buf.len))) return res.result;
    res.deinit(alloc);
    return null;
}

fn decodeOctetStringBlock(
    alloc: std.mem.Allocator,
    os: *OctetString,
    input_buffer: []const u8,
    input_offset: isize,
    input_length: isize,
    context: *ParseContext
): isize! {
    os.value_block.is_constructed = os.id_block.is_constructed;
    os.value_block.constructed.is_indefinite_form = os.len_block.is_indefinite_form;
    const eff_len: isize = if (os.len_block.is_indefinite_form) input_length else @intCast(os.len_block.length);

    if (eff_len == 0) {
        if (os.id_block.errorMsg().len == 0) os.base.block_length += os.id_block.blockLength();
        if (os.len_block.base.error_msg.len == 0) os.base.block_length += os.len_block.base.block_length;
        return input_offset;
    }

    if (os.value_block.is_constructed) {
        os.value_block.hex.is_hex_only = false;
        const roff = try decodeConstructedValueBlock(alloc, *os.value_block.constructed, input_buffer, input_offset, eff_len, context);
        if (roff == -1) { os.base.error_msg = os.value_block.constructed.base.error_msg; return -1; }
        for (child of os.value_block.constructed.value.items) {
            const k = child.blockKind();
            if (k == .EndOfContent) {
                if (os.value_block.constructed.is_indefinite_form) break;
                os.base.error_msg = "EndOfContent is unexpected, OCTET STRING may consists of OCTET STRINGs only";
                return -1;
            }
            if (k != .OctetString) {
                os.base.error_msg = "OCTET STRING may consists of OCTET STRINGs only";
                return -1;
            }
        }
        if (os.id_block.errorMsg().len == 0) os.base.block_length += os.id_block.blockLength();
        if (os.len_block.base.error_msg.len == 0) os.base.block_length += os.len_block.base.block_length;
        os.base.block_length += os.value_block.constructed.base.block_length;
        return roff;
    }

    os.value_block.hex.is_hex_only = true;
    const u_off: usize = @intCast(input_offset);
    const u_len: usize = @intCast(eff_len);
    if (context.parse_embedded && u_off + u_len <= input_buffer.len) {
        const emb_off = if (n := context.node) n.content_offset else context.base_offset + u_off;
        if (emb := try tryParseEmbedded(alloc, input_buffer[u_off..(u_off + u_len)], emb_off, context)) {
            try os.value_block.constructed.push(alloc, emb);
        }
    }
    const roff = try os.value_block.hex.fromBER(alloc, input_buffer, input_offset, eff_len);
    if (roff == -1) { os.base.error_msg = os.value_block.hex.base.error_msg; return -1; }
    if (os.id_block.errorMsg().len == 0) os.base.block_length += os.id_block.blockLength();
    if (os.len_block.base.error_msg.len == 0) os.base.block_length += os.len_block.base.block_length;
    os.base.block_length += u_len;
    return roff;
}

fn decodeBitStringBlock(
    alloc: std.mem.Allocator,
    bs: *BitString,
    input_buffer: []const u8,
    input_offset: isize,
    input_length: isize,
    context: *ParseContext
): isize! {
    bs.value_block.is_constructed = bs.id_block.is_constructed;
    bs.value_block.constructed.is_indefinite_form = bs.len_block.is_indefinite_form;
    const eff_len: isize = if (bs.len_block.is_indefinite_form) input_length else @intCast(bs.len_block.length);

    if (context.isDer()) {
        if (!checkBufferParams(*bs.base.error_msg, input_buffer, input_offset, eff_len)) return -1;
        const u_off: usize = @intCast(input_offset);
        const u_len: usize = @intCast(eff_len);
        if (issue := checkPrimitiveEncoding(3, bs.value_block.is_constructed, input_buffer[u_off..(u_off + u_len)])) {
            bs.base.error_msg = context.reportIssue(issue);
            return -1;
        }
    }

    if (eff_len == 0) {
        if (bs.id_block.errorMsg().len == 0) bs.base.block_length += bs.id_block.blockLength();
        if (bs.len_block.base.error_msg.len == 0) bs.base.block_length += bs.len_block.base.block_length;
        return input_offset;
    }

    if (bs.value_block.is_constructed) {
        const roff = try decodeConstructedValueBlock(alloc, *bs.value_block.constructed, input_buffer, input_offset, eff_len, context);
        if (roff == -1) { bs.base.error_msg = bs.value_block.constructed.base.error_msg; return -1; }
        for (child of bs.value_block.constructed.value.items) {
            switch (child.*) {
                .EndOfContent => {
                    if (bs.value_block.constructed.is_indefinite_form) break;
                    bs.base.error_msg = "EndOfContent is unexpected, BIT STRING may consists of BIT STRINGs only";
                    return -1;
                },
                .BitString => |child_bs| {
                    if (bs.value_block.unused_bits > 0 && child_bs.value_block.unused_bits > 0) {
                        bs.base.error_msg = "Using of \"unused bits\" inside constructive BIT STRING allowed for least one only";
                        return -1;
                    }
                    bs.value_block.unused_bits = child_bs.value_block.unused_bits;
                },
                else => {
                    bs.base.error_msg = "BIT STRING may consists of BIT STRINGs only";
                    return -1;
                },
            }
        }
        if (bs.id_block.errorMsg().len == 0) bs.base.block_length += bs.id_block.blockLength();
        if (bs.len_block.base.error_msg.len == 0) bs.base.block_length += bs.len_block.base.block_length;
        bs.base.block_length += bs.value_block.constructed.base.block_length;
        return roff;
    }

    if (!checkBufferParams(*bs.base.error_msg, input_buffer, input_offset, eff_len)) return -1;
    const u_off: usize = @intCast(input_offset);
    const u_len: usize = @intCast(eff_len);
    const int_buf = input_buffer[u_off..(u_off + u_len)];
    bs.value_block.unused_bits = int_buf[0];
    if (bs.value_block.unused_bits > 7) {
        bs.base.error_msg = "Unused bits for BitString must be in range 0-7";
        return -1;
    }
    if (bs.value_block.unused_bits == 0 && context.parse_embedded && int_buf.len > 1) {
        const emb_off = (if (n := context.node) n.content_offset else context.base_offset + u_off) + 1;
        if (emb := try tryParseEmbedded(alloc, int_buf[1..], emb_off, context)) {
            try bs.value_block.constructed.push(alloc, emb);
        }
    }
    try bs.value_block.hex.setValueHex(alloc, int_buf[1..]);
    bs.value_block.hex.base.block_length = int_buf.len;
    if (bs.id_block.errorMsg().len == 0) bs.base.block_length += bs.id_block.blockLength();
    if (bs.len_block.base.error_msg.len == 0) bs.base.block_length += bs.len_block.base.block_length;
    bs.base.block_length += int_buf.len;
    return @intCast(u_off + u_len);
}

fn createNodeForTag(id_block: LocalIdentificationBlock): Asn1Node {
    if (id_block.tag_class == TAG_CLASS_UNIVERSAL) {
        return switch (id_block.tag_number) {
            0 => Asn1Node{ EndOfContent: EndOfContent.init() }, 1 => Asn1Node{ Boolean: Boolean.initEmpty() },
            2 => Asn1Node{ Integer: Integer.initEmpty() }, 3 => Asn1Node{ BitString: BitString.initEmpty() },
            4 => Asn1Node{ OctetString: OctetString.initEmpty() }, 5 => Asn1Node{ Null: Null.init() },
            6 => Asn1Node{ ObjectIdentifier: ObjectIdentifier.initEmpty() }, 10 => Asn1Node{ Enumerated: Enumerated.initEmpty() },
            12 => Asn1Node{ Utf8String: Utf8String.initEmpty() }, 13 => Asn1Node{ RelativeObjectIdentifier: RelativeObjectIdentifier.initEmpty() },
            14 => Asn1Node{ TIME: TIME.initEmpty() }, 16 => Asn1Node{ Sequence: Sequence.init() },
            17 => Asn1Node{ Set: Asn1Set.init() }, 18 => Asn1Node{ NumericString: NumericString.initEmpty() },
            19 => Asn1Node{ PrintableString: PrintableString.initEmpty() }, 20 => Asn1Node{ TeletexString: TeletexString.initEmpty() },
            21 => Asn1Node{ VideotexString: VideotexString.initEmpty() }, 22 => Asn1Node{ IA5String: IA5String.initEmpty() },
            23 => Asn1Node{ UTCTime: UTCTime.initEmpty() }, 24 => Asn1Node{ GeneralizedTime: GeneralizedTime.initEmpty() },
            25 => Asn1Node{ GraphicString: GraphicString.initEmpty() }, 26 => Asn1Node{ VisibleString: VisibleString.initEmpty() },
            27 => Asn1Node{ GeneralString: GeneralString.initEmpty() }, 28 => Asn1Node{ UniversalString: UniversalString.initEmpty() },
            29 => Asn1Node{ CharacterString: CharacterString.initEmpty() }, 30 => Asn1Node{ BmpString: BmpString.initEmpty() },
            31 => Asn1Node{ DATE: DATE.initEmpty() }, 32 => Asn1Node{ TimeOfDay: TimeOfDay.initEmpty() },
            33 => Asn1Node{ DateTime: DateTime.initEmpty() }, 34 => Asn1Node{ Duration: Duration.initEmpty() },
            else => if (id_block.is_constructed) Asn1Node{ Constructed: Constructed.init() } else Asn1Node{ Primitive: Primitive.init() },
        };
    }
    return if (id_block.is_constructed) Asn1Node{ Constructed: Constructed.init() } else Asn1Node{ Primitive: Primitive.init() };
}

pub fn localFromBERWithChildContext(
    alloc: std.mem.Allocator,
    input_buffer: []const u8,
    input_offset: isize,
    input_length: isize,
    context: *ParseContext
): FromBerResult! {
    const child_depth = context.depth + 1;
    if (child_depth > context.max_depth) {
        context.resource_limit_exceeded = true;
        return makeErrorResult(MAX_DEPTH_EXCEEDED_ERROR, context.diagnostic);
    }
    context.depth = child_depth;
    const res = localFromBER(alloc, input_buffer, input_offset, input_length, context);
    context.depth -= 1;
    return res;
}

pub fn localFromBER(
    alloc: std.mem.Allocator,
    input_buffer: []const u8,
    input_offset: isize,
    input_length: isize,
    context: *ParseContext
): FromBerResult! {
    const prev_node = context.node;
    if (context.isDer()) {
        const u_off: usize = if (input_offset >= 0) @intCast(input_offset) else 0;
        context.node = NodePosition{
            tlv_offset: context.base_offset + u_off,
            content_offset: context.base_offset + u_off,
            depth: context.depth,
        };
    }
    const decoded = try localFromBERInternal(alloc, input_buffer, input_offset, input_length, context);
    if (context.isDer()) context.node = prev_node;
    return decoded;
}

fn localFromBERInternal(
    alloc: std.mem.Allocator,
    input_buffer: []const u8,
    input_offset_in: isize,
    input_length_in: isize,
    context: *ParseContext
): FromBerResult! {
    let err_msg: string = "";
    if (!checkBufferParams(*err_msg, input_buffer, input_offset_in, input_length_in)) return makeErrorResult(err_msg, context.diagnostic);
    if (input_length_in == 0) return makeErrorResult("Zero buffer length", context.diagnostic);
    if (node_err := context.checkNodesLimit()) return makeErrorResult(node_err, context.diagnostic);

    const incoming_offset: usize = @intCast(input_offset_in);
    let cur_offset = input_offset_in;
    let cur_length = input_length_in;

    let id_block = LocalIdentificationBlock.init();
    const id_res = try id_block.fromBER(alloc, input_buffer, cur_offset, cur_length, context);
    if (id_res == -1) {
        const msg = id_block.errorMsg();
        id_block.deinit(alloc);
        return makeErrorResult(msg, context.diagnostic);
    }
    cur_offset = id_res;
    cur_length -= @as(isize, @intCast(id_block.blockLength()));

    let len_block = LocalLengthBlock.init();
    const len_res = try len_block.fromBER(alloc, input_buffer, cur_offset, cur_length);
    if (len_res == -1) {
        const msg = len_block.base.error_msg;
        id_block.deinit(alloc);
        len_block.deinit(alloc);
        return makeErrorResult(msg, context.diagnostic);
    }
    cur_offset = len_res;
    cur_length -= @as(isize, @intCast(len_block.base.block_length));

    if (context.node != null) context.node.?.content_offset = context.base_offset + @as(usize, @intCast(cur_offset));

    const value_length: usize = if (len_block.is_indefinite_form) @intCast(cur_length) else len_block.length;
    if (cl_err := context.checkContentLengthLimit(value_length)) {
        id_block.deinit(alloc);
        len_block.deinit(alloc);
        return makeErrorResult(cl_err, context.diagnostic);
    }

    if (context.isDer()) {
        const id_end = incoming_offset + id_block.blockLength();
        const content_start: usize = @intCast(cur_offset);
        let der_issue = checkDerHeader(input_buffer[incoming_offset..id_end], input_buffer[id_end..content_start]);
        if (der_issue == null && id_block.tag_class == TAG_CLASS_UNIVERSAL) {
            const check_tag: i64 = if (id_block.hex.is_hex_only) 999999 else id_block.tag_number;
            der_issue = checkDerForm(check_tag, id_block.is_constructed);
        }
        if (issue := der_issue) {
            const msg = context.reportIssue(issue);
            id_block.deinit(alloc);
            len_block.deinit(alloc);
            return makeErrorResult(msg, context.diagnostic);
        }
        if (value_length > @as(usize, @intCast(cur_length))) {
            id_block.deinit(alloc);
            len_block.deinit(alloc);
            return makeErrorResult("End of input reached before message was fully decoded (inconsistent content length)", context.diagnostic);
        }
    }

    if (!id_block.is_constructed && len_block.is_indefinite_form) {
        id_block.deinit(alloc);
        len_block.deinit(alloc);
        return makeErrorResult("Indefinite length form used for primitive encoding form", context.diagnostic);
    }

    if (id_block.tag_class == TAG_CLASS_UNIVERSAL) {
        if (id_block.tag_number >= 37 && !id_block.hex.is_hex_only) {
            id_block.deinit(alloc);
            len_block.deinit(alloc);
            return makeErrorResult("UNIVERSAL 37 and upper tags are reserved by ASN.1 standard", context.diagnostic);
        }
        if (id_block.tag_number == 0 && id_block.is_constructed && len_block.length > 0) {
            id_block.deinit(alloc);
            len_block.deinit(alloc);
            return makeErrorResult("Type [UNIVERSAL 0] is reserved", context.diagnostic);
        }
        if (id_block.tag_number == 15) {
            id_block.deinit(alloc);
            len_block.deinit(alloc);
            return makeErrorResult("[UNIVERSAL 15] is reserved by ASN.1 standard", context.diagnostic);
        }
    }

    let node = createNodeForTag(id_block);
    node.idBlockMut().deinit(alloc);
    node.idBlockMut().* = id_block;
    node.lenBlockMut().deinit(alloc);
    node.lenBlockMut().* = len_block;
    for (w of node.idBlockMut().hex.base.warnings.items) try node.baseMut().addWarning(alloc, w);
    for (w of node.lenBlockMut().base.warnings.items) try node.baseMut().addWarning(alloc, w);

    const vlen_isize: isize = @intCast(value_length);
    const roff: isize = switch (node) {
        .BaseBlock => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize),
        .Primitive => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize),
        .Constructed => |*v| try decodeConstructedBlock(alloc, v, input_buffer, cur_offset, vlen_isize, context),
        .Sequence => |*v| try decodeConstructedBlock(alloc, *v.inner, input_buffer, cur_offset, vlen_isize, context),
        .Set => |*v| try decodeConstructedBlock(alloc, *v.inner, input_buffer, cur_offset, vlen_isize, context),
        .EndOfContent => |*v| v.fromBER(cur_offset),
        .Null => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .Boolean => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .Integer => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .Enumerated => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .BitString => |*v| try decodeBitStringBlock(alloc, v, input_buffer, cur_offset, vlen_isize, context),
        .OctetString => |*v| try decodeOctetStringBlock(alloc, v, input_buffer, cur_offset, vlen_isize, context),
        .ObjectIdentifier => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .RelativeObjectIdentifier => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .Utf8String => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .BmpString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .UniversalString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .NumericString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .PrintableString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .TeletexString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .VideotexString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .IA5String => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .GraphicString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .VisibleString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .GeneralString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .CharacterString => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .UTCTime => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .GeneralizedTime => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .DATE => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .TimeOfDay => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .DateTime => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context), .Duration => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
        .TIME => |*v| try v.fromBER(alloc, input_buffer, cur_offset, vlen_isize, context),
    };

    const blen = node.blockLength();
    if (incoming_offset + blen <= input_buffer.len) {
        try node.baseMut().setValueBeforeDecode(alloc, input_buffer[incoming_offset..(incoming_offset + blen)]);
    }
    return FromBerResult{
        offset: roff,
        result: node,
        diagnostic: if (roff == -1) context.diagnostic else null,
    };
}

pub fn fromBER(alloc: std.mem.Allocator, input_buffer: []const u8): FromBerResult! {
    return fromBERWithOptions(alloc, input_buffer, ParseOptions{});
}

pub fn fromBERWithOptions(alloc: std.mem.Allocator, input_buffer: []const u8, options: ParseOptions): FromBerResult! {
    let ctx = ParseContext.fromOptions(options);
    return fromBERWithContext(alloc, input_buffer, options, *ctx, false);
}

pub fn fromBERWithContext(
    alloc: std.mem.Allocator,
    input_buffer: []const u8,
    options: ParseOptions,
    context: *ParseContext,
    child: bool
): FromBerResult! {
    if (input_buffer.len == 0) return makeErrorResult("Input buffer has zero length", null);
    let decoded = if (child)
        try localFromBERWithChildContext(alloc, input_buffer, 0, @as(isize, @intCast(input_buffer.len)), context)
    else
        try localFromBER(alloc, input_buffer, 0, @as(isize, @intCast(input_buffer.len)), context);

    if (decoded.offset != -1 && (options.require_full_input || context.isDer()) && decoded.offset != @as(isize, @intCast(input_buffer.len))) {
        const msg = "Unexpected data after the first ASN.1 element";
        const diag = DerDiagnostic{
            code: .TRAILING_DATA,
            message: msg,
            offset: context.base_offset + @as(usize, @intCast(decoded.offset)),
            depth: context.depth + (if (child) @as(usize, 1) else @as(usize, 0)),
        };
        context.diagnostic = diag;
        decoded.result.baseMut().error_msg = msg;
        decoded.offset = -1;
        decoded.diagnostic = diag;
        return decoded;
    }
    return decoded;
}

pub fn fromDER(alloc: std.mem.Allocator, input_buffer: []const u8): FromBerResult! {
    return fromDERWithOptions(alloc, input_buffer, ParseOptions{ encoding_rules: .DER, require_full_input: true });
}

pub fn fromDERWithOptions(alloc: std.mem.Allocator, input_buffer: []const u8, options_in: ParseOptions): FromBerResult! {
    const opts = ParseOptions{
        max_depth: options_in.max_depth,
        max_nodes: options_in.max_nodes,
        max_content_length: options_in.max_content_length,
        encoding_rules: .DER,
        require_full_input: true,
        parse_embedded: options_in.parse_embedded,
        copy_input: options_in.copy_input,
        has_explicit_limits: options_in.has_explicit_limits,
    };
    return fromBERWithOptions(alloc, input_buffer, opts);
}

pub fn toBER(alloc: std.mem.Allocator, node: *Asn1Node): ([]u8)! {
    return node.toBER(alloc, false);
}
