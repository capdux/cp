// goblin/src/mach/load_command.cp — Mach-O Load Commands (LC_* constants, command structs, CommandVariant)

import { GoblinError } from "../error.cp";
import { Endian, preadU32, greadU32, greadU64, greadSlice, preadCStr, checkedAdd } from "../container.cp";

// Load command constants (LC_*)
pub const LC_REQ_DYLD: u32 = 0x8000_0000;
pub const LC_SEGMENT: u32 = 0x1;
pub const LC_SYMTAB: u32 = 0x2;
pub const LC_SYMSEG: u32 = 0x3;
pub const LC_THREAD: u32 = 0x4;
pub const LC_UNIXTHREAD: u32 = 0x5;
pub const LC_LOADFVMLIB: u32 = 0x6;
pub const LC_IDFVMLIB: u32 = 0x7;
pub const LC_IDENT: u32 = 0x8;
pub const LC_FVMFILE: u32 = 0x9;
pub const LC_PREPAGE: u32 = 0xa;
pub const LC_DYSYMTAB: u32 = 0xb;
pub const LC_LOAD_DYLIB: u32 = 0xc;
pub const LC_ID_DYLIB: u32 = 0xd;
pub const LC_LOAD_DYLINKER: u32 = 0xe;
pub const LC_ID_DYLINKER: u32 = 0xf;
pub const LC_PREBOUND_DYLIB: u32 = 0x10;
pub const LC_ROUTINES: u32 = 0x11;
pub const LC_SUB_FRAMEWORK: u32 = 0x12;
pub const LC_SUB_UMBRELLA: u32 = 0x13;
pub const LC_SUB_CLIENT: u32 = 0x14;
pub const LC_SUB_LIBRARY: u32 = 0x15;
pub const LC_TWOLEVEL_HINTS: u32 = 0x16;
pub const LC_PREBIND_CKSUM: u32 = 0x17;
pub const LC_LOAD_WEAK_DYLIB: u32 = 0x18 | LC_REQ_DYLD;
pub const LC_SEGMENT_64: u32 = 0x19;
pub const LC_ROUTINES_64: u32 = 0x1a;
pub const LC_UUID: u32 = 0x1b;
pub const LC_RPATH: u32 = 0x1c | LC_REQ_DYLD;
pub const LC_CODE_SIGNATURE: u32 = 0x1d;
pub const LC_SEGMENT_SPLIT_INFO: u32 = 0x1e;
pub const LC_REEXPORT_DYLIB: u32 = 0x1f | LC_REQ_DYLD;
pub const LC_LAZY_LOAD_DYLIB: u32 = 0x20;
pub const LC_ENCRYPTION_INFO: u32 = 0x21;
pub const LC_DYLD_INFO: u32 = 0x22;
pub const LC_DYLD_INFO_ONLY: u32 = 0x22 | LC_REQ_DYLD;
pub const LC_LOAD_UPWARD_DYLIB: u32 = 0x23 | LC_REQ_DYLD;
pub const LC_VERSION_MIN_MACOSX: u32 = 0x24;
pub const LC_VERSION_MIN_IPHONEOS: u32 = 0x25;
pub const LC_FUNCTION_STARTS: u32 = 0x26;
pub const LC_DYLD_ENVIRONMENT: u32 = 0x27;
pub const LC_MAIN: u32 = 0x28 | LC_REQ_DYLD;
pub const LC_DATA_IN_CODE: u32 = 0x29;
pub const LC_SOURCE_VERSION: u32 = 0x2a;
pub const LC_DYLIB_CODE_SIGN_DRS: u32 = 0x2b;
pub const LC_ENCRYPTION_INFO_64: u32 = 0x2c;
pub const LC_LINKER_OPTION: u32 = 0x2d;
pub const LC_LINKER_OPTIMIZATION_HINT: u32 = 0x2e;
pub const LC_VERSION_MIN_TVOS: u32 = 0x2f;
pub const LC_VERSION_MIN_WATCHOS: u32 = 0x30;
pub const LC_NOTE: u32 = 0x31;
pub const LC_BUILD_VERSION: u32 = 0x32;
pub const LC_DYLD_EXPORTS_TRIE: u32 = 0x33 | LC_REQ_DYLD;
pub const LC_DYLD_CHAINED_FIXUPS: u32 = 0x34 | LC_REQ_DYLD;
pub const LC_FILESET_ENTRY: u32 = 0x35 | LC_REQ_DYLD;

