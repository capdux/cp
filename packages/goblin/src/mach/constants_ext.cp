// goblin/src/mach/constants_ext.cp — Mach-O STABS Debug Symbols, Indirect Symbols & Code Signature SuperBlob

import { GoblinError } from "../error.cp";
import { BE, Endian, preadU32, greadU8, greadU32, greadSlice, preadCStr, checkedAdd, checkedMul } from "../container.cp";

// Mach-O STABS symbolic debugger n_type constants
pub const N_GSYM: u8 = 0x20;
pub const N_FNAME: u8 = 0x22;
pub const N_FUN: u8 = 0x24;
pub const N_STSYM: u8 = 0x26;
pub const N_LCSYM: u8 = 0x28;
pub const N_BNSYM: u8 = 0x2e;
pub const N_AST: u8 = 0x32;
pub const N_OPT: u8 = 0x3c;
pub const N_RSYM: u8 = 0x40;
pub const N_SLINE: u8 = 0x44;
pub const N_ENSYM: u8 = 0x4e;
pub const N_SSYM: u8 = 0x60;
pub const N_SO: u8 = 0x64;
pub const N_OSO: u8 = 0x66;
pub const N_LSYM: u8 = 0x80;
pub const N_BINCL: u8 = 0x82;
pub const N_SOL: u8 = 0x84;
pub const N_PARAMS: u8 = 0x86;
pub const N_VERSION: u8 = 0x88;
pub const N_OLEVEL: u8 = 0x8a;
pub const N_PSYM: u8 = 0xa0;
pub const N_EINCL: u8 = 0xa2;
pub const N_ENTRY: u8 = 0xa4;
pub const N_LBRAC: u8 = 0xc0;
pub const N_EXCL: u8 = 0xc2;
pub const N_RBRAC: u8 = 0xe0;
pub const N_BCOMM: u8 = 0xe2;
pub const N_ECOMM: u8 = 0xe4;
pub const N_ECOML: u8 = 0xe8;
pub const N_LENG: u8 = 0xfe;

pub fn stabToStr(stab: u8): []const u8 {
    switch (stab) {
        N_GSYM => return "N_GSYM",
        N_FNAME => return "N_FNAME",
        N_FUN => return "N_FUN",
        N_STSYM => return "N_STSYM",
        N_LCSYM => return "N_LCSYM",
        N_BNSYM => return "N_BNSYM",
        N_AST => return "N_AST",
        N_OPT => return "N_OPT",
        N_RSYM => return "N_RSYM",
        N_SLINE => return "N_SLINE",
        N_ENSYM => return "N_ENSYM",
        N_SSYM => return "N_SSYM",
        N_SO => return "N_SO",
        N_OSO => return "N_OSO",
        N_LSYM => return "N_LSYM",
        N_BINCL => return "N_BINCL",
        N_SOL => return "N_SOL",
        N_PARAMS => return "N_PARAMS",
        N_VERSION => return "N_VERSION",
        N_OLEVEL => return "N_OLEVEL",
        N_PSYM => return "N_PSYM",
        N_EINCL => return "N_EINCL",
        N_ENTRY => return "N_ENTRY",
        N_LBRAC => return "N_LBRAC",
        N_EXCL => return "N_EXCL",
        N_RBRAC => return "N_RBRAC",
        N_BCOMM => return "N_BCOMM",
        N_ECOMM => return "N_ECOMM",
        N_ECOML => return "N_ECOML",
        N_LENG => return "N_LENG",
        else => return "N_UNKNOWN_STAB",
    }
}

// Apple Code Signing Magic Values (always big-endian)
pub const CSMAGIC_REQUIREMENT: u32 = 0xfade_0c00;
pub const CSMAGIC_REQUIREMENTS: u32 = 0xfade_0c01;
pub const CSMAGIC_CODEDIRECTORY: u32 = 0xfade_0c02;
pub const CSMAGIC_EMBEDDED_SIGNATURE: u32 = 0xfade_0cc0;
pub const CSMAGIC_DETACHED_SIGNATURE: u32 = 0xfade_0cc1;
pub const CSMAGIC_BLOBWRAPPER: u32 = 0xfade_0b01;
pub const CSMAGIC_EMBEDDED_ENTITLEMENTS: u32 = 0xfade_7171;
pub const CSMAGIC_EMBEDDED_DER_ENTITLEMENTS: u32 = 0xfade_7172;

// Code Signature Slot Types
pub const CSSLOT_CODEDIRECTORY: u32 = 0;
pub const CSSLOT_INFOSLOT: u32 = 1;
pub const CSSLOT_REQUIREMENTS: u32 = 2;
pub const CSSLOT_RESOURCEDIR: u32 = 3;
pub const CSSLOT_APPLICATION: u32 = 4;
pub const CSSLOT_ENTITLEMENTS: u32 = 5;
pub const CSSLOT_DER_ENTITLEMENTS: u32 = 7;
pub const CSSLOT_ALTERNATE_CODEDIRECTORIES: u32 = 0x1000;
pub const CSSLOT_SIGNATURESLOT: u32 = 0x10000;

