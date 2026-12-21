// packages/asn1js/src/constructed.cp
// Constructed ASN.1 containers (Constructed, Sequence, Asn1Set/Set, OctetString, BitString)
// and the polymorphic Asn1Node tagged union supporting arbitrary recursive ASN.1 trees.

const std = @import("std");
import {
    TAG_CLASS_UNIVERSAL,
    TAG_CLASS_CONTEXT_SPECIFIC,
    TAG_BIT_STRING,
    TAG_OCTET_STRING,
    TAG_SEQUENCE,
    TAG_SET,
    OCTET_STRING_NAME,
    BIT_STRING_NAME,
    U8List,
    SliceList,
    BlockKind,
    blockKindName,
    ViewWriter,
    bytesEqual,
    bytesToHex,
    concatBuffers,
    indentLines,
} from "./common.cp";
import { LocalBaseBlock, HexBlock, LocalIdentificationBlock, LocalLengthBlock, BaseBlock } from "./blocks.cp";
import { Primitive, EndOfContent, Null, Boolean, Integer, Enumerated, ObjectIdentifier, RelativeObjectIdentifier } from "./primitives.cp";
import {
    Utf8String, BmpString, UniversalString, NumericString, PrintableString,
    TeletexString, VideotexString, IA5String, GraphicString, VisibleString,
    GeneralString, CharacterString,
} from "./strings.cp";
import { UTCTime, GeneralizedTime, DATE, TimeOfDay, DateTime, Duration, TIME } from "./time.cp";

pub type NodePtrList = std.ArrayListUnmanaged(*Asn1Node);

// ============================================================================
// Constructed, Sequence, Asn1Set (re-exported as Set)
// ============================================================================

pub struct LocalConstructedValueBlock {
    base: LocalBaseBlock = LocalBaseBlock{},
    value: NodePtrList = NodePtrList.empty,
    is_indefinite_form: bool = false,

    pub static fn init(): LocalConstructedValueBlock { return LocalConstructedValueBlock{}; }
    pub static fn blockName(): string { return "ConstructedValueBlock"; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (child of _.value.items) {
            child.deinit(alloc);
            unsafe { alloc.destroy(child); }
        }
        _.value.deinit(alloc);
        _.base.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, node: Asn1Node): void! {
        let ptr = try unsafe { alloc.create(Asn1Node) };
        ptr.* = node;
        try _.value.append(alloc, ptr);
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        for (child of _.value.items) try child.toBERWithWriter(alloc, size_only, writer);
    }
}

pub struct Constructed {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, 0, true),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalConstructedValueBlock = LocalConstructedValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn init(): Constructed { return Constructed{}; }
    pub static fn blockName(): string { return "CONSTRUCTED"; }
    pub static fn initTagged(tag_class: i32, tag_number: i64): Constructed {
        return Constructed{ id_block: LocalIdentificationBlock.initWithTag(tag_class, tag_number, true) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc);
        _.id_block.deinit(alloc);
        _.len_block.deinit(alloc);
        _.value_block.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, node: Asn1Node): void! { try _.value_block.push(alloc, node); }

    pub fn prepareIndefiniteForm(*_): bool {
        for (child of _.value_block.value.items) {
            if (child.prepareIndefiniteForm()) _.len_block.is_indefinite_form = true;
        }
        return _.len_block.is_indefinite_form;
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        * = _.prepareIndefiniteForm();
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const id_buf = try _.id_block.toBER(alloc, size_only);
        defer { unsafe { alloc.free(id_buf); } }
        try writer.write(alloc, id_buf);
        if (_.len_block.is_indefinite_form) {
            try writer.writeByte(alloc, if (size_only) 0 else 0x80);
            try _.value_block.toBERWithWriter(alloc, size_only, writer);
            try writer.writeZeros(alloc, 2);
        } else {
            const val_buf = try _.value_block.toBER(alloc, size_only);
            defer { unsafe { alloc.free(val_buf); } }
            _.len_block.length = val_buf.len;
            const len_buf = try _.len_block.toBER(alloc, size_only);
            defer { unsafe { alloc.free(len_buf); } }
            try writer.write(alloc, len_buf);
            try writer.write(alloc, val_buf);
        }
    }

    pub fn onAsciiEncodingWithName(alloc: std.mem.Allocator, display_name: string): ([]u8)! {
        let out = U8List.empty;
        errdefer out.deinit(alloc);
        if (_.id_block.tag_class == TAG_CLASS_CONTEXT_SPECIFIC) {
            const hdr = try std.fmt.allocPrint(alloc, "[{d}] :", .{ _.id_block.tag_number });
            defer { unsafe { alloc.free(hdr); } }
            try out.appendSlice(alloc, hdr);
        } else {
            try out.appendSlice(alloc, display_name);
            try out.appendSlice(alloc, " :");
        }
        for (child of _.value_block.value.items) {
            const child_ascii = try child.onAsciiEncoding(alloc);
            defer { unsafe { alloc.free(child_ascii); } }
            const indented = try indentLines(alloc, child_ascii);
            defer { unsafe { alloc.free(indented); } }
            try out.append(alloc, '\n');
            try out.appendSlice(alloc, indented);
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.onAsciiEncodingWithName(alloc, "CONSTRUCTED"); }
}

