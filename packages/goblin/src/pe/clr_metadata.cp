// goblin/src/pe/clr_metadata.cp — ECMA-335 .NET CLI Metadata Root, Streams, and Table Headers

import { GoblinError } from "../error.cp";
import { LE, greadU8, greadU16, greadU32, greadU64, greadSlice, preadCStr, checkedAdd } from "../container.cp";
import { alignUp } from "./utils.cp";

pub const METADATA_SIGNATURE: u32 = 0x424a_5342; // "BSJB"

// VTable Fixup flags
pub const COR_VTABLE_32BIT: u16 = 0x01;
pub const COR_VTABLE_64BIT: u16 = 0x02;
pub const COR_VTABLE_FROM_UNMANAGED: u16 = 0x04;
pub const COR_VTABLE_FROM_UNMANAGED_RETAIN_APPDOMAIN: u16 = 0x08;
pub const COR_VTABLE_CALL_MOST_DERIVED: u16 = 0x10;

// ECMA-335 Metadata Table IDs
pub const TABLE_MODULE: u8 = 0x00;
pub const TABLE_TYPE_REF: u8 = 0x01;
pub const TABLE_TYPE_DEF: u8 = 0x02;
pub const TABLE_FIELD: u8 = 0x04;
pub const TABLE_METHOD_DEF: u8 = 0x06;
pub const TABLE_PARAM: u8 = 0x08;
pub const TABLE_INTERFACE_IMPL: u8 = 0x09;
pub const TABLE_MEMBER_REF: u8 = 0x0a;
pub const TABLE_CONSTANT: u8 = 0x0b;
pub const TABLE_CUSTOM_ATTRIBUTE: u8 = 0x0c;
pub const TABLE_FIELD_MARSHAL: u8 = 0x0d;
pub const TABLE_DECL_SECURITY: u8 = 0x0e;
pub const TABLE_CLASS_LAYOUT: u8 = 0x0f;
pub const TABLE_FIELD_LAYOUT: u8 = 0x10;
pub const TABLE_STAND_ALONE_SIG: u8 = 0x11;
pub const TABLE_EVENT_MAP: u8 = 0x12;
pub const TABLE_EVENT: u8 = 0x14;
pub const TABLE_PROPERTY_MAP: u8 = 0x15;
pub const TABLE_PROPERTY: u8 = 0x17;
pub const TABLE_METHOD_SEMANTICS: u8 = 0x18;
pub const TABLE_METHOD_IMPL: u8 = 0x19;
pub const TABLE_MODULE_REF: u8 = 0x1a;
pub const TABLE_TYPE_SPEC: u8 = 0x1b;
pub const TABLE_IMPL_MAP: u8 = 0x1c;
pub const TABLE_FIELD_RVA: u8 = 0x1d;
pub const TABLE_ASSEMBLY: u8 = 0x20;
pub const TABLE_ASSEMBLY_PROCESSOR: u8 = 0x21;
pub const TABLE_ASSEMBLY_OS: u8 = 0x22;
pub const TABLE_ASSEMBLY_REF: u8 = 0x23;
pub const TABLE_ASSEMBLY_REF_PROCESSOR: u8 = 0x24;
pub const TABLE_ASSEMBLY_REF_OS: u8 = 0x25;
pub const TABLE_FILE: u8 = 0x26;
pub const TABLE_EXPORTED_TYPE: u8 = 0x27;
pub const TABLE_MANIFEST_RESOURCE: u8 = 0x28;
pub const TABLE_NESTED_CLASS: u8 = 0x29;
pub const TABLE_GENERIC_PARAM: u8 = 0x2a;
pub const TABLE_METHOD_SPEC: u8 = 0x2b;
pub const TABLE_GENERIC_PARAM_CONSTRAINT: u8 = 0x2c;

pub fn metadataTableName(id: u8): []const u8 {
    switch (id) {
        TABLE_MODULE => return "Module",
        TABLE_TYPE_REF => return "TypeRef",
        TABLE_TYPE_DEF => return "TypeDef",
        TABLE_FIELD => return "Field",
        TABLE_METHOD_DEF => return "MethodDef",
        TABLE_PARAM => return "Param",
        TABLE_INTERFACE_IMPL => return "InterfaceImpl",
        TABLE_MEMBER_REF => return "MemberRef",
        TABLE_CONSTANT => return "Constant",
        TABLE_CUSTOM_ATTRIBUTE => return "CustomAttribute",
        TABLE_FIELD_MARSHAL => return "FieldMarshal",
        TABLE_DECL_SECURITY => return "DeclSecurity",
        TABLE_CLASS_LAYOUT => return "ClassLayout",
        TABLE_FIELD_LAYOUT => return "FieldLayout",
        TABLE_STAND_ALONE_SIG => return "StandAloneSig",
        TABLE_EVENT_MAP => return "EventMap",
        TABLE_EVENT => return "Event",
        TABLE_PROPERTY_MAP => return "PropertyMap",
        TABLE_PROPERTY => return "Property",
        TABLE_METHOD_SEMANTICS => return "MethodSemantics",
        TABLE_METHOD_IMPL => return "MethodImpl",
        TABLE_MODULE_REF => return "ModuleRef",
        TABLE_TYPE_SPEC => return "TypeSpec",
        TABLE_IMPL_MAP => return "ImplMap",
        TABLE_FIELD_RVA => return "FieldRVA",
        TABLE_ASSEMBLY => return "Assembly",
        TABLE_ASSEMBLY_PROCESSOR => return "AssemblyProcessor",
        TABLE_ASSEMBLY_OS => return "AssemblyOS",
        TABLE_ASSEMBLY_REF => return "AssemblyRef",
        TABLE_ASSEMBLY_REF_PROCESSOR => return "AssemblyRefProcessor",
        TABLE_ASSEMBLY_REF_OS => return "AssemblyRefOS",
        TABLE_FILE => return "File",
        TABLE_EXPORTED_TYPE => return "ExportedType",
        TABLE_MANIFEST_RESOURCE => return "ManifestResource",
        TABLE_NESTED_CLASS => return "NestedClass",
        TABLE_GENERIC_PARAM => return "GenericParam",
        TABLE_METHOD_SPEC => return "MethodSpec",
        TABLE_GENERIC_PARAM_CONSTRAINT => return "GenericParamConstraint",
        else => return "UnknownTable",
    }
}

