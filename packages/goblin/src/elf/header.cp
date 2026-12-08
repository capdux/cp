// goblin/src/elf/header.cp — ELF32/ELF64 File Header parsing and serialization

import { GoblinError } from "../error.cp";
import { Container, Ctx, Endian, LE, BE, preadU16, preadU32, preadU64, greadU16, greadU32, greadU64, preadSlice, pwriteU16, pwriteU32, pwriteU64, bytesEqual } from "../container.cp";
import { machineToStr } from "./constants_header.cp";

pub const SIZEOF_IDENT: usize = 16;
pub const SIZEOF_EHDR32: usize = 52;
pub const SIZEOF_EHDR64: usize = 64;

/// Magic number bytes `\x7fELF`
pub const ELFMAG: [4]u8 = [0x7f, 'E', 'L', 'F'];
pub const SELFMAG: usize = 4;

/// File class byte index
pub const EI_CLASS: usize = 4;
/// Invalid class
pub const ELFCLASSNONE: u8 = 0;
/// 32-bit objects
pub const ELFCLASS32: u8 = 1;
/// 64-bit objects
pub const ELFCLASS64: u8 = 2;
pub const ELFCLASSNUM: u8 = 3;

/// Data encoding byte index
pub const EI_DATA: usize = 5;
/// Invalid data encoding
pub const ELFDATANONE: u8 = 0;
/// 2's complement, little endian
pub const ELFDATA2LSB: u8 = 1;
/// 2's complement, big endian
pub const ELFDATA2MSB: u8 = 2;
pub const ELFDATANUM: u8 = 3;

/// File version byte index
pub const EI_VERSION: usize = 6;
/// Invalid ELF version
pub const EV_NONE: u8 = 0;
/// Current version
pub const EV_CURRENT: u8 = 1;
pub const EV_NUM: u8 = 2;

/// OS ABI identification byte index
pub const EI_OSABI: usize = 7;
pub const ELFOSABI_NONE: u8 = 0;
pub const ELFOSABI_SYSV: u8 = 0;
pub const ELFOSABI_HPUX: u8 = 1;
pub const ELFOSABI_NETBSD: u8 = 2;
pub const ELFOSABI_GNU: u8 = 3;
pub const ELFOSABI_LINUX: u8 = 3;
pub const ELFOSABI_SOLARIS: u8 = 6;
pub const ELFOSABI_AIX: u8 = 7;
pub const ELFOSABI_IRIX: u8 = 8;
pub const ELFOSABI_FREEBSD: u8 = 9;
pub const ELFOSABI_TRU64: u8 = 10;
pub const ELFOSABI_MODESTO: u8 = 11;
pub const ELFOSABI_OPENBSD: u8 = 12;
pub const ELFOSABI_ARM_AEABI: u8 = 64;
pub const ELFOSABI_ARM: u8 = 97;
pub const ELFOSABI_STANDALONE: u8 = 255;

/// ABI version byte index
pub const EI_ABIVERSION: usize = 8;
/// Start of padding bytes
pub const EI_PAD: usize = 9;

// Legal values for e_type (object file type)
pub const ET_NONE: u16 = 0;
pub const ET_REL: u16 = 1;
pub const ET_EXEC: u16 = 2;
pub const ET_DYN: u16 = 3;
pub const ET_CORE: u16 = 4;
pub const ET_NUM: u16 = 5;
pub const ET_LOOS: u16 = 0xfe00;
pub const ET_HIOS: u16 = 0xfeff;
pub const ET_LOPROC: u16 = 0xff00;
pub const ET_HIPROC: u16 = 0xffff;

pub fn etToStr(et: u16): []const u8 {
    switch (et) {
        ET_NONE => return "NONE",
        ET_REL => return "REL",
        ET_EXEC => return "EXEC",
        ET_DYN => return "DYN",
        ET_CORE => return "CORE",
        else => return "UNKNOWN_ET",
    }
}

pub fn classToStr(elf_class: u8): []const u8 {
    switch (elf_class) {
        ELFCLASSNONE => return "NONE",
        ELFCLASS32 => return "ELF32",
        ELFCLASS64 => return "ELF64",
        else => return "UNKNOWN_CLASS",
    }
}

pub fn dataToStr(data: u8): []const u8 {
    switch (data) {
        ELFDATANONE => return "NONE",
        ELFDATA2LSB => return "2's complement, little endian",
        ELFDATA2MSB => return "2's complement, big endian",
        else => return "UNKNOWN_DATA",
    }
}