pub struct Sequence {
    inner: Constructed = Constructed.initTagged(TAG_CLASS_UNIVERSAL, TAG_SEQUENCE),
    pub static fn init(): Sequence { return Sequence{}; }
    pub static fn blockName(): string { return "SEQUENCE"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn push(*_, alloc: std.mem.Allocator, node: Asn1Node): void! { try _.inner.push(alloc, node); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.inner.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.inner.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.inner.onAsciiEncodingWithName(alloc, "SEQUENCE"); }
}

pub struct Asn1Set {
    inner: Constructed = Constructed.initTagged(TAG_CLASS_UNIVERSAL, TAG_SET),
    pub static fn init(): Asn1Set { return Asn1Set{}; }
    pub static fn blockName(): string { return "SET"; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.inner.deinit(alloc); }
    pub fn push(*_, alloc: std.mem.Allocator, node: Asn1Node): void! { try _.inner.push(alloc, node); }
    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! { return _.inner.toBER(alloc, size_only); }
    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! { return _.inner.toBERWithWriter(alloc, size_only, writer); }
    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! { return _.inner.onAsciiEncodingWithName(alloc, "SET"); }
}

// ============================================================================
// OctetString (UNIVERSAL 4 — primitive & constructed)
// ============================================================================

pub struct LocalOctetStringValueBlock {
    hex: HexBlock = HexBlock{},
    constructed: LocalConstructedValueBlock = LocalConstructedValueBlock{},
    is_constructed: bool = false,

    pub static fn init(): LocalOctetStringValueBlock { return LocalOctetStringValueBlock{}; }
    pub static fn blockName(): string { return "OctetStringValueBlock"; }
    pub static fn initBytes(alloc: std.mem.Allocator, data: []const u8): LocalOctetStringValueBlock! {
        return LocalOctetStringValueBlock{ hex: try HexBlock.initWithBytes(alloc, data, true), is_constructed: false };
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hex.deinit(alloc); _.constructed.deinit(alloc); }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.is_constructed) return _.constructed.toBER(alloc, size_only);
        if (size_only) {
            let out = try unsafe { alloc.alloc(u8, _.hex.value_hex_view.len) };
            @memset(out, 0);
            return out;
        }
        return unsafe { alloc.dupe(u8, _.hex.value_hex_view) };
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        if (_.is_constructed) { try _.constructed.toBERWithWriter(alloc, size_only, writer); return; }
        const buf = try _.toBER(alloc, size_only);
        defer { unsafe { alloc.free(buf); } }
        try writer.write(alloc, buf);
    }
}

