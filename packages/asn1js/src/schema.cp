// packages/asn1js/src/schema.cp
// ASN.1 schema definitions (Any, Choice, Repeated, SchemaBlock, SchemaNode)
// and verification engine (compareSchema, verifySchema).

const std = @import("std");
import { isSpace } from "cap:ascii";
import {
    TAG_CLASS_UNIVERSAL, TAG_BOOLEAN, TAG_INTEGER, TAG_BIT_STRING, TAG_OCTET_STRING,
    TAG_NULL, TAG_OBJECT_IDENTIFIER, TAG_ENUMERATED, TAG_UTF8_STRING, TAG_RELATIVE_OID,
    TAG_SEQUENCE, TAG_SET, TAG_NUMERIC_STRING, TAG_PRINTABLE_STRING, TAG_IA5_STRING,
    TAG_UTC_TIME, TAG_GENERALIZED_TIME, TAG_VISIBLE_STRING, TAG_UNIVERSAL_STRING,
    TAG_BMP_STRING, bytesEqual,
} from "./common.cp";
import { DerDiagnostic } from "./der.cp";
import { ParseOptions, ParseContext, LocalIdentificationBlock } from "./blocks.cp";
import { Asn1Node, NodePtrList } from "./constructed.cp";
import { FromBerResult, fromBERWithContext } from "./parser.cp";

type NamedCaptureList = std.ArrayListUnmanaged(NamedCapture);
type RepeatedCaptureList = std.ArrayListUnmanaged(RepeatedCapture);

pub struct Any {
    name: string = "",
    optional: bool = false,
    pub static fn init(name: string, optional: bool): Any { return Any{ name: name, optional: optional }; }
}

pub struct Choice {
    name: string = "",
    optional: bool = false,
    value: []const SchemaNode = &.{},
    pub static fn init(name: string, optional: bool, value: []const SchemaNode): Choice {
        return Choice{ name: name, optional: optional, value: value };
    }
}

pub struct Repeated {
    name: string = "",
    optional: bool = false,
    local: bool = false,
    value: *const SchemaNode,
    pub static fn init(name: string, optional: bool, local: bool, value: *const SchemaNode): Repeated {
        return Repeated{ name: name, optional: optional, local: local, value: value };
    }
}

pub struct SchemaBlock {
    name: string = "",
    optional: bool = false,
    tag_class: i32 = TAG_CLASS_UNIVERSAL,
    tag_number: i64 = -1,
    is_constructed: bool = false,
    is_hex_only: bool = false,
    value_hex_view: []const u8 = "",
    children: []const SchemaNode = &.{},
    primitive_schema: (*const SchemaNode)? = null,

    pub static fn sequence(name: string, optional: bool, children: []const SchemaNode): SchemaBlock {
        return SchemaBlock{ name: name, optional: optional, tag_class: TAG_CLASS_UNIVERSAL, tag_number: TAG_SEQUENCE, is_constructed: true, children: children };
    }
    pub static fn set(name: string, optional: bool, children: []const SchemaNode): SchemaBlock {
        return SchemaBlock{ name: name, optional: optional, tag_class: TAG_CLASS_UNIVERSAL, tag_number: TAG_SET, is_constructed: true, children: children };
    }
    pub static fn constructed(name: string, optional: bool, tag_class: i32, tag_number: i64, children: []const SchemaNode): SchemaBlock {
        return SchemaBlock{ name: name, optional: optional, tag_class: tag_class, tag_number: tag_number, is_constructed: true, children: children };
    }
    pub static fn primitive(name: string, optional: bool, tag_class: i32, tag_number: i64): SchemaBlock {
        return SchemaBlock{ name: name, optional: optional, tag_class: tag_class, tag_number: tag_number, is_constructed: false };
    }
    pub static fn integer(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_INTEGER); }
    pub static fn boolean(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_BOOLEAN); }
    pub static fn nullBlock(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_NULL); }
    pub static fn oid(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_OBJECT_IDENTIFIER); }
    pub static fn relativeOid(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_RELATIVE_OID); }
    pub static fn enumerated(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_ENUMERATED); }
    pub static fn octetString(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_OCTET_STRING); }
    pub static fn bitString(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_BIT_STRING); }
    pub static fn utf8String(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_UTF8_STRING); }
    pub static fn printableString(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_PRINTABLE_STRING); }
    pub static fn ia5String(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_IA5_STRING); }
    pub static fn numericString(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_NUMERIC_STRING); }
    pub static fn visibleString(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_VISIBLE_STRING); }
    pub static fn bmpString(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_BMP_STRING); }
    pub static fn universalString(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_UNIVERSAL_STRING); }
    pub static fn utcTime(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_UTC_TIME); }
    pub static fn generalizedTime(name: string, optional: bool): SchemaBlock { return SchemaBlock.primitive(name, optional, TAG_CLASS_UNIVERSAL, TAG_GENERALIZED_TIME); }
}