pub fn osabiToStr(osabi: u8): []const u8 {
    switch (osabi) {
        ELFOSABI_SYSV => return "UNIX - System V",
        ELFOSABI_HPUX => return "HP-UX",
        ELFOSABI_NETBSD => return "NetBSD",
        ELFOSABI_LINUX => return "Linux / GNU",
        ELFOSABI_SOLARIS => return "Solaris",
        ELFOSABI_AIX => return "AIX",
        ELFOSABI_IRIX => return "IRIX",
        ELFOSABI_FREEBSD => return "FreeBSD",
        ELFOSABI_TRU64 => return "Tru64",
        ELFOSABI_MODESTO => return "Novell Modesto",
        ELFOSABI_OPENBSD => return "OpenBSD",
        ELFOSABI_ARM_AEABI => return "ARM EABI",
        ELFOSABI_ARM => return "ARM",
        ELFOSABI_STANDALONE => return "Standalone App",
        else => return "UNKNOWN_OSABI",
    }
}

/// 32-bit ELF file header.
pub struct Header32 {
    pub e_ident: [SIZEOF_IDENT]u8;
    pub e_type: u16;
    pub e_machine: u16;
    pub e_version: u32;
    pub e_entry: u32;
    pub e_phoff: u32;
    pub e_shoff: u32;
    pub e_flags: u32;
    pub e_ehsize: u16;
    pub e_phentsize: u16;
    pub e_phnum: u16;
    pub e_shentsize: u16;
    pub e_shnum: u16;
    pub e_shstrndx: u16;

    pub static fn parse(bytes: []const u8, endian: Endian): !Header32 {
        if (bytes.len < SIZEOF_EHDR32) return GoblinError.Malformed;
        let ident: [SIZEOF_IDENT]u8 = [0; SIZEOF_IDENT];
        @memcpy(ident[0..SIZEOF_IDENT], bytes[0..SIZEOF_IDENT]);
        let off: usize = SIZEOF_IDENT;
        const e_type = try greadU16(bytes, *off, endian);
        const e_machine = try greadU16(bytes, *off, endian);
        const e_version = try greadU32(bytes, *off, endian);
        const e_entry = try greadU32(bytes, *off, endian);
        const e_phoff = try greadU32(bytes, *off, endian);
        const e_shoff = try greadU32(bytes, *off, endian);
        const e_flags = try greadU32(bytes, *off, endian);
        const e_ehsize = try greadU16(bytes, *off, endian);
        const e_phentsize = try greadU16(bytes, *off, endian);
        const e_phnum = try greadU16(bytes, *off, endian);
        const e_shentsize = try greadU16(bytes, *off, endian);
        const e_shnum = try greadU16(bytes, *off, endian);
        const e_shstrndx = try greadU16(bytes, *off, endian);
        return Header32{
            e_ident: ident,
            e_type: e_type,
            e_machine: e_machine,
            e_version: e_version,
            e_entry: e_entry,
            e_phoff: e_phoff,
            e_shoff: e_shoff,
            e_flags: e_flags,
            e_ehsize: e_ehsize,
            e_phentsize: e_phentsize,
            e_phnum: e_phnum,
            e_shentsize: e_shentsize,
            e_shnum: e_shnum,
            e_shstrndx: e_shstrndx,
        };
    }

    pub fn toHeader(): Header {
        return Header{
            e_ident: _.e_ident,
            e_type: _.e_type,
            e_machine: _.e_machine,
            e_version: _.e_version,
            e_entry: @as(u64, _.e_entry),
            e_phoff: @as(u64, _.e_phoff),
            e_shoff: @as(u64, _.e_shoff),
            e_flags: _.e_flags,
            e_ehsize: _.e_ehsize,
            e_phentsize: _.e_phentsize,
            e_phnum: _.e_phnum,
            e_shentsize: _.e_shentsize,
            e_shnum: _.e_shnum,
            e_shstrndx: _.e_shstrndx,
        };
    }
}

/// 64-bit ELF file header.
pub struct Header64 {
    pub e_ident: [SIZEOF_IDENT]u8;
    pub e_type: u16;
    pub e_machine: u16;
    pub e_version: u32;
    pub e_entry: u64;
    pub e_phoff: u64;
    pub e_shoff: u64;
    pub e_flags: u32;
    pub e_ehsize: u16;
    pub e_phentsize: u16;
    pub e_phnum: u16;
    pub e_shentsize: u16;
    pub e_shnum: u16;
    pub e_shstrndx: u16;