pub struct OctetString {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_OCTET_STRING, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalOctetStringValueBlock = LocalOctetStringValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn initEmpty(): OctetString { return OctetString{}; }
    pub static fn blockName(): string { return OCTET_STRING_NAME; }
    pub static fn init(alloc: std.mem.Allocator, data: []const u8): OctetString! {
        return OctetString{ value_block: try LocalOctetStringValueBlock.initBytes(alloc, data) };
    }
    pub static fn initConstructed(): OctetString {
        return OctetString{
            id_block: LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_OCTET_STRING, true),
            value_block: LocalOctetStringValueBlock{ is_constructed: true },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc);
    }

    pub fn getValue(alloc: std.mem.Allocator): ([]u8)! {
        if (!_.id_block.is_constructed) return unsafe { alloc.dupe(u8, _.value_block.hex.value_hex_view) };
        let parts = SliceList.empty;
        defer parts.deinit(alloc);
        for (child of _.value_block.constructed.value.items) {
            switch (child.*) {
                .OctetString => |*os| try parts.append(alloc, os.value_block.hex.value_hex_view),
                else => {},
            }
        }
        return concatBuffers(alloc, parts.items);
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const id_buf = try _.id_block.toBER(alloc, size_only);
        defer { unsafe { alloc.free(id_buf); } }
        try writer.write(alloc, id_buf);
        if (_.len_block.is_indefinite_form) {
            try writer.writeByte(alloc, if (size_only) 0 else 0x80);
            try _.value_block.toBERWithWriter(alloc, size_only, writer);
            try writer.writeZeros(alloc, 2);
        } else {
            const val_buf = try _.value_block.toBER(alloc, size_only);
            defer { unsafe { alloc.free(val_buf); } }
            _.len_block.length = val_buf.len;
            const len_buf = try _.len_block.toBER(alloc, size_only);
            defer { unsafe { alloc.free(len_buf); } }
            try writer.write(alloc, len_buf);
            try writer.write(alloc, val_buf);
        }
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        if (_.value_block.is_constructed || _.value_block.constructed.value.items.len > 0) {
            let out = U8List.empty;
            errdefer out.deinit(alloc);
            try out.appendSlice(alloc, "OCTET STRING :");
            for (child of _.value_block.constructed.value.items) {
                const ca = try child.onAsciiEncoding(alloc);
                defer { unsafe { alloc.free(ca); } }
                const ind = try indentLines(alloc, ca);
                defer { unsafe { alloc.free(ind); } }
                try out.append(alloc, '\n');
                try out.appendSlice(alloc, ind);
            }
            return out.toOwnedSlice(alloc);
        }
        const hx = try bytesToHex(alloc, _.value_block.hex.value_hex_view);
        defer { unsafe { alloc.free(hx); } }
        return std.fmt.allocPrint(alloc, "OCTET STRING : {s}", .{ hx });
    }
}

// ============================================================================
// BitString (UNIVERSAL 3 — primitive & constructed, unusedBits 0..7)
// ============================================================================

pub struct LocalBitStringValueBlock {
    hex: HexBlock = HexBlock{},
    constructed: LocalConstructedValueBlock = LocalConstructedValueBlock{},
    unused_bits: u8 = 0,
    is_constructed: bool = false,

    pub static fn init(): LocalBitStringValueBlock { return LocalBitStringValueBlock{}; }
    pub static fn blockName(): string { return "BitStringValueBlock"; }
    pub static fn initBytes(alloc: std.mem.Allocator, data: []const u8, unused_bits: u8): LocalBitStringValueBlock! {
        let blk = LocalBitStringValueBlock{
            hex: try HexBlock.initWithBytes(alloc, data, true),
            unused_bits: unused_bits,
            is_constructed: false,
        };
        blk.hex.base.block_length = data.len;
        return blk;
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.hex.deinit(alloc); _.constructed.deinit(alloc); }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        if (_.is_constructed) return _.constructed.toBER(alloc, size_only);
        if (size_only) {
            let out = try unsafe { alloc.alloc(u8, _.hex.value_hex_view.len + 1) };
            @memset(out, 0);
            return out;
        }
        if (_.hex.value_hex_view.len == 0) {
            let empty = try unsafe { alloc.alloc(u8, 1) };
            empty[0] = 0;
            return empty;
        }
        let ret = try unsafe { alloc.alloc(u8, _.hex.value_hex_view.len + 1) };
        ret[0] = _.unused_bits;
        @memcpy(ret[1..], _.hex.value_hex_view);
        return ret;
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        if (_.is_constructed) { try _.constructed.toBERWithWriter(alloc, size_only, writer); return; }
        const buf = try _.toBER(alloc, size_only);
        defer { unsafe { alloc.free(buf); } }
        try writer.write(alloc, buf);
    }
}