// CodeDirectory Hash Types
pub const CS_HASHTYPE_SHA1: u8 = 1;
pub const CS_HASHTYPE_SHA256: u8 = 2;
pub const CS_HASHTYPE_SHA256_TRUNCATED: u8 = 3;
pub const CS_HASHTYPE_SHA384: u8 = 4;

pub struct BlobIndex {
    pub slot_type: u32;
    pub offset: u32;
}

/// Parsed Apple Code Signature `CS_SuperBlob` (`LC_CODE_SIGNATURE`).
pub struct CodeSignatureSuperBlob {
    pub magic: u32;
    pub length: u32;
    pub count: u32;
    pub blobs: std.ArrayListUnmanaged(BlobIndex);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): !CodeSignatureSuperBlob {
        if (offset + 12 > bytes.len) return GoblinError.BufferTooShort;
        let cur: usize = offset + 0;
        const magic = try greadU32(bytes, *cur, BE);
        if (magic != CSMAGIC_EMBEDDED_SIGNATURE and magic != CSMAGIC_DETACHED_SIGNATURE) {
            return GoblinError.BadMagic;
        }
        const length = try greadU32(bytes, *cur, BE);
        const count = try greadU32(bytes, *cur, BE);

        let blobs = std.ArrayListUnmanaged(BlobIndex).empty;
        errdefer blobs.deinit(allocator);

        let i: u32 = 0;
        while (i < count and cur + 8 <= bytes.len) {
            const st = try greadU32(bytes, *cur, BE);
            const boff = try greadU32(bytes, *cur, BE);
            blobs.append(allocator, BlobIndex{ slot_type: st, offset: boff }) catch return GoblinError.OutOfMemory;
            i += 1;
        }

        return CodeSignatureSuperBlob{
            magic: magic,
            length: length,
            count: count,
            blobs: blobs,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.blobs.deinit(_.allocator);
    }
}

/// Parsed Apple `CS_CodeDirectory` header (big-endian).
pub struct CodeDirectoryHeader {
    pub magic: u32;
    pub length: u32;
    pub version: u32;
    pub flags: u32;
    pub hash_offset: u32;
    pub ident_offset: u32;
    pub n_special_slots: u32;
    pub n_code_slots: u32;
    pub code_limit: u32;
    pub hash_size: u8;
    pub hash_type: u8;
    pub platform: u8;
    pub page_size: u8;
    pub spare2: u32;
    pub identifier: []const u8;

    pub static fn parse(bytes: []const u8, offset: usize): !CodeDirectoryHeader {
        if (offset + 44 > bytes.len) return GoblinError.BufferTooShort;
        let cur: usize = offset + 0;
        const magic = try greadU32(bytes, *cur, BE);
        if (magic != CSMAGIC_CODEDIRECTORY) return GoblinError.BadMagic;
        const length = try greadU32(bytes, *cur, BE);
        const version = try greadU32(bytes, *cur, BE);
        const flags = try greadU32(bytes, *cur, BE);
        const hash_offset = try greadU32(bytes, *cur, BE);
        const ident_offset = try greadU32(bytes, *cur, BE);
        const n_special_slots = try greadU32(bytes, *cur, BE);
        const n_code_slots = try greadU32(bytes, *cur, BE);
        const code_limit = try greadU32(bytes, *cur, BE);
        const hash_size = try greadU8(bytes, *cur);
        const hash_type = try greadU8(bytes, *cur);
        const platform = try greadU8(bytes, *cur);
        const page_size = try greadU8(bytes, *cur);
        const spare2 = try greadU32(bytes, *cur, BE);

        let ident: []const u8 = "";
        if (ident_offset > 0 and offset + @as(usize, ident_offset) < bytes.len) {
            ident = preadCStr(bytes, offset + @as(usize, ident_offset)) catch "";
        }

        return CodeDirectoryHeader{
            magic: magic,
            length: length,
            version: version,
            flags: flags,
            hash_offset: hash_offset,
            ident_offset: ident_offset,
            n_special_slots: n_special_slots,
            n_code_slots: n_code_slots,
            code_limit: code_limit,
            hash_size: hash_size,
            hash_type: hash_type,
            platform: platform,
            page_size: page_size,
            spare2: spare2,
            identifier: ident,
        };
    }
}

/// Mach-O Indirect Symbol Table (`LC_DYSYMTAB.indirectsymoff`).
pub struct IndirectSymbolTable {
    pub bytes: []const u8;
    pub count: usize;
    pub endian: Endian;

    pub static fn parse(bytes: []const u8, offset: usize, count: usize, endian: Endian): !IndirectSymbolTable {
        const total = try checkedMul(count, 4);
        const end = try checkedAdd(offset, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return IndirectSymbolTable{
            bytes: bytes[offset..end],
            count: count,
            endian: endian,
        };
    }

    pub fn get(index: usize): u32? {
        if (index >= _.count) return null;
        return preadU32(_.bytes, index * 4, _.endian) catch null;
    }
}