    pub static fn parse(bytes: []const u8, endian: Endian): !Header64 {
        if (bytes.len < SIZEOF_EHDR64) return GoblinError.Malformed;
        let ident: [SIZEOF_IDENT]u8 = [0; SIZEOF_IDENT];
        @memcpy(ident[0..SIZEOF_IDENT], bytes[0..SIZEOF_IDENT]);
        let off: usize = SIZEOF_IDENT;
        const e_type = try greadU16(bytes, *off, endian);
        const e_machine = try greadU16(bytes, *off, endian);
        const e_version = try greadU32(bytes, *off, endian);
        const e_entry = try greadU64(bytes, *off, endian);
        const e_phoff = try greadU64(bytes, *off, endian);
        const e_shoff = try greadU64(bytes, *off, endian);
        const e_flags = try greadU32(bytes, *off, endian);
        const e_ehsize = try greadU16(bytes, *off, endian);
        const e_phentsize = try greadU16(bytes, *off, endian);
        const e_phnum = try greadU16(bytes, *off, endian);
        const e_shentsize = try greadU16(bytes, *off, endian);
        const e_shnum = try greadU16(bytes, *off, endian);
        const e_shstrndx = try greadU16(bytes, *off, endian);
        return Header64{
            e_ident: ident,
            e_type: e_type,
            e_machine: e_machine,
            e_version: e_version,
            e_entry: e_entry,
            e_phoff: e_phoff,
            e_shoff: e_shoff,
            e_flags: e_flags,
            e_ehsize: e_ehsize,
            e_phentsize: e_phentsize,
            e_phnum: e_phnum,
            e_shentsize: e_shentsize,
            e_shnum: e_shnum,
            e_shstrndx: e_shstrndx,
        };
    }

    pub fn toHeader(): Header {
        return Header{
            e_ident: _.e_ident,
            e_type: _.e_type,
            e_machine: _.e_machine,
            e_version: _.e_version,
            e_entry: _.e_entry,
            e_phoff: _.e_phoff,
            e_shoff: _.e_shoff,
            e_flags: _.e_flags,
            e_ehsize: _.e_ehsize,
            e_phentsize: _.e_phentsize,
            e_phnum: _.e_phnum,
            e_shentsize: _.e_shentsize,
            e_shnum: _.e_shnum,
            e_shstrndx: _.e_shstrndx,
        };
    }
}

/// Unified platform-independent ELF header.
pub struct Header {
    pub e_ident: [SIZEOF_IDENT]u8;
    pub e_type: u16;
    pub e_machine: u16;
    pub e_version: u32;
    pub e_entry: u64;
    pub e_phoff: u64;
    pub e_shoff: u64;
    pub e_flags: u32;
    pub e_ehsize: u16;
    pub e_phentsize: u16;
    pub e_phnum: u16;
    pub e_shentsize: u16;
    pub e_shnum: u16;
    pub e_shstrndx: u16;

    pub static fn init(context: Ctx): Header {
        let ident: [SIZEOF_IDENT]u8 = [0; SIZEOF_IDENT];
        ident[0] = ELFMAG[0];
        ident[1] = ELFMAG[1];
        ident[2] = ELFMAG[2];
        ident[3] = ELFMAG[3];
        ident[EI_CLASS] = if (context.isBig()) ELFCLASS64 else ELFCLASS32;
        ident[EI_DATA] = if (context.isLittleEndian()) ELFDATA2LSB else ELFDATA2MSB;
        ident[EI_VERSION] = EV_CURRENT;
        ident[EI_OSABI] = ELFOSABI_NONE;
        const ehsize: u16 = if (context.isBig()) @as(u16, SIZEOF_EHDR64) else @as(u16, SIZEOF_EHDR32);
        return Header{
            e_ident: ident,
            e_type: ET_NONE,
            e_machine: 0,
            e_version: @as(u32, EV_CURRENT),
            e_entry: 0,
            e_phoff: 0,
            e_shoff: 0,
            e_flags: 0,
            e_ehsize: ehsize,
            e_phentsize: if (context.isBig()) 56 else 32,
            e_phnum: 0,
            e_shentsize: if (context.isBig()) 64 else 40,
            e_shnum: 0,
            e_shstrndx: 0,
        };
    }