pub const SIZEOF_SEGMENT_COMMAND_32: usize = 56;
pub const SIZEOF_SEGMENT_COMMAND_64: usize = 72;
pub const SIZEOF_SECTION_32: usize = 68;
pub const SIZEOF_SECTION_64: usize = 80;

pub fn cmdToStr(cmd: u32): []const u8 {
    switch (cmd) {
        LC_SEGMENT => return "LC_SEGMENT",
        LC_SYMTAB => return "LC_SYMTAB",
        LC_SYMSEG => return "LC_SYMSEG",
        LC_THREAD => return "LC_THREAD",
        LC_UNIXTHREAD => return "LC_UNIXTHREAD",
        LC_LOADFVMLIB => return "LC_LOADFVMLIB",
        LC_IDFVMLIB => return "LC_IDFVMLIB",
        LC_IDENT => return "LC_IDENT",
        LC_FVMFILE => return "LC_FVMFILE",
        LC_PREPAGE => return "LC_PREPAGE",
        LC_DYSYMTAB => return "LC_DYSYMTAB",
        LC_LOAD_DYLIB => return "LC_LOAD_DYLIB",
        LC_ID_DYLIB => return "LC_ID_DYLIB",
        LC_LOAD_DYLINKER => return "LC_LOAD_DYLINKER",
        LC_ID_DYLINKER => return "LC_ID_DYLINKER",
        LC_PREBOUND_DYLIB => return "LC_PREBOUND_DYLIB",
        LC_ROUTINES => return "LC_ROUTINES",
        LC_SUB_FRAMEWORK => return "LC_SUB_FRAMEWORK",
        LC_SUB_UMBRELLA => return "LC_SUB_UMBRELLA",
        LC_SUB_CLIENT => return "LC_SUB_CLIENT",
        LC_SUB_LIBRARY => return "LC_SUB_LIBRARY",
        LC_TWOLEVEL_HINTS => return "LC_TWOLEVEL_HINTS",
        LC_PREBIND_CKSUM => return "LC_PREBIND_CKSUM",
        LC_LOAD_WEAK_DYLIB => return "LC_LOAD_WEAK_DYLIB",
        LC_SEGMENT_64 => return "LC_SEGMENT_64",
        LC_ROUTINES_64 => return "LC_ROUTINES_64",
        LC_UUID => return "LC_UUID",
        LC_RPATH => return "LC_RPATH",
        LC_CODE_SIGNATURE => return "LC_CODE_SIGNATURE",
        LC_SEGMENT_SPLIT_INFO => return "LC_SEGMENT_SPLIT_INFO",
        LC_REEXPORT_DYLIB => return "LC_REEXPORT_DYLIB",
        LC_LAZY_LOAD_DYLIB => return "LC_LAZY_LOAD_DYLIB",
        LC_ENCRYPTION_INFO => return "LC_ENCRYPTION_INFO",
        LC_DYLD_INFO => return "LC_DYLD_INFO",
        LC_DYLD_INFO_ONLY => return "LC_DYLD_INFO_ONLY",
        LC_LOAD_UPWARD_DYLIB => return "LC_LOAD_UPWARD_DYLIB",
        LC_VERSION_MIN_MACOSX => return "LC_VERSION_MIN_MACOSX",
        LC_VERSION_MIN_IPHONEOS => return "LC_VERSION_MIN_IPHONEOS",
        LC_FUNCTION_STARTS => return "LC_FUNCTION_STARTS",
        LC_DYLD_ENVIRONMENT => return "LC_DYLD_ENVIRONMENT",
        LC_MAIN => return "LC_MAIN",
        LC_DATA_IN_CODE => return "LC_DATA_IN_CODE",
        LC_SOURCE_VERSION => return "LC_SOURCE_VERSION",
        LC_DYLIB_CODE_SIGN_DRS => return "LC_DYLIB_CODE_SIGN_DRS",
        LC_ENCRYPTION_INFO_64 => return "LC_ENCRYPTION_INFO_64",
        LC_LINKER_OPTION => return "LC_LINKER_OPTION",
        LC_LINKER_OPTIMIZATION_HINT => return "LC_LINKER_OPTIMIZATION_HINT",
        LC_VERSION_MIN_TVOS => return "LC_VERSION_MIN_TVOS",
        LC_VERSION_MIN_WATCHOS => return "LC_VERSION_MIN_WATCHOS",
        LC_NOTE => return "LC_NOTE",
        LC_BUILD_VERSION => return "LC_BUILD_VERSION",
        LC_DYLD_EXPORTS_TRIE => return "LC_DYLD_EXPORTS_TRIE",
        LC_DYLD_CHAINED_FIXUPS => return "LC_DYLD_CHAINED_FIXUPS",
        LC_FILESET_ENTRY => return "LC_FILESET_ENTRY",
        else => return "LC_UNKNOWN",
    }
}

