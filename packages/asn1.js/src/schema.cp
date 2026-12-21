// asn1.js/src/schema.cp — Declarative ASN.1 schema node definitions and entity encode/decode API
const std = @import("std");
import { strEq } from "cap:ascii";
import { Asn1Error, TagClass } from "./constants.cp";
import { Reporter } from "./reporter.cp";
import { DecoderBuffer } from "./buffer.cp";
import { Asn1Value, Asn1ValueKind, DERDecoder, decodeDerValue } from "./derDecoder.cp";
import { DEREncoder, encodeDerValue } from "./derEncoder.cp";
import { PEMEncoder, PEMDecoder } from "./pem.cp";

pub enum SchemaFieldKind {
    Any,
    Null,
    Bool,
    Int,
    BitStr,
    OctStr,
    ObjId,
    Utf8Str,
    PrintStr,
    Ia5Str,
    UtcTime,
    GenTime,
    Seq,
    Set,
    Explicit,
    Implicit,
}

pub struct SchemaField {
    pub key: []const u8,
    pub kind: SchemaFieldKind,
    pub optional: bool = false,
    pub explicit_tag: u32? = null,
    pub implicit_tag: u32? = null,
}

pub struct DecodedNamedField {
    pub key: []const u8,
    pub value: Asn1Value,
}

pub struct DecodedSchemaObject {
    pub fields: []DecodedNamedField,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.fields.len) {
            _.fields[i].value.deinit(allocator);
            i += 1;
        }
        unsafe { allocator.free(_.fields); }
    }

    pub fn get(*_, key: []const u8): (*const Asn1Value)? {
        let i: usize = 0;
        while (i < _.fields.len) {
            if (strEq(_.fields[i].key, key)) {
                return &_.fields[i].value;
            }
            i += 1;
        }
        return null;
    }
}

fn matchesSchemaField(val: *const Asn1Value, field: SchemaField): bool {
    if (exp := field.explicit_tag) {
        return val.tag_class == TagClass.Context && val.tag_num == exp;
    }
    if (imp := field.implicit_tag) {
        return val.tag_class == TagClass.Context && val.tag_num == imp;
    }
    return match (field.kind) {
        .Any => true,
        .Null => val.kind == Asn1ValueKind.Null,
        .Bool => val.kind == Asn1ValueKind.Bool,
        .Int => val.kind == Asn1ValueKind.Int || val.kind == Asn1ValueKind.BigInt,
        .BitStr => val.kind == Asn1ValueKind.BitStr,
        .OctStr => val.kind == Asn1ValueKind.OctStr,
        .ObjId => val.kind == Asn1ValueKind.ObjId,
        .Utf8Str => val.kind == Asn1ValueKind.Utf8Str,
        .PrintStr => val.kind == Asn1ValueKind.PrintStr,
        .Ia5Str => val.kind == Asn1ValueKind.Ia5Str,
        .UtcTime => val.kind == Asn1ValueKind.UtcTime,
        .GenTime => val.kind == Asn1ValueKind.GenTime,
        .Seq => val.kind == Asn1ValueKind.Seq,
        .Set => val.kind == Asn1ValueKind.Set,
        .Explicit, .Implicit => val.tag_class == TagClass.Context,
    };
}

/// Declarative ASN.1 Entity (`asn1.define(name, schema)`) supporting DER & PEM encode/decode.
pub struct Asn1Entity {
    pub name: []const u8,
    pub fields: []const SchemaField,

    pub static fn define(name: []const u8, fields: []const SchemaField): Asn1Entity {
        return Asn1Entity{ name: name, fields: fields };
    }

    /// Decode a DER SEQUENCE according to this entity's declarative field schema.
    pub fn decodeDer(allocator: std.mem.Allocator, data: []const u8, reporter: (*Reporter)?): !DecodedSchemaObject {
        let buf = if (reporter != null) DecoderBuffer.initWithReporter(data, reporter.?) else DecoderBuffer.init(data);
        let root = try decodeDerValue(allocator, &buf);
        if (root.kind != Asn1ValueKind.Seq) {
            root.deinit(allocator);
            if (rep := reporter) {
                rep.recordError("Expected top-level SEQUENCE") catch {};
            }
            return Asn1Error.SchemaMismatch;
        }

        let out = std.ArrayList(DecodedNamedField).empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) { out.items[k].value.deinit(allocator); k += 1; }
            out.deinit(allocator);
        }

        let child_idx: usize = 0;
        let f_idx: usize = 0;
        while (f_idx < _.fields.len) {
            const spec = _.fields[f_idx];
            if (child_idx < root.children.len && matchesSchemaField(&root.children[child_idx], spec)) {
                try out.append(allocator, DecodedNamedField{
                    key: spec.key,
                    value: root.children[child_idx],
                });
                // Transfer ownership out of root.children
                root.children[child_idx] = Asn1Value{ kind: Asn1ValueKind.Null };
                child_idx += 1;
            } else if (!spec.optional) {
                if (rep := reporter) {
                    const prev = rep.enterKey(spec.key) catch 0;
                    rep.recordError("Missing or mismatched required ASN.1 field") catch {};
                    rep.leaveKey(prev);
                }
                root.deinit(allocator);
                return Asn1Error.MissingRequiredField;
            }
            f_idx += 1;
        }
        root.deinit(allocator);
        return DecodedSchemaObject{ fields: try out.toOwnedSlice(allocator) };
    }

    /// Encode a top-level ASN.1 value as DER or PEM (`enc = "der"` or `"pem"`).
    pub fn encode(allocator: std.mem.Allocator, val: *const Asn1Value, enc: []const u8, pem_label: ([]const u8)?): ![]u8 {
        if (strEq(enc, "pem")) {
            return try PEMEncoder.encode(allocator, val, pem_label ?? _.name);
        }
        return try DEREncoder.encode(allocator, val);
    }

    /// Decode a DER or PEM payload into a generic `Asn1Value` tree.
    pub fn decodeValue(allocator: std.mem.Allocator, data: []const u8, enc: []const u8, pem_label: ([]const u8)?): !Asn1Value {
        if (strEq(enc, "pem")) {
            return try PEMDecoder.decode(allocator, data, pem_label ?? _.name);
        }
        return try DERDecoder.decode(allocator, data);
    }
}

pub fn define(name: []const u8, fields: []const SchemaField): Asn1Entity {
    return Asn1Entity.define(name, fields);
}