    pub static fn size(context: Ctx): usize {
        return if (context.isBig()) SIZEOF_EHDR64 else SIZEOF_EHDR32;
    }

    pub static fn parseIdent(bytes: []const u8): !Ctx {
        if (bytes.len < SIZEOF_IDENT) return GoblinError.Malformed;
        if (!bytesEqual(bytes[0..SELFMAG], ELFMAG[0..SELFMAG])) {
            return GoblinError.BadMagic;
        }
        const cont = switch (bytes[EI_CLASS]) {
            ELFCLASS32 => Container.Little,
            ELFCLASS64 => Container.Big,
            else => return GoblinError.Malformed,
        };
        const endian = switch (bytes[EI_DATA]) {
            ELFDATA2LSB => LE,
            ELFDATA2MSB => BE,
            else => return GoblinError.Malformed,
        };
        return Ctx.init(cont, endian);
    }

    pub static fn parse(bytes: []const u8): !Header {
        const context = try Header.parseIdent(bytes);
        if (context.isBig()) {
            const h64 = try Header64.parse(bytes, context.le);
            return h64.toHeader();
        }
        const h32 = try Header32.parse(bytes, context.le);
        return h32.toHeader();
    }

    pub fn container(): !Container {
        switch (_.e_ident[EI_CLASS]) {
            ELFCLASS32 => return Container.Little,
            ELFCLASS64 => return Container.Big,
            else => return GoblinError.Malformed,
        }
    }

    pub fn endianness(): !Endian {
        switch (_.e_ident[EI_DATA]) {
            ELFDATA2LSB => return LE,
            ELFDATA2MSB => return BE,
            else => return GoblinError.Malformed,
        }
    }

    pub fn ctx(): !Ctx {
        const c = try _.container();
        const e = try _.endianness();
        return Ctx.init(c, e);
    }

    pub fn machineStr(): []const u8 {
        return machineToStr(_.e_machine);
    }

    pub fn typeStr(): []const u8 {
        return etToStr(_.e_type);
    }

    pub fn osabiStr(): []const u8 {
        return osabiToStr(_.e_ident[EI_OSABI]);
    }

    pub fn write(buf: []u8): !usize {
        const c = try _.ctx();
        const needed = Header.size(c);
        if (buf.len < needed) return GoblinError.BufferTooShort;
        @memcpy(buf[0..SIZEOF_IDENT], _.e_ident[0..SIZEOF_IDENT]);
        try pwriteU16(buf, 16, _.e_type, c.le);
        try pwriteU16(buf, 18, _.e_machine, c.le);
        try pwriteU32(buf, 20, _.e_version, c.le);
        if (c.isBig()) {
            try pwriteU64(buf, 24, _.e_entry, c.le);
            try pwriteU64(buf, 32, _.e_phoff, c.le);
            try pwriteU64(buf, 40, _.e_shoff, c.le);
            try pwriteU32(buf, 48, _.e_flags, c.le);
            try pwriteU16(buf, 52, _.e_ehsize, c.le);
            try pwriteU16(buf, 54, _.e_phentsize, c.le);
            try pwriteU16(buf, 56, _.e_phnum, c.le);
            try pwriteU16(buf, 58, _.e_shentsize, c.le);
            try pwriteU16(buf, 60, _.e_shnum, c.le);
            try pwriteU16(buf, 62, _.e_shstrndx, c.le);
            return SIZEOF_EHDR64;
        }
        try pwriteU32(buf, 24, @truncate(_.e_entry), c.le);
        try pwriteU32(buf, 28, @truncate(_.e_phoff), c.le);
        try pwriteU32(buf, 32, @truncate(_.e_shoff), c.le);
        try pwriteU32(buf, 36, _.e_flags, c.le);
        try pwriteU16(buf, 40, _.e_ehsize, c.le);
        try pwriteU16(buf, 42, _.e_phentsize, c.le);
        try pwriteU16(buf, 44, _.e_phnum, c.le);
        try pwriteU16(buf, 46, _.e_shentsize, c.le);
        try pwriteU16(buf, 48, _.e_shnum, c.le);
        try pwriteU16(buf, 50, _.e_shstrndx, c.le);
        return SIZEOF_EHDR32;
    }
}