pub struct SegmentCommand32 {
    pub cmd: u32;
    pub cmdsize: u32;
    pub segname: [16]u8;
    pub vmaddr: u32;
    pub vmsize: u32;
    pub fileoff: u32;
    pub filesize: u32;
    pub maxprot: u32;
    pub initprot: u32;
    pub nsects: u32;
    pub flags: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !SegmentCommand32 {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const raw_name = try greadSlice(bytes, *off, 16);
        let segname: [16]u8 = [0; 16];
        @memcpy(segname[0..16], raw_name);
        const vmaddr = try greadU32(bytes, *off, endian);
        const vmsize = try greadU32(bytes, *off, endian);
        const fileoff = try greadU32(bytes, *off, endian);
        const filesize = try greadU32(bytes, *off, endian);
        const maxprot = try greadU32(bytes, *off, endian);
        const initprot = try greadU32(bytes, *off, endian);
        const nsects = try greadU32(bytes, *off, endian);
        const flags = try greadU32(bytes, *off, endian);
        return SegmentCommand32{
            cmd: cmd,
            cmdsize: cmdsize,
            segname: segname,
            vmaddr: vmaddr,
            vmsize: vmsize,
            fileoff: fileoff,
            filesize: filesize,
            maxprot: maxprot,
            initprot: initprot,
            nsects: nsects,
            flags: flags,
        };
    }
}

pub struct SegmentCommand64 {
    pub cmd: u32;
    pub cmdsize: u32;
    pub segname: [16]u8;
    pub vmaddr: u64;
    pub vmsize: u64;
    pub fileoff: u64;
    pub filesize: u64;
    pub maxprot: u32;
    pub initprot: u32;
    pub nsects: u32;
    pub flags: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !SegmentCommand64 {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const raw_name = try greadSlice(bytes, *off, 16);
        let segname: [16]u8 = [0; 16];
        @memcpy(segname[0..16], raw_name);
        const vmaddr = try greadU64(bytes, *off, endian);
        const vmsize = try greadU64(bytes, *off, endian);
        const fileoff = try greadU64(bytes, *off, endian);
        const filesize = try greadU64(bytes, *off, endian);
        const maxprot = try greadU32(bytes, *off, endian);
        const initprot = try greadU32(bytes, *off, endian);
        const nsects = try greadU32(bytes, *off, endian);
        const flags = try greadU32(bytes, *off, endian);
        return SegmentCommand64{
            cmd: cmd,
            cmdsize: cmdsize,
            segname: segname,
            vmaddr: vmaddr,
            vmsize: vmsize,
            fileoff: fileoff,
            filesize: filesize,
            maxprot: maxprot,
            initprot: initprot,
            nsects: nsects,
            flags: flags,
        };
    }
}

pub struct Dylib {
    pub name: u32;
    pub timestamp: u32;
    pub current_version: u32;
    pub compatibility_version: u32;
}

pub struct DylibCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub dylib: Dylib;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !DylibCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const name = try greadU32(bytes, *off, endian);
        const timestamp = try greadU32(bytes, *off, endian);
        const current_version = try greadU32(bytes, *off, endian);
        const compatibility_version = try greadU32(bytes, *off, endian);
        return DylibCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            dylib: Dylib{
                name: name,
                timestamp: timestamp,
                current_version: current_version,
                compatibility_version: compatibility_version,
            },
        };
    }
}

pub struct DylinkerCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub name: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !DylinkerCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const name = try greadU32(bytes, *off, endian);
        return DylinkerCommand{ cmd: cmd, cmdsize: cmdsize, name: name };
    }
}