pub enum SchemaNodeKind { Any, Choice, Repeated, Block }

pub union(SchemaNodeKind) SchemaNode {
    Any: Any,
    Choice: Choice,
    Repeated: Repeated,
    Block: SchemaBlock,

    pub fn isOptional(): bool {
        return switch (_) {
            .Any => |v| v.optional,
            .Choice => |v| v.optional,
            .Repeated => |v| v.optional,
            .Block => |v| v.optional,
        };
    }

    pub fn getName(): string {
        return switch (_) {
            .Any => |v| v.name,
            .Choice => |v| v.name,
            .Repeated => |v| v.name,
            .Block => |v| v.name,
        };
    }
}

pub struct NamedCapture {
    name: string,
    node: *Asn1Node,
}

pub struct RepeatedCapture {
    name: string,
    nodes: NodePtrList = NodePtrList.empty,
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.nodes.deinit(alloc); }
}

pub struct SchemaMatchMap {
    singles: NamedCaptureList = NamedCaptureList.empty,
    repeated: RepeatedCaptureList = RepeatedCaptureList.empty,
    owned_embedded: NodePtrList = NodePtrList.empty,
    error_msg: string = "",

    pub static fn init(): SchemaMatchMap { return SchemaMatchMap{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.singles.deinit(alloc);
        for (i of 0.._.repeated.items.len) _.repeated.items[i].deinit(alloc);
        _.repeated.deinit(alloc);
        for (ptr of _.owned_embedded.items) {
            ptr.deinit(alloc);
            unsafe { alloc.destroy(ptr); }
        }
        _.owned_embedded.deinit(alloc);
    }

    pub fn set(*_, alloc: std.mem.Allocator, name: string, node: *Asn1Node): void! {
        for (i of 0.._.singles.items.len) {
            if (std.mem.eql(u8, _.singles.items[i].name, name)) {
                _.singles.items[i].node = node;
                return;
            }
        }
        try _.singles.append(alloc, NamedCapture{ name: name, node: node });
    }

    pub fn remove(*_, name: string) {
        let i: usize = 0;
        while (i < _.singles.items.len) {
            if (std.mem.eql(u8, _.singles.items[i].name, name)) {
                * = _.singles.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    pub fn get(name: string): (*Asn1Node)? {
        for (item of _.singles.items) {
            if (std.mem.eql(u8, item.name, name)) return item.node;
        }
        return null;
    }

    pub fn pushRepeated(*_, alloc: std.mem.Allocator, name: string, node: *Asn1Node): void! {
        for (i of 0.._.repeated.items.len) {
            if (std.mem.eql(u8, _.repeated.items[i].name, name)) {
                try _.repeated.items[i].nodes.append(alloc, node);
                return;
            }
        }
        let rc = RepeatedCapture{ name: name };
        try rc.nodes.append(alloc, node);
        try _.repeated.append(alloc, rc);
    }

    pub fn getRepeated(name: string): ([]const *Asn1Node)? {
        for (item of _.repeated.items) {
            if (std.mem.eql(u8, item.name, name)) return item.nodes.items;
        }
        return null;
    }

    pub fn adoptEmbedded(*_, alloc: std.mem.Allocator, node: Asn1Node): (*Asn1Node)! {
        let ptr = try unsafe { alloc.create(Asn1Node) };
        ptr.* = node;
        try _.owned_embedded.append(alloc, ptr);
        return ptr;
    }
}

pub struct CompareSchemaResult {
    verified: bool,
    name: string = "",
    error_msg: string = "",
    diagnostic: DerDiagnostic? = null,
}

pub struct VerifySchemaResult {
    verified: bool,
    name: string = "",
    error_msg: string = "",
    diagnostic: DerDiagnostic? = null,
    parsed: FromBerResult? = null,
    matches: SchemaMatchMap = SchemaMatchMap{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.matches.deinit(alloc);
        if (_.parsed != null) {
            _.parsed.?.deinit(alloc);
            _.parsed = null;
        }
    }
}

fn trimSpaces(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isSpace(s[start])) start += 1;
    while (end > start && isSpace(s[end - 1])) end -= 1;
    return s[start..end];
}

pub fn compareSchemaWithContext(
    alloc: std.mem.Allocator,
    matches: *SchemaMatchMap,
    input_data: *Asn1Node,
    input_schema: SchemaNode,
    parse_ctx: *ParseContext,
    options: ParseOptions
): CompareSchemaResult! {
    switch (input_schema) {
        .Choice => |ch| {
            let last_diag: DerDiagnostic? = null;
            for (alt of ch.value) {
                const res = try compareSchemaWithContext(alloc, matches, input_data, alt, parse_ctx, options);
                if (res.verified) return CompareSchemaResult{ verified: true };
                if (res.diagnostic != null) last_diag = res.diagnostic;
            }
            return CompareSchemaResult{
                verified: false,
                name: ch.name,
                error_msg: "Wrong values for Choice type",
                diagnostic: last_diag,
            };
        },
        .Any => |a| {
            const trimmed = trimSpaces(a.name);
            if (trimmed.len > 0) try matches.set(alloc, trimmed, input_data);
            return CompareSchemaResult{ verified: true };
        },
        .Repeated => |rep| {
            return compareSchemaWithContext(alloc, matches, input_data, rep.value.*, parse_ctx, options);
        },
        .Block => |blk| {
            let schema_id = LocalIdentificationBlock.initWithTag(blk.tag_class, blk.tag_number, blk.is_constructed);
            schema_id.hex.is_hex_only = blk.is_hex_only;
            if (blk.value_hex_view.len > 0) try schema_id.hex.setValueHex(alloc, blk.value_hex_view);
            defer schema_id.deinit(alloc);

            const encoded_id = try schema_id.toBER(alloc, false);
            defer { unsafe { alloc.free(encoded_id); } }
            if (encoded_id.len == 0) {
                return CompareSchemaResult{ verified: false, error_msg: "Error encoding idBlock for ASN.1 schema" };
            }
            if (try schema_id.fromBER(alloc, encoded_id, 0, @as(isize, @intCast(encoded_id.len)), null) == -1) {
                return CompareSchemaResult{ verified: false, error_msg: "Error decoding idBlock for ASN.1 schema" };
            }

            const data_id = input_data.idBlockMut();
            if (schema_id.tag_class != data_id.tag_class) return CompareSchemaResult{ verified: false };
            if (schema_id.tag_number != data_id.tag_number) return CompareSchemaResult{ verified: false };
            if (schema_id.is_constructed != data_id.is_constructed) return CompareSchemaResult{ verified: false };
            if (schema_id.hex.is_hex_only != data_id.hex.is_hex_only) return CompareSchemaResult{ verified: false };
            if (schema_id.hex.is_hex_only && !bytesEqual(schema_id.hex.value_hex_view, data_id.hex.value_hex_view)) {
                return CompareSchemaResult{ verified: false };
            }

            const trimmed_name = trimSpaces(blk.name);
            if (trimmed_name.len > 0) try matches.set(alloc, trimmed_name, input_data);

            if (blk.is_constructed) {
                const empty_list = NodePtrList.empty;
                const data_children = input_data.children() orelse empty_list.items;
                if (blk.children.len == 0) return CompareSchemaResult{ verified: true };

                const is_repeated_first = (blk.children[0] == .Repeated);
                const max_len: usize = if (is_repeated_first) data_children.len else blk.children.len;
                if (max_len == 0) return CompareSchemaResult{ verified: true };

                if (data_children.len == 0 && blk.children.len != 0) {
                    let all_opt = true;
                    for (sc of blk.children) { if (!sc.isOptional()) { all_opt = false; break; } }
                    if (all_opt) return CompareSchemaResult{ verified: true };
                    if (trimmed_name.len > 0) matches.remove(trimmed_name);
                    matches.error_msg = "Inconsistent object length";
                    return CompareSchemaResult{ verified: false, name: trimmed_name, error_msg: "Inconsistent object length" };
                }

                let admission: usize = 0;
                let last_res = CompareSchemaResult{ verified: true };
                let i: usize = 0; while (i < max_len) : (i += 1) {
                    if (i - admission >= data_children.len) {
                        if (!blk.children[i].isOptional()) {
                            if (trimmed_name.len > 0) matches.remove(trimmed_name);
                            matches.error_msg = "Inconsistent length between ASN.1 data and schema";
                            return CompareSchemaResult{ verified: false, name: trimmed_name, error_msg: "Inconsistent length between ASN.1 data and schema" };
                        }
                    } else if (is_repeated_first) {
                        const rep = blk.children[0].Repeated;
                        last_res = try compareSchemaWithContext(alloc, matches, data_children[i], rep.value.*, parse_ctx, options);
                        if (!last_res.verified) {
                            if (rep.optional) { admission += 1; } else {
                                if (trimmed_name.len > 0) matches.remove(trimmed_name);
                                return last_res;
                            }
                        } else if (rep.name.len > 0) {
                            try matches.pushRepeated(alloc, rep.name, data_children[i]);
                        }
                    } else {
                        last_res = try compareSchemaWithContext(alloc, matches, data_children[i - admission], blk.children[i], parse_ctx, options);
                        if (!last_res.verified) {
                            if (blk.children[i].isOptional()) { admission += 1; } else {
                                if (trimmed_name.len > 0) matches.remove(trimmed_name);
                                return last_res;
                            }
                        }
                    }
                }
                if (!last_res.verified && !is_repeated_first && !blk.children[max_len - 1].isOptional()) {
                    if (trimmed_name.len > 0) matches.remove(trimmed_name);
                    return CompareSchemaResult{ verified: false, name: trimmed_name, error_msg: last_res.error_msg, diagnostic: last_res.diagnostic };
                }
                return CompareSchemaResult{ verified: true };
            }

            if (ps := blk.primitive_schema) {
                if (raw := input_data.valueHexView()) {
                    const sub_opts = ParseOptions{
                        max_depth: options.max_depth,
                        max_nodes: options.max_nodes,
                        max_content_length: options.max_content_length,
                        encoding_rules: options.encoding_rules,
                        require_full_input: options.require_full_input,
                        parse_embedded: options.parse_embedded,
                        copy_input: false,
                        has_explicit_limits: options.has_explicit_limits,
                    };
                    let sub_res = try fromBERWithContext(alloc, raw, sub_opts, parse_ctx, true);
                    if (sub_res.offset == -1) {
                        const err = sub_res.result.errorMsg();
                        const diag = sub_res.diagnostic;
                        sub_res.deinit(alloc);
                        if (trimmed_name.len > 0) matches.remove(trimmed_name);
                        return CompareSchemaResult{ verified: false, name: trimmed_name, error_msg: err, diagnostic: diag };
                    }
                    const owned_ptr = try matches.adoptEmbedded(alloc, sub_res.result);
                    return compareSchemaWithContext(alloc, matches, owned_ptr, ps.*, parse_ctx, options);
                }
            }
            return CompareSchemaResult{ verified: true };
        },
    }
}

pub fn compareSchema(
    alloc: std.mem.Allocator,
    matches: *SchemaMatchMap,
    input_data: *Asn1Node,
    input_schema: SchemaNode
): CompareSchemaResult! {
    let ctx = ParseContext.fromOptions(ParseOptions{});
    return compareSchemaWithContext(alloc, matches, input_data, input_schema, *ctx, ParseOptions{});
}

pub fn verifySchema(alloc: std.mem.Allocator, input_buffer: []const u8, input_schema: SchemaNode): VerifySchemaResult! {
    return verifySchemaWithOptions(alloc, input_buffer, input_schema, ParseOptions{});
}

pub fn verifySchemaWithOptions(
    alloc: std.mem.Allocator,
    input_buffer: []const u8,
    input_schema: SchemaNode,
    options: ParseOptions
): VerifySchemaResult! {
    let ctx = ParseContext.fromOptions(options);
    let out = VerifySchemaResult{ verified: false, matches: SchemaMatchMap.init() };
    let asn1 = try fromBERWithContext(alloc, input_buffer, options, *ctx, false);
    if (asn1.offset == -1) {
        out.error_msg = asn1.result.errorMsg();
        out.diagnostic = asn1.diagnostic;
        out.parsed = asn1;
        return out;
    }
    out.parsed = asn1;
    const cmp = try compareSchemaWithContext(alloc, *out.matches, *out.parsed.?.result, input_schema, *ctx, options);
    out.verified = cmp.verified;
    out.name = cmp.name;
    out.error_msg = cmp.error_msg;
    out.diagnostic = cmp.diagnostic;
    return out;
}