pub struct BitString {
    base: LocalBaseBlock = LocalBaseBlock{},
    id_block: LocalIdentificationBlock = LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_BIT_STRING, false),
    len_block: LocalLengthBlock = LocalLengthBlock{},
    value_block: LocalBitStringValueBlock = LocalBitStringValueBlock{},
    name: string = "",
    optional: bool = false,

    pub static fn initEmpty(): BitString { return BitString{}; }
    pub static fn blockName(): string { return BIT_STRING_NAME; }
    pub static fn init(alloc: std.mem.Allocator, data: []const u8, unused_bits: u8): BitString! {
        return BitString{ value_block: try LocalBitStringValueBlock.initBytes(alloc, data, unused_bits) };
    }
    pub static fn initConstructed(): BitString {
        return BitString{
            id_block: LocalIdentificationBlock.initWithTag(TAG_CLASS_UNIVERSAL, TAG_BIT_STRING, true),
            value_block: LocalBitStringValueBlock{ is_constructed: true },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc); _.id_block.deinit(alloc); _.len_block.deinit(alloc); _.value_block.deinit(alloc);
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        const id_buf = try _.id_block.toBER(alloc, size_only);
        defer { unsafe { alloc.free(id_buf); } }
        try writer.write(alloc, id_buf);
        if (_.len_block.is_indefinite_form) {
            try writer.writeByte(alloc, if (size_only) 0 else 0x80);
            try _.value_block.toBERWithWriter(alloc, size_only, writer);
            try writer.writeZeros(alloc, 2);
        } else {
            const val_buf = try _.value_block.toBER(alloc, size_only);
            defer { unsafe { alloc.free(val_buf); } }
            _.len_block.length = val_buf.len;
            const len_buf = try _.len_block.toBER(alloc, size_only);
            defer { unsafe { alloc.free(len_buf); } }
            try writer.write(alloc, len_buf);
            try writer.write(alloc, val_buf);
        }
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        if (_.value_block.is_constructed || _.value_block.constructed.value.items.len > 0) {
            let out = U8List.empty;
            errdefer out.deinit(alloc);
            try out.appendSlice(alloc, "BIT STRING :");
            for (child of _.value_block.constructed.value.items) {
                const ca = try child.onAsciiEncoding(alloc);
                defer { unsafe { alloc.free(ca); } }
                const ind = try indentLines(alloc, ca);
                defer { unsafe { alloc.free(ind); } }
                try out.append(alloc, '\n');
                try out.appendSlice(alloc, ind);
            }
            return out.toOwnedSlice(alloc);
        }
        const raw = _.value_block.hex.value_hex_view;
        const total_bits = raw.len * 8;
        const used_bits = if (total_bits >= _.value_block.unused_bits) total_bits - _.value_block.unused_bits else 0;
        let bits = try unsafe { alloc.alloc(u8, used_bits) };
        defer { unsafe { alloc.free(bits); } }
        for (i of 0..used_bits) {
            const shift: u3 = @intCast(7 - (i % 8));
            bits[i] = if (((raw[i / 8] >> shift) & 1) != 0) '1' else '0';
        }
        return std.fmt.allocPrint(alloc, "BIT STRING : {s}", .{ bits });
    }
}

// ============================================================================
// Asn1Node: Unified Polymorphic Tagged Union for All ASN.1 Types
// ============================================================================