pub struct SymtabCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub symoff: u32;
    pub nsyms: u32;
    pub stroff: u32;
    pub strsize: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !SymtabCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const symoff = try greadU32(bytes, *off, endian);
        const nsyms = try greadU32(bytes, *off, endian);
        const stroff = try greadU32(bytes, *off, endian);
        const strsize = try greadU32(bytes, *off, endian);
        return SymtabCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            symoff: symoff,
            nsyms: nsyms,
            stroff: stroff,
            strsize: strsize,
        };
    }
}

pub struct DysymtabCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub ilocalsym: u32;
    pub nlocalsym: u32;
    pub iextdefsym: u32;
    pub nextdefsym: u32;
    pub iundefsym: u32;
    pub nundefsym: u32;
    pub tocoff: u32;
    pub ntoc: u32;
    pub modtaboff: u32;
    pub nmodtab: u32;
    pub extrefsymoff: u32;
    pub nextrefsyms: u32;
    pub indirectsymoff: u32;
    pub nindirectsyms: u32;
    pub extreloff: u32;
    pub nextrel: u32;
    pub locreloff: u32;
    pub nlocrel: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !DysymtabCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const ilocalsym = try greadU32(bytes, *off, endian);
        const nlocalsym = try greadU32(bytes, *off, endian);
        const iextdefsym = try greadU32(bytes, *off, endian);
        const nextdefsym = try greadU32(bytes, *off, endian);
        const iundefsym = try greadU32(bytes, *off, endian);
        const nundefsym = try greadU32(bytes, *off, endian);
        const tocoff = try greadU32(bytes, *off, endian);
        const ntoc = try greadU32(bytes, *off, endian);
        const modtaboff = try greadU32(bytes, *off, endian);
        const nmodtab = try greadU32(bytes, *off, endian);
        const extrefsymoff = try greadU32(bytes, *off, endian);
        const nextrefsyms = try greadU32(bytes, *off, endian);
        const indirectsymoff = try greadU32(bytes, *off, endian);
        const nindirectsyms = try greadU32(bytes, *off, endian);
        const extreloff = try greadU32(bytes, *off, endian);
        const nextrel = try greadU32(bytes, *off, endian);
        const locreloff = try greadU32(bytes, *off, endian);
        const nlocrel = try greadU32(bytes, *off, endian);
        return DysymtabCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            ilocalsym: ilocalsym,
            nlocalsym: nlocalsym,
            iextdefsym: iextdefsym,
            nextdefsym: nextdefsym,
            iundefsym: iundefsym,
            nundefsym: nundefsym,
            tocoff: tocoff,
            ntoc: ntoc,
            modtaboff: modtaboff,
            nmodtab: nmodtab,
            extrefsymoff: extrefsymoff,
            nextrefsyms: nextrefsyms,
            indirectsymoff: indirectsymoff,
            nindirectsyms: nindirectsyms,
            extreloff: extreloff,
            nextrel: nextrel,
            locreloff: locreloff,
            nlocrel: nlocrel,
        };
    }
}

pub struct UuidCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub uuid: [16]u8;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !UuidCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const raw = try greadSlice(bytes, *off, 16);
        let uuid: [16]u8 = [0; 16];
        @memcpy(uuid[0..16], raw);
        return UuidCommand{ cmd: cmd, cmdsize: cmdsize, uuid: uuid };
    }
}

pub struct RpathCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub path: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !RpathCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const path = try greadU32(bytes, *off, endian);
        return RpathCommand{ cmd: cmd, cmdsize: cmdsize, path: path };
    }
}

pub struct VersionMinCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub version: u32;
    pub sdk: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !VersionMinCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const version = try greadU32(bytes, *off, endian);
        const sdk = try greadU32(bytes, *off, endian);
        return VersionMinCommand{ cmd: cmd, cmdsize: cmdsize, version: version, sdk: sdk };
    }
}

pub struct BuildVersionCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub platform: u32;
    pub minos: u32;
    pub sdk: u32;
    pub ntools: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !BuildVersionCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const platform = try greadU32(bytes, *off, endian);
        const minos = try greadU32(bytes, *off, endian);
        const sdk = try greadU32(bytes, *off, endian);
        const ntools = try greadU32(bytes, *off, endian);
        return BuildVersionCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            platform: platform,
            minos: minos,
            sdk: sdk,
            ntools: ntools,
        };
    }
}

