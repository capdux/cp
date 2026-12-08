// goblin/src/elf/compression_header.cp — ELF32/ELF64 Compressed Section Header (`Elf_Chdr`)

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU32, greadU64 } from "../container.cp";

pub const SIZEOF_CHDR32: usize = 12;
pub const SIZEOF_CHDR64: usize = 24;

// Compression algorithm types
pub const ELFCOMPRESS_ZLIB: u32 = 1;
pub const ELFCOMPRESS_ZSTD: u32 = 2;
pub const ELFCOMPRESS_LOOS: u32 = 0x60000000;
pub const ELFCOMPRESS_HIOS: u32 = 0x6fffffff;
pub const ELFCOMPRESS_LOPROC: u32 = 0x70000000;
pub const ELFCOMPRESS_HIPROC: u32 = 0x7fffffff;

pub fn chTypeToStr(ch_type: u32): []const u8 {
    switch (ch_type) {
        ELFCOMPRESS_ZLIB => return "ELFCOMPRESS_ZLIB",
        ELFCOMPRESS_ZSTD => return "ELFCOMPRESS_ZSTD",
        else => return "UNKNOWN_ELFCOMPRESS",
    }
}

pub struct CompressionHeader32 {
    pub ch_type: u32;
    pub ch_size: u32;
    pub ch_addralign: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !CompressionHeader32 {
        const ch_type = try greadU32(bytes, offset, endian);
        const ch_size = try greadU32(bytes, offset, endian);
        const ch_addralign = try greadU32(bytes, offset, endian);
        return CompressionHeader32{
            ch_type: ch_type,
            ch_size: ch_size,
            ch_addralign: ch_addralign,
        };
    }

    pub fn toCompressionHeader(): CompressionHeader {
        return CompressionHeader{
            ch_type: _.ch_type,
            ch_size: @as(u64, _.ch_size),
            ch_addralign: @as(u64, _.ch_addralign),
        };
    }
}

pub struct CompressionHeader64 {
    pub ch_type: u32;
    pub ch_reserved: u32;
    pub ch_size: u64;
    pub ch_addralign: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !CompressionHeader64 {
        const ch_type = try greadU32(bytes, offset, endian);
        const ch_reserved = try greadU32(bytes, offset, endian);
        const ch_size = try greadU64(bytes, offset, endian);
        const ch_addralign = try greadU64(bytes, offset, endian);
        return CompressionHeader64{
            ch_type: ch_type,
            ch_reserved: ch_reserved,
            ch_size: ch_size,
            ch_addralign: ch_addralign,
        };
    }

    pub fn toCompressionHeader(): CompressionHeader {
        return CompressionHeader{
            ch_type: _.ch_type,
            ch_size: _.ch_size,
            ch_addralign: _.ch_addralign,
        };
    }
}

pub struct CompressionHeader {
    pub ch_type: u32;
    pub ch_size: u64;
    pub ch_addralign: u64;

    pub static fn size(ctx: Ctx): usize {
        return if (ctx.isBig()) SIZEOF_CHDR64 else SIZEOF_CHDR32;
    }

    pub static fn parse(bytes: []const u8, offset: usize, ctx: Ctx): !CompressionHeader {
        let cur: usize = offset + 0;
        if (ctx.isBig()) {
            const c64 = try CompressionHeader64.parse(bytes, *cur, ctx.le);
            return c64.toCompressionHeader();
        }
        const c32 = try CompressionHeader32.parse(bytes, *cur, ctx.le);
        return c32.toCompressionHeader();
    }

    pub fn typeStr(): []const u8 {
        return chTypeToStr(_.ch_type);
    }
}