/// A single CLI Metadata Stream Header (`#~`, `#Strings`, `#US`, `#GUID`, `#Blob`).
pub struct MetadataStreamHeader {
    pub offset: u32;
    pub size: u32;
    pub name: []const u8;
}

/// Parsed ECMA-335 Metadata Root (`BSJB`).
pub struct MetadataRoot {
    pub signature: u32;
    pub major_version: u16;
    pub minor_version: u16;
    pub reserved: u32;
    pub version: []const u8;
    pub flags: u16;
    pub streams: std.ArrayListUnmanaged(MetadataStreamHeader);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): !MetadataRoot {
        if (offset + 16 > bytes.len) return GoblinError.BufferTooShort;
        let cur: usize = offset + 0;
        const sig = try greadU32(bytes, *cur, LE);
        if (sig != METADATA_SIGNATURE) return GoblinError.BadMagic;
        const major = try greadU16(bytes, *cur, LE);
        const minor = try greadU16(bytes, *cur, LE);
        const reserved = try greadU32(bytes, *cur, LE);
        const ver_len: usize = @as(usize, try greadU32(bytes, *cur, LE));
        const ver_raw = try greadSlice(bytes, *cur, ver_len);
        const version = preadCStr(ver_raw, 0) catch ver_raw;

        const flags = try greadU16(bytes, *cur, LE);
        const num_streams = try greadU16(bytes, *cur, LE);

        let streams = std.ArrayListUnmanaged(MetadataStreamHeader).empty;
        errdefer streams.deinit(allocator);

        let i: u16 = 0;
        while (i < num_streams) {
            const s_off = try greadU32(bytes, *cur, LE);
            const s_sz = try greadU32(bytes, *cur, LE);
            const s_name = try preadCStr(bytes, cur);
            cur = alignUp(cur + s_name.len + 1, 4);
            streams.append(allocator, MetadataStreamHeader{
                offset: s_off,
                size: s_sz,
                name: s_name,
            }) catch return GoblinError.OutOfMemory;
            i += 1;
        }

        return MetadataRoot{
            signature: sig,
            major_version: major,
            minor_version: minor,
            reserved: reserved,
            version: version,
            flags: flags,
            streams: streams,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.streams.deinit(_.allocator);
    }

    pub fn findStream(name: []const u8): MetadataStreamHeader? {
        let i: usize = 0;
        while (i < _.streams.items.len) {
            if (std.mem.eql(u8, _.streams.items[i].name, name)) {
                return _.streams.items[i];
            }
            i += 1;
        }
        return null;
    }
}

/// Parsed `#~` / `#-` Metadata Tables Stream Header.
pub struct MetadataTablesHeader {
    pub reserved0: u32;
    pub major_version: u8;
    pub minor_version: u8;
    pub heap_sizes: u8;
    pub reserved1: u8;
    pub valid: u64;
    pub sorted: u64;
    pub row_counts: [64]u32;

    pub static fn parse(bytes: []const u8, offset: usize): !MetadataTablesHeader {
        if (offset + 24 > bytes.len) return GoblinError.BufferTooShort;
        let cur: usize = offset + 0;
        const r0 = try greadU32(bytes, *cur, LE);
        const major = try greadU8(bytes, *cur);
        const minor = try greadU8(bytes, *cur);
        const heap_sizes = try greadU8(bytes, *cur);
        const r1 = try greadU8(bytes, *cur);
        const valid = try greadU64(bytes, *cur, LE);
        const sorted = try greadU64(bytes, *cur, LE);

        let counts: [64]u32 = [0; 64];
        let bit: u6 = 0;
        let idx: usize = 0;
        while (idx < 64) {
            bit = @intCast(idx);
            if (((valid >> bit) & 1) != 0) {
                counts[idx] = try greadU32(bytes, *cur, LE);
            }
            idx += 1;
        }

        return MetadataTablesHeader{
            reserved0: r0,
            major_version: major,
            minor_version: minor,
            heap_sizes: heap_sizes,
            reserved1: r1,
            valid: valid,
            sorted: sorted,
            row_counts: counts,
        };
    }

    pub fn stringIndexSize(): usize {
        return if ((_.heap_sizes & 0x01) != 0) 4 else 2;
    }

    pub fn guidIndexSize(): usize {
        return if ((_.heap_sizes & 0x02) != 0) 4 else 2;
    }

    pub fn blobIndexSize(): usize {
        return if ((_.heap_sizes & 0x04) != 0) 4 else 2;
    }

    pub fn tableRowCount(table_id: u8): u32 {
        if (table_id >= 64) return 0;
        return _.row_counts[@as(usize, table_id)];
    }
}

/// 8-byte VTable Fixup entry (`IMAGE_COR_VTABLEFIXUP`).
pub struct VTableFixup {
    pub rva: u32;
    pub count: u16;
    pub typ: u16;

    pub static fn parse(bytes: []const u8, offset: *usize): !VTableFixup {
        const rva = try greadU32(bytes, offset, LE);
        const count = try greadU16(bytes, offset, LE);
        const typ = try greadU16(bytes, offset, LE);
        return VTableFixup{ rva: rva, count: count, typ: typ };
    }
}