pub union(BlockKind) Asn1Node {
    BaseBlock: BaseBlock, Primitive: Primitive, Constructed: Constructed,
    EndOfContent: EndOfContent, Null: Null, Boolean: Boolean, Integer: Integer,
    Enumerated: Enumerated, BitString: BitString, OctetString: OctetString,
    ObjectIdentifier: ObjectIdentifier, RelativeObjectIdentifier: RelativeObjectIdentifier,
    Sequence: Sequence, Set: Asn1Set, Utf8String: Utf8String, BmpString: BmpString,
    UniversalString: UniversalString, NumericString: NumericString,
    PrintableString: PrintableString, TeletexString: TeletexString,
    VideotexString: VideotexString, IA5String: IA5String, GraphicString: GraphicString,
    VisibleString: VisibleString, GeneralString: GeneralString,
    CharacterString: CharacterString, UTCTime: UTCTime, GeneralizedTime: GeneralizedTime,
    DATE: DATE, TimeOfDay: TimeOfDay, DateTime: DateTime, Duration: Duration, TIME: TIME,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .BaseBlock => |*v| v.deinit(alloc), .Primitive => |*v| v.deinit(alloc),
            .Constructed => |*v| v.deinit(alloc), .EndOfContent => |*v| v.deinit(alloc),
            .Null => |*v| v.deinit(alloc), .Boolean => |*v| v.deinit(alloc),
            .Integer => |*v| v.deinit(alloc), .Enumerated => |*v| v.deinit(alloc),
            .BitString => |*v| v.deinit(alloc), .OctetString => |*v| v.deinit(alloc),
            .ObjectIdentifier => |*v| v.deinit(alloc), .RelativeObjectIdentifier => |*v| v.deinit(alloc),
            .Sequence => |*v| v.deinit(alloc), .Set => |*v| v.deinit(alloc),
            .Utf8String => |*v| v.deinit(alloc), .BmpString => |*v| v.deinit(alloc),
            .UniversalString => |*v| v.deinit(alloc), .NumericString => |*v| v.deinit(alloc),
            .PrintableString => |*v| v.deinit(alloc), .TeletexString => |*v| v.deinit(alloc),
            .VideotexString => |*v| v.deinit(alloc), .IA5String => |*v| v.deinit(alloc),
            .GraphicString => |*v| v.deinit(alloc), .VisibleString => |*v| v.deinit(alloc),
            .GeneralString => |*v| v.deinit(alloc), .CharacterString => |*v| v.deinit(alloc),
            .UTCTime => |*v| v.deinit(alloc), .GeneralizedTime => |*v| v.deinit(alloc),
            .DATE => |*v| v.deinit(alloc), .TimeOfDay => |*v| v.deinit(alloc),
            .DateTime => |*v| v.deinit(alloc), .Duration => |*v| v.deinit(alloc),
            .TIME => |*v| v.deinit(alloc),
        }
    }

    pub fn blockKind(): BlockKind { return std.meta.activeTag(_); }
    pub fn blockName(): string { return blockKindName(_.blockKind()); }

    pub fn baseMut(*_): *LocalBaseBlock {
        return switch (_.*) {
            .BaseBlock => |*v| *v.base, .Primitive => |*v| *v.base,
            .Constructed => |*v| *v.base, .EndOfContent => |*v| *v.base,
            .Null => |*v| *v.base, .Boolean => |*v| *v.base,
            .Integer => |*v| *v.base, .Enumerated => |*v| *v.inner.base,
            .BitString => |*v| *v.base, .OctetString => |*v| *v.base,
            .ObjectIdentifier => |*v| *v.base, .RelativeObjectIdentifier => |*v| *v.base,
            .Sequence => |*v| *v.inner.base, .Set => |*v| *v.inner.base,
            .Utf8String => |*v| *v.inner.base, .BmpString => |*v| *v.inner.base,
            .UniversalString => |*v| *v.inner.base, .NumericString => |*v| *v.block.inner.base,
            .PrintableString => |*v| *v.block.inner.base, .TeletexString => |*v| *v.block.inner.base,
            .VideotexString => |*v| *v.block.inner.base, .IA5String => |*v| *v.block.inner.base,
            .GraphicString => |*v| *v.block.inner.base, .VisibleString => |*v| *v.block.inner.base,
            .GeneralString => |*v| *v.block.inner.base, .CharacterString => |*v| *v.block.inner.base,
            .UTCTime => |*v| *v.inner.base, .GeneralizedTime => |*v| *v.inner.base,
            .DATE => |*v| *v.utf8.inner.base, .TimeOfDay => |*v| *v.utf8.inner.base,
            .DateTime => |*v| *v.utf8.inner.base, .Duration => |*v| *v.utf8.inner.base,
            .TIME => |*v| *v.utf8.inner.base,
        };
    }

    pub fn idBlockMut(*_): *LocalIdentificationBlock {
        return switch (_.*) {
            .BaseBlock => |*v| *v.id_block, .Primitive => |*v| *v.id_block,
            .Constructed => |*v| *v.id_block, .EndOfContent => |*v| *v.id_block,
            .Null => |*v| *v.id_block, .Boolean => |*v| *v.id_block,
            .Integer => |*v| *v.id_block, .Enumerated => |*v| *v.inner.id_block,
            .BitString => |*v| *v.id_block, .OctetString => |*v| *v.id_block,
            .ObjectIdentifier => |*v| *v.id_block, .RelativeObjectIdentifier => |*v| *v.id_block,
            .Sequence => |*v| *v.inner.id_block, .Set => |*v| *v.inner.id_block,
            .Utf8String => |*v| *v.inner.id_block, .BmpString => |*v| *v.inner.id_block,
            .UniversalString => |*v| *v.inner.id_block, .NumericString => |*v| *v.block.inner.id_block,
            .PrintableString => |*v| *v.block.inner.id_block, .TeletexString => |*v| *v.block.inner.id_block,
            .VideotexString => |*v| *v.block.inner.id_block, .IA5String => |*v| *v.block.inner.id_block,
            .GraphicString => |*v| *v.block.inner.id_block, .VisibleString => |*v| *v.block.inner.id_block,
            .GeneralString => |*v| *v.block.inner.id_block, .CharacterString => |*v| *v.block.inner.id_block,
            .UTCTime => |*v| *v.inner.id_block, .GeneralizedTime => |*v| *v.inner.id_block,
            .DATE => |*v| *v.utf8.inner.id_block, .TimeOfDay => |*v| *v.utf8.inner.id_block,
            .DateTime => |*v| *v.utf8.inner.id_block, .Duration => |*v| *v.utf8.inner.id_block,
            .TIME => |*v| *v.utf8.inner.id_block,
        };
    }

    pub fn lenBlockMut(*_): *LocalLengthBlock {
        return switch (_.*) {
            .BaseBlock => |*v| *v.len_block, .Primitive => |*v| *v.len_block,
            .Constructed => |*v| *v.len_block, .EndOfContent => |*v| *v.len_block,
            .Null => |*v| *v.len_block, .Boolean => |*v| *v.len_block,
            .Integer => |*v| *v.len_block, .Enumerated => |*v| *v.inner.len_block,
            .BitString => |*v| *v.len_block, .OctetString => |*v| *v.len_block,
            .ObjectIdentifier => |*v| *v.len_block, .RelativeObjectIdentifier => |*v| *v.len_block,
            .Sequence => |*v| *v.inner.len_block, .Set => |*v| *v.inner.len_block,
            .Utf8String => |*v| *v.inner.len_block, .BmpString => |*v| *v.inner.len_block,
            .UniversalString => |*v| *v.inner.len_block, .NumericString => |*v| *v.block.inner.len_block,
            .PrintableString => |*v| *v.block.inner.len_block, .TeletexString => |*v| *v.block.inner.len_block,
            .VideotexString => |*v| *v.block.inner.len_block, .IA5String => |*v| *v.block.inner.len_block,
            .GraphicString => |*v| *v.block.inner.len_block, .VisibleString => |*v| *v.block.inner.len_block,
            .GeneralString => |*v| *v.block.inner.len_block, .CharacterString => |*v| *v.block.inner.len_block,
            .UTCTime => |*v| *v.inner.len_block, .GeneralizedTime => |*v| *v.inner.len_block,
            .DATE => |*v| *v.utf8.inner.len_block, .TimeOfDay => |*v| *v.utf8.inner.len_block,
            .DateTime => |*v| *v.utf8.inner.len_block, .Duration => |*v| *v.utf8.inner.len_block,
            .TIME => |*v| *v.utf8.inner.len_block,
        };
    }

    pub fn errorMsg(*_): string { return _.baseMut().error_msg; }
    pub fn blockLength(*_): usize { return _.baseMut().block_length; }

    pub fn valueHexView(): ([]const u8)? {
        return switch (_) {
            .BaseBlock => |v| v.value_hex.value_hex_view, .Primitive => |v| v.value_block.hex.value_hex_view,
            .Boolean => |v| v.value_block.hex.value_hex_view, .Integer => |v| v.value_block.hex.value_hex_view,
            .Enumerated => |v| v.inner.value_block.hex.value_hex_view, .BitString => |v| v.value_block.hex.value_hex_view,
            .OctetString => |v| v.value_block.hex.value_hex_view, .Utf8String => |v| v.inner.value_hex.value_hex_view,
            .BmpString => |v| v.inner.value_hex.value_hex_view, .UniversalString => |v| v.inner.value_hex.value_hex_view,
            .NumericString => |v| v.block.inner.value_hex.value_hex_view, .PrintableString => |v| v.block.inner.value_hex.value_hex_view,
            .TeletexString => |v| v.block.inner.value_hex.value_hex_view, .VideotexString => |v| v.block.inner.value_hex.value_hex_view,
            .IA5String => |v| v.block.inner.value_hex.value_hex_view, .GraphicString => |v| v.block.inner.value_hex.value_hex_view,
            .VisibleString => |v| v.block.inner.value_hex.value_hex_view, .GeneralString => |v| v.block.inner.value_hex.value_hex_view,
            .CharacterString => |v| v.block.inner.value_hex.value_hex_view, .UTCTime => |v| v.inner.value_hex.value_hex_view,
            .GeneralizedTime => |v| v.inner.value_hex.value_hex_view, .DATE => |v| v.utf8.inner.value_hex.value_hex_view,
            .TimeOfDay => |v| v.utf8.inner.value_hex.value_hex_view, .DateTime => |v| v.utf8.inner.value_hex.value_hex_view,
            .Duration => |v| v.utf8.inner.value_hex.value_hex_view, .TIME => |v| v.utf8.inner.value_hex.value_hex_view,
            else => null,
        };
    }

    pub fn children(): ([]const *Asn1Node)? {
        return switch (_) {
            .Constructed => |v| v.value_block.value.items,
            .Sequence => |v| v.inner.value_block.value.items,
            .Set => |v| v.inner.value_block.value.items,
            .OctetString => |v| v.value_block.constructed.value.items,
            .BitString => |v| v.value_block.constructed.value.items,
            else => null,
        };
    }

    pub fn prepareIndefiniteForm(*_): bool {
        return switch (_.*) {
            .Constructed => |*v| v.prepareIndefiniteForm(),
            .Sequence => |*v| v.inner.prepareIndefiniteForm(),
            .Set => |*v| v.inner.prepareIndefiniteForm(),
            else => _.lenBlockMut().is_indefinite_form,
        };
    }

    pub fn toBER(*_, alloc: std.mem.Allocator, size_only: bool): ([]u8)! {
        * = _.prepareIndefiniteForm();
        let writer = ViewWriter.init();
        defer writer.deinit(alloc);
        try _.toBERWithWriter(alloc, size_only, *writer);
        return writer.final(alloc);
    }

    pub fn toBERWithWriter(*_, alloc: std.mem.Allocator, size_only: bool, writer: *ViewWriter): void! {
        switch (_.*) {
            .BaseBlock => |*v| try v.toBERWithWriter(alloc, size_only, writer), .Primitive => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .Constructed => |*v| try v.toBERWithWriter(alloc, size_only, writer), .EndOfContent => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .Null => |*v| try v.toBERWithWriter(alloc, size_only, writer), .Boolean => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .Integer => |*v| try v.toBERWithWriter(alloc, size_only, writer), .Enumerated => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .BitString => |*v| try v.toBERWithWriter(alloc, size_only, writer), .OctetString => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .ObjectIdentifier => |*v| try v.toBERWithWriter(alloc, size_only, writer), .RelativeObjectIdentifier => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .Sequence => |*v| try v.toBERWithWriter(alloc, size_only, writer), .Set => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .Utf8String => |*v| try v.toBERWithWriter(alloc, size_only, writer), .BmpString => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .UniversalString => |*v| try v.toBERWithWriter(alloc, size_only, writer), .NumericString => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .PrintableString => |*v| try v.toBERWithWriter(alloc, size_only, writer), .TeletexString => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .VideotexString => |*v| try v.toBERWithWriter(alloc, size_only, writer), .IA5String => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .GraphicString => |*v| try v.toBERWithWriter(alloc, size_only, writer), .VisibleString => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .GeneralString => |*v| try v.toBERWithWriter(alloc, size_only, writer), .CharacterString => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .UTCTime => |*v| try v.toBERWithWriter(alloc, size_only, writer), .GeneralizedTime => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .DATE => |*v| try v.toBERWithWriter(alloc, size_only, writer), .TimeOfDay => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .DateTime => |*v| try v.toBERWithWriter(alloc, size_only, writer), .Duration => |*v| try v.toBERWithWriter(alloc, size_only, writer),
            .TIME => |*v| try v.toBERWithWriter(alloc, size_only, writer),
        }
    }

    pub fn onAsciiEncoding(alloc: std.mem.Allocator): ([]u8)! {
        return switch (_) {
            .BaseBlock => |v| v.onAsciiEncoding(alloc), .Primitive => |v| v.onAsciiEncoding(alloc),
            .Constructed => |v| v.onAsciiEncoding(alloc), .EndOfContent => |v| v.onAsciiEncoding(alloc),
            .Null => |v| v.onAsciiEncoding(alloc), .Boolean => |v| v.onAsciiEncoding(alloc),
            .Integer => |v| v.onAsciiEncoding(alloc), .Enumerated => |v| v.onAsciiEncoding(alloc),
            .BitString => |v| v.onAsciiEncoding(alloc), .OctetString => |v| v.onAsciiEncoding(alloc),
            .ObjectIdentifier => |v| v.onAsciiEncoding(alloc), .RelativeObjectIdentifier => |v| v.onAsciiEncoding(alloc),
            .Sequence => |v| v.onAsciiEncoding(alloc), .Set => |v| v.onAsciiEncoding(alloc),
            .Utf8String => |v| v.onAsciiEncoding(alloc), .BmpString => |v| v.onAsciiEncoding(alloc),
            .UniversalString => |v| v.onAsciiEncoding(alloc), .NumericString => |v| v.onAsciiEncoding(alloc),
            .PrintableString => |v| v.onAsciiEncoding(alloc), .TeletexString => |v| v.onAsciiEncoding(alloc),
            .VideotexString => |v| v.onAsciiEncoding(alloc), .IA5String => |v| v.onAsciiEncoding(alloc),
            .GraphicString => |v| v.onAsciiEncoding(alloc), .VisibleString => |v| v.onAsciiEncoding(alloc),
            .GeneralString => |v| v.onAsciiEncoding(alloc), .CharacterString => |v| v.onAsciiEncoding(alloc),
            .UTCTime => |v| v.onAsciiEncoding(alloc), .GeneralizedTime => |v| v.onAsciiEncoding(alloc),
            .DATE => |v| v.onAsciiEncoding(alloc), .TimeOfDay => |v| v.onAsciiEncoding(alloc),
            .DateTime => |v| v.onAsciiEncoding(alloc), .Duration => |v| v.onAsciiEncoding(alloc),
            .TIME => |v| v.onAsciiEncoding(alloc),
        };
    }

    pub fn isEqual(*_, other: *Asn1Node, alloc: std.mem.Allocator): bool! {
        if (_.blockKind() != other.blockKind()) return false;
        const a = try _.toBER(alloc, false);
        defer { unsafe { alloc.free(a); } }
        const b = try other.toBER(alloc, false);
        defer { unsafe { alloc.free(b); } }
        return bytesEqual(a, b);
    }
}
