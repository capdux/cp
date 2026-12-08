// goblin/src/mach/header.cp — Mach-O 32/64-bit Header parsing

import { GoblinError } from "../error.cp";
import { Container, Ctx, Endian, LE, BE, preadU32, greadU32 } from "../container.cp";
import { CpuType, CpuSubType, CPU_SUBTYPE_MASK } from "./cputype.cp";

pub const SIZEOF_HEADER_32: usize = 28;
pub const SIZEOF_HEADER_64: usize = 32;

// Mach-O magic numbers
pub const MH_MAGIC: u32 = 0xfeed_face;
pub const MH_CIGAM: u32 = 0xcefa_edfe;
pub const MH_MAGIC_64: u32 = 0xfeed_facf;
pub const MH_CIGAM_64: u32 = 0xcffa_edfe;

// Mach-O file types
pub const MH_OBJECT: u32 = 0x1;
pub const MH_EXECUTE: u32 = 0x2;
pub const MH_FVMLIB: u32 = 0x3;
pub const MH_CORE: u32 = 0x4;
pub const MH_PRELOAD: u32 = 0x5;
pub const MH_DYLIB: u32 = 0x6;
pub const MH_DYLINKER: u32 = 0x7;
pub const MH_BUNDLE: u32 = 0x8;
pub const MH_DYLIB_STUB: u32 = 0x9;
pub const MH_DSYM: u32 = 0xa;
pub const MH_KEXT_BUNDLE: u32 = 0xb;
pub const MH_FILESET: u32 = 0xc;

// Mach-O header flags
pub const MH_NOUNDEFS: u32 = 0x1;
pub const MH_INCRLINK: u32 = 0x2;
pub const MH_DYLDLINK: u32 = 0x4;
pub const MH_BINDATLOAD: u32 = 0x8;
pub const MH_PREBOUND: u32 = 0x10;
pub const MH_SPLIT_SEGS: u32 = 0x20;
pub const MH_LAZY_INIT: u32 = 0x40;
pub const MH_TWOLEVEL: u32 = 0x80;
pub const MH_FORCE_FLAT: u32 = 0x100;
pub const MH_NOMULTIDEFS: u32 = 0x200;
pub const MH_NOFIXPREBINDING: u32 = 0x400;
pub const MH_PREBINDABLE: u32 = 0x800;
pub const MH_ALLMODSBOUND: u32 = 0x1000;
pub const MH_SUBSECTIONS_VIA_SYMBOLS: u32 = 0x2000;
pub const MH_CANONICAL: u32 = 0x4000;
pub const MH_WEAK_DEFINES: u32 = 0x8000;
pub const MH_BINDS_TO_WEAK: u32 = 0x10000;
pub const MH_ALLOW_STACK_EXECUTION: u32 = 0x20000;
pub const MH_ROOT_SAFE: u32 = 0x40000;
pub const MH_SETUID_SAFE: u32 = 0x80000;
pub const MH_NO_REEXPORTED_DYLIBS: u32 = 0x100000;
pub const MH_PIE: u32 = 0x200000;
pub const MH_DEAD_STRIPPABLE_DYLIB: u32 = 0x400000;
pub const MH_HAS_TLV_DESCRIPTORS: u32 = 0x800000;
pub const MH_NO_HEAP_EXECUTION: u32 = 0x1000000;
pub const MH_APP_EXTENSION_SAFE: u32 = 0x02000000;
pub const MH_NLIST_OUTOFSYNC_WITH_DYLDINFO: u32 = 0x04000000;
pub const MH_SIM_SUPPORT: u32 = 0x08000000;
pub const MH_DYLIB_IN_CACHE: u32 = 0x80000000;