pub struct SourceVersionCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub version: u64;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !SourceVersionCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const version = try greadU64(bytes, *off, endian);
        return SourceVersionCommand{ cmd: cmd, cmdsize: cmdsize, version: version };
    }
}

pub struct EntryPointCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub entryoff: u64;
    pub stacksize: u64;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !EntryPointCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const entryoff = try greadU64(bytes, *off, endian);
        const stacksize = try greadU64(bytes, *off, endian);
        return EntryPointCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            entryoff: entryoff,
            stacksize: stacksize,
        };
    }
}

pub struct DyldInfoCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub rebase_off: u32;
    pub rebase_size: u32;
    pub bind_off: u32;
    pub bind_size: u32;
    pub weak_bind_off: u32;
    pub weak_bind_size: u32;
    pub lazy_bind_off: u32;
    pub lazy_bind_size: u32;
    pub export_off: u32;
    pub export_size: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !DyldInfoCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const rebase_off = try greadU32(bytes, *off, endian);
        const rebase_size = try greadU32(bytes, *off, endian);
        const bind_off = try greadU32(bytes, *off, endian);
        const bind_size = try greadU32(bytes, *off, endian);
        const weak_bind_off = try greadU32(bytes, *off, endian);
        const weak_bind_size = try greadU32(bytes, *off, endian);
        const lazy_bind_off = try greadU32(bytes, *off, endian);
        const lazy_bind_size = try greadU32(bytes, *off, endian);
        const export_off = try greadU32(bytes, *off, endian);
        const export_size = try greadU32(bytes, *off, endian);
        return DyldInfoCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            rebase_off: rebase_off,
            rebase_size: rebase_size,
            bind_off: bind_off,
            bind_size: bind_size,
            weak_bind_off: weak_bind_off,
            weak_bind_size: weak_bind_size,
            lazy_bind_off: lazy_bind_off,
            lazy_bind_size: lazy_bind_size,
            export_off: export_off,
            export_size: export_size,
        };
    }
}

pub struct LinkeditDataCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub dataoff: u32;
    pub datasize: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !LinkeditDataCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const dataoff = try greadU32(bytes, *off, endian);
        const datasize = try greadU32(bytes, *off, endian);
        return LinkeditDataCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            dataoff: dataoff,
            datasize: datasize,
        };
    }
}

pub struct EncryptionInfoCommand32 {
    pub cmd: u32;
    pub cmdsize: u32;
    pub cryptoff: u32;
    pub cryptsize: u32;
    pub cryptid: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !EncryptionInfoCommand32 {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const cryptoff = try greadU32(bytes, *off, endian);
        const cryptsize = try greadU32(bytes, *off, endian);
        const cryptid = try greadU32(bytes, *off, endian);
        return EncryptionInfoCommand32{
            cmd: cmd,
            cmdsize: cmdsize,
            cryptoff: cryptoff,
            cryptsize: cryptsize,
            cryptid: cryptid,
        };
    }
}

pub struct EncryptionInfoCommand64 {
    pub cmd: u32;
    pub cmdsize: u32;
    pub cryptoff: u32;
    pub cryptsize: u32;
    pub cryptid: u32;
    pub pad: u32;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !EncryptionInfoCommand64 {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const cryptoff = try greadU32(bytes, *off, endian);
        const cryptsize = try greadU32(bytes, *off, endian);
        const cryptid = try greadU32(bytes, *off, endian);
        const pad = try greadU32(bytes, *off, endian);
        return EncryptionInfoCommand64{
            cmd: cmd,
            cmdsize: cmdsize,
            cryptoff: cryptoff,
            cryptsize: cryptsize,
            cryptid: cryptid,
            pad: pad,
        };
    }
}

pub struct SubFrameworkCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub umbrella: u32;
}

pub struct NoteCommand {
    pub cmd: u32;
    pub cmdsize: u32;
    pub data_owner: [16]u8;
    pub offset: u64;
    pub size: u64;