pub fn filetypeToStr(filetype: u32): []const u8 {
    switch (filetype) {
        MH_OBJECT => return "OBJECT",
        MH_EXECUTE => return "EXECUTE",
        MH_FVMLIB => return "FVMLIB",
        MH_CORE => return "CORE",
        MH_PRELOAD => return "PRELOAD",
        MH_DYLIB => return "DYLIB",
        MH_DYLINKER => return "DYLINKER",
        MH_BUNDLE => return "BUNDLE",
        MH_DYLIB_STUB => return "DYLIB_STUB",
        MH_DSYM => return "DSYM",
        MH_KEXT_BUNDLE => return "KEXT_BUNDLE",
        MH_FILESET => return "FILESET",
        else => return "UNKNOWN FILETYPE",
    }
}

pub fn flagToStr(flag: u32): []const u8 {
    switch (flag) {
        MH_NOUNDEFS => return "MH_NOUNDEFS",
        MH_INCRLINK => return "MH_INCRLINK",
        MH_DYLDLINK => return "MH_DYLDLINK",
        MH_BINDATLOAD => return "MH_BINDATLOAD",
        MH_PREBOUND => return "MH_PREBOUND",
        MH_SPLIT_SEGS => return "MH_SPLIT_SEGS",
        MH_LAZY_INIT => return "MH_LAZY_INIT",
        MH_TWOLEVEL => return "MH_TWOLEVEL",
        MH_FORCE_FLAT => return "MH_FORCE_FLAT",
        MH_NOMULTIDEFS => return "MH_NOMULTIDEFS",
        MH_NOFIXPREBINDING => return "MH_NOFIXPREBINDING",
        MH_PREBINDABLE => return "MH_PREBINDABLE",
        MH_ALLMODSBOUND => return "MH_ALLMODSBOUND",
        MH_SUBSECTIONS_VIA_SYMBOLS => return "MH_SUBSECTIONS_VIA_SYMBOLS",
        MH_CANONICAL => return "MH_CANONICAL",
        MH_WEAK_DEFINES => return "MH_WEAK_DEFINES",
        MH_BINDS_TO_WEAK => return "MH_BINDS_TO_WEAK",
        MH_ALLOW_STACK_EXECUTION => return "MH_ALLOW_STACK_EXECUTION",
        MH_ROOT_SAFE => return "MH_ROOT_SAFE",
        MH_SETUID_SAFE => return "MH_SETUID_SAFE",
        MH_NO_REEXPORTED_DYLIBS => return "MH_NO_REEXPORTED_DYLIBS",
        MH_PIE => return "MH_PIE",
        MH_DEAD_STRIPPABLE_DYLIB => return "MH_DEAD_STRIPPABLE_DYLIB",
        MH_HAS_TLV_DESCRIPTORS => return "MH_HAS_TLV_DESCRIPTORS",
        MH_NO_HEAP_EXECUTION => return "MH_NO_HEAP_EXECUTION",
        MH_APP_EXTENSION_SAFE => return "MH_APP_EXTENSION_SAFE",
        MH_NLIST_OUTOFSYNC_WITH_DYLDINFO => return "MH_NLIST_OUTOFSYNC_WITH_DYLDINFO",
        MH_SIM_SUPPORT => return "MH_SIM_SUPPORT",
        MH_DYLIB_IN_CACHE => return "MH_DYLIB_IN_CACHE",
        else => return "UNKNOWN FLAG",
    }
}

pub struct MachHeader32 {
    pub magic: u32;
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub filetype: u32;
    pub ncmds: u32;
    pub sizeofcmds: u32;
    pub flags: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !MachHeader32 {
        let off: usize = offset + 0;
        const magic = try greadU32(bytes, *off, endian);
        const cputype = try greadU32(bytes, *off, endian);
        const cpusubtype = try greadU32(bytes, *off, endian);
        const filetype = try greadU32(bytes, *off, endian);
        const ncmds = try greadU32(bytes, *off, endian);
        const sizeofcmds = try greadU32(bytes, *off, endian);
        const flags = try greadU32(bytes, *off, endian);
        return MachHeader32{
            magic: magic,
            cputype: cputype,
            cpusubtype: cpusubtype,
            filetype: filetype,
            ncmds: ncmds,
            sizeofcmds: sizeofcmds,
            flags: flags,
        };
    }