    pub static fn parse(bytes: []const u8, offset: usize, endian: Endian): !NoteCommand {
        let off: usize = offset + 0;
        const cmd = try greadU32(bytes, *off, endian);
        const cmdsize = try greadU32(bytes, *off, endian);
        const raw = try greadSlice(bytes, *off, 16);
        let owner: [16]u8 = [0; 16];
        @memcpy(owner[0..16], raw);
        const note_off = try greadU64(bytes, *off, endian);
        const note_sz = try greadU64(bytes, *off, endian);
        return NoteCommand{
            cmd: cmd,
            cmdsize: cmdsize,
            data_owner: owner,
            offset: note_off,
            size: note_sz,
        };
    }
}

pub struct UnimplementedCommand {
    pub cmd: u32;
    pub cmdsize: u32;
}

/// Tagged union of all parsed Mach-O load command variants.
pub union(enum) CommandVariant {
    Segment32: SegmentCommand32,
    Segment64: SegmentCommand64,
    Symtab: SymtabCommand,
    Dysymtab: DysymtabCommand,
    LoadDylib: DylibCommand,
    IdDylib: DylibCommand,
    LoadWeakDylib: DylibCommand,
    ReexportDylib: DylibCommand,
    LoadUpwardDylib: DylibCommand,
    LazyLoadDylib: DylibCommand,
    LoadDylinker: DylinkerCommand,
    IdDylinker: DylinkerCommand,
    DyldEnvironment: DylinkerCommand,
    Uuid: UuidCommand,
    Rpath: RpathCommand,
    VersionMinMacosx: VersionMinCommand,
    VersionMinIphoneos: VersionMinCommand,
    VersionMinTvos: VersionMinCommand,
    VersionMinWatchos: VersionMinCommand,
    BuildVersion: BuildVersionCommand,
    SourceVersion: SourceVersionCommand,
    Main: EntryPointCommand,
    DyldInfo: DyldInfoCommand,
    DyldInfoOnly: DyldInfoCommand,
    CodeSignature: LinkeditDataCommand,
    SegmentSplitInfo: LinkeditDataCommand,
    FunctionStarts: LinkeditDataCommand,
    DataInCode: LinkeditDataCommand,
    DylibCodeSignDrs: LinkeditDataCommand,
    LinkerOptimizationHint: LinkeditDataCommand,
    DyldExportsTrie: LinkeditDataCommand,
    DyldChainedFixups: LinkeditDataCommand,
    EncryptionInfo32: EncryptionInfoCommand32,
    EncryptionInfo64: EncryptionInfoCommand64,
    Note: NoteCommand,
    Unimplemented: UnimplementedCommand,
}

/// A Mach-O load command with its file offset and parsed variant.
pub struct LoadCommand {
    pub offset: usize;
    pub command: CommandVariant;
    pub cmd: u32;
    pub cmdsize: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !LoadCommand {
        const start = offset.*;
        if (start + 8 > bytes.len) return GoblinError.BufferTooShort;
        const cmd = try preadU32(bytes, start, endian);
        const cmdsize = try preadU32(bytes, start + 4, endian);
        if (cmdsize < 8) return GoblinError.Malformed;
        const next_off = try checkedAdd(start, @as(usize, cmdsize));
        if (next_off > bytes.len) return GoblinError.BufferTooShort;

        let variant: CommandVariant = CommandVariant{ Unimplemented: UnimplementedCommand{ cmd: cmd, cmdsize: cmdsize } };
        switch (cmd) {
            LC_SEGMENT => variant = CommandVariant{ Segment32: try SegmentCommand32.parse(bytes, start, endian) },
            LC_SEGMENT_64 => variant = CommandVariant{ Segment64: try SegmentCommand64.parse(bytes, start, endian) },
            LC_SYMTAB => variant = CommandVariant{ Symtab: try SymtabCommand.parse(bytes, start, endian) },
            LC_DYSYMTAB => variant = CommandVariant{ Dysymtab: try DysymtabCommand.parse(bytes, start, endian) },
            LC_LOAD_DYLIB => variant = CommandVariant{ LoadDylib: try DylibCommand.parse(bytes, start, endian) },
            LC_ID_DYLIB => variant = CommandVariant{ IdDylib: try DylibCommand.parse(bytes, start, endian) },
            LC_LOAD_WEAK_DYLIB => variant = CommandVariant{ LoadWeakDylib: try DylibCommand.parse(bytes, start, endian) },
            LC_REEXPORT_DYLIB => variant = CommandVariant{ ReexportDylib: try DylibCommand.parse(bytes, start, endian) },
            LC_LOAD_UPWARD_DYLIB => variant = CommandVariant{ LoadUpwardDylib: try DylibCommand.parse(bytes, start, endian) },
            LC_LAZY_LOAD_DYLIB => variant = CommandVariant{ LazyLoadDylib: try DylibCommand.parse(bytes, start, endian) },
            LC_LOAD_DYLINKER => variant = CommandVariant{ LoadDylinker: try DylinkerCommand.parse(bytes, start, endian) },
            LC_ID_DYLINKER => variant = CommandVariant{ IdDylinker: try DylinkerCommand.parse(bytes, start, endian) },
            LC_DYLD_ENVIRONMENT => variant = CommandVariant{ DyldEnvironment: try DylinkerCommand.parse(bytes, start, endian) },
            LC_UUID => variant = CommandVariant{ Uuid: try UuidCommand.parse(bytes, start, endian) },
            LC_RPATH => variant = CommandVariant{ Rpath: try RpathCommand.parse(bytes, start, endian) },
            LC_VERSION_MIN_MACOSX => variant = CommandVariant{ VersionMinMacosx: try VersionMinCommand.parse(bytes, start, endian) },
            LC_VERSION_MIN_IPHONEOS => variant = CommandVariant{ VersionMinIphoneos: try VersionMinCommand.parse(bytes, start, endian) },
            LC_VERSION_MIN_TVOS => variant = CommandVariant{ VersionMinTvos: try VersionMinCommand.parse(bytes, start, endian) },
            LC_VERSION_MIN_WATCHOS => variant = CommandVariant{ VersionMinWatchos: try VersionMinCommand.parse(bytes, start, endian) },
            LC_BUILD_VERSION => variant = CommandVariant{ BuildVersion: try BuildVersionCommand.parse(bytes, start, endian) },
            LC_SOURCE_VERSION => variant = CommandVariant{ SourceVersion: try SourceVersionCommand.parse(bytes, start, endian) },
            LC_MAIN => variant = CommandVariant{ Main: try EntryPointCommand.parse(bytes, start, endian) },
            LC_DYLD_INFO => variant = CommandVariant{ DyldInfo: try DyldInfoCommand.parse(bytes, start, endian) },
            LC_DYLD_INFO_ONLY => variant = CommandVariant{ DyldInfoOnly: try DyldInfoCommand.parse(bytes, start, endian) },
            LC_CODE_SIGNATURE => variant = CommandVariant{ CodeSignature: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_SEGMENT_SPLIT_INFO => variant = CommandVariant{ SegmentSplitInfo: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_FUNCTION_STARTS => variant = CommandVariant{ FunctionStarts: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_DATA_IN_CODE => variant = CommandVariant{ DataInCode: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_DYLIB_CODE_SIGN_DRS => variant = CommandVariant{ DylibCodeSignDrs: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_LINKER_OPTIMIZATION_HINT => variant = CommandVariant{ LinkerOptimizationHint: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_DYLD_EXPORTS_TRIE => variant = CommandVariant{ DyldExportsTrie: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_DYLD_CHAINED_FIXUPS => variant = CommandVariant{ DyldChainedFixups: try LinkeditDataCommand.parse(bytes, start, endian) },
            LC_ENCRYPTION_INFO => variant = CommandVariant{ EncryptionInfo32: try EncryptionInfoCommand32.parse(bytes, start, endian) },
            LC_ENCRYPTION_INFO_64 => variant = CommandVariant{ EncryptionInfo64: try EncryptionInfoCommand64.parse(bytes, start, endian) },
            LC_NOTE => variant = CommandVariant{ Note: try NoteCommand.parse(bytes, start, endian) },
            else => {},
        }

        offset.* = next_off;
        return LoadCommand{
            offset: start,
            command: variant,
            cmd: cmd,
            cmdsize: cmdsize,
        };
    }

    pub fn nameStr(): []const u8 {
        return cmdToStr(_.cmd);
    }

    /// Reads a C string embedded inside this load command at relative `str_offset`.
    pub fn readString(bytes: []const u8, str_offset: u32): ![]const u8 {
        const start = try checkedAdd(_.offset, @as(usize, str_offset));
        const end = try checkedAdd(_.offset, @as(usize, _.cmdsize));
        if (start >= end or end > bytes.len) return GoblinError.BadOffset;
        return preadCStr(bytes[start..end], 0);
    }
}