    pub fn toHeader(): MachHeader {
        return MachHeader{
            magic: _.magic,
            cputype: _.cputype,
            cpusubtype: _.cpusubtype,
            filetype: _.filetype,
            ncmds: _.ncmds,
            sizeofcmds: _.sizeofcmds,
            flags: _.flags,
            reserved: 0,
        };
    }
}

pub struct MachHeader64 {
    pub magic: u32;
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub filetype: u32;
    pub ncmds: u32;
    pub sizeofcmds: u32;
    pub flags: u32;
    pub reserved: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !MachHeader64 {
        let off: usize = offset + 0;
        const magic = try greadU32(bytes, *off, endian);
        const cputype = try greadU32(bytes, *off, endian);
        const cpusubtype = try greadU32(bytes, *off, endian);
        const filetype = try greadU32(bytes, *off, endian);
        const ncmds = try greadU32(bytes, *off, endian);
        const sizeofcmds = try greadU32(bytes, *off, endian);
        const flags = try greadU32(bytes, *off, endian);
        const reserved = try greadU32(bytes, *off, endian);
        return MachHeader64{
            magic: magic,
            cputype: cputype,
            cpusubtype: cpusubtype,
            filetype: filetype,
            ncmds: ncmds,
            sizeofcmds: sizeofcmds,
            flags: flags,
            reserved: reserved,
        };
    }

    pub fn toHeader(): MachHeader {
        return MachHeader{
            magic: _.magic,
            cputype: _.cputype,
            cpusubtype: _.cpusubtype,
            filetype: _.filetype,
            ncmds: _.ncmds,
            sizeofcmds: _.sizeofcmds,
            flags: _.flags,
            reserved: _.reserved,
        };
    }
}

/// Unified platform-independent Mach-O Header.
pub struct MachHeader {
    pub magic: u32;
    pub cputype: CpuType;
    pub cpusubtype: CpuSubType;
    pub filetype: u32;
    pub ncmds: u32;
    pub sizeofcmds: u32;
    pub flags: u32;
    pub reserved: u32;

    pub static fn parseCtx(bytes: []const u8, offset: usize): !Ctx {
        const magic_be = try preadU32(bytes, offset, BE);
        switch (magic_be) {
            MH_CIGAM_64 => return Ctx.init(Container.Big, LE),
            MH_CIGAM => return Ctx.init(Container.Little, LE),
            MH_MAGIC_64 => return Ctx.init(Container.Big, BE),
            MH_MAGIC => return Ctx.init(Container.Little, BE),
            else => return GoblinError.BadMagic,
        }
    }

    pub static fn parse(bytes: []const u8, offset: usize): !MachHeader {
        const context = try MachHeader.parseCtx(bytes, offset);
        if (context.isBig()) {
            const h64 = try MachHeader64.parse(bytes, offset, context.le);
            return h64.toHeader();
        }
        const h32 = try MachHeader32.parse(bytes, offset, context.le);
        return h32.toHeader();
    }

    pub static fn size(context: Ctx): usize {
        return if (context.isBig()) SIZEOF_HEADER_64 else SIZEOF_HEADER_32;
    }

    pub fn is64(): bool {
        return _.magic == MH_MAGIC_64 or _.magic == MH_CIGAM_64;
    }

    pub fn isLittleEndian(): bool {
        return _.magic == MH_MAGIC or _.magic == MH_MAGIC_64;
    }

    pub fn cpuType(): CpuType {
        return _.cputype;
    }

    pub fn cpuSubType(): CpuSubType {
        return _.cpusubtype & ~CPU_SUBTYPE_MASK;
    }

    pub fn cpuCaps(): u32 {
        return _.cpusubtype & CPU_SUBTYPE_MASK;
    }

    pub fn filetypeStr(): []const u8 {
        return filetypeToStr(_.filetype);
    }

    pub fn isPie(): bool {
        return (_.flags & MH_PIE) != 0;
    }
}
