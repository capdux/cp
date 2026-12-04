// Source: crates.io/object (https://github.com/gimli-rs/object)
// Complete Mach-O load command parsers (dylibs, rpaths, build versions,
// version_min, source_version, symtab, dysymtab, dyld_info, linkedit_data,
// encryption_info, entry_point, note, fileset_entry) and relocation decoding
// mirroring `object::read::macho::{load_command, relocation}`.

import {
    Architecture,
    Endianness,
    RelocationEncoding,
    RelocationFlags,
    RelocationKind,
} from "../common.cp";
import {
    LC_SYMTAB,
    LC_DYSYMTAB,
    LC_LOAD_DYLIB,
    LC_ID_DYLIB,
    LC_LOAD_WEAK_DYLIB,
    LC_REEXPORT_DYLIB,
    LC_LAZY_LOAD_DYLIB,
    LC_LOAD_UPWARD_DYLIB,
    LC_LOAD_DYLINKER,
    LC_ID_DYLINKER,
    LC_DYLD_ENVIRONMENT,
    LC_RPATH,
    LC_UUID,
    LC_CODE_SIGNATURE,
    LC_SEGMENT_SPLIT_INFO,
    LC_FUNCTION_STARTS,
    LC_DATA_IN_CODE,
    LC_DYLIB_CODE_SIGN_DRS,
    LC_LINKER_OPTIMIZATION_HINT,
    LC_DYLD_EXPORTS_TRIE,
    LC_DYLD_CHAINED_FIXUPS,
    LC_DYLD_INFO,
    LC_DYLD_INFO_ONLY,
    LC_VERSION_MIN_MACOSX,
    LC_VERSION_MIN_IPHONEOS,
    LC_VERSION_MIN_TVOS,
    LC_VERSION_MIN_WATCHOS,
    LC_BUILD_VERSION,
    LC_SOURCE_VERSION,
    LC_MAIN,
    LC_ENCRYPTION_INFO,
    LC_ENCRYPTION_INFO_64,
    LC_NOTE,
    LC_FILESET_ENTRY,
    X86_64_RELOC_UNSIGNED,
    X86_64_RELOC_SIGNED,
    X86_64_RELOC_BRANCH,
    X86_64_RELOC_GOT_LOAD,
    X86_64_RELOC_GOT,
    X86_64_RELOC_SUBTRACTOR,
    X86_64_RELOC_SIGNED_1,
    X86_64_RELOC_SIGNED_2,
    X86_64_RELOC_SIGNED_4,
    ARM64_RELOC_UNSIGNED,
    ARM64_RELOC_SUBTRACTOR,
    ARM64_RELOC_BRANCH26,
    ARM64_RELOC_PAGE21,
    ARM64_RELOC_PAGEOFF12,
    ARM64_RELOC_GOT_LOAD_PAGE21,
    ARM64_RELOC_GOT_LOAD_PAGEOFF12,
    ARM64_RELOC_POINTER_TO_GOT,
    ARM64_RELOC_TLVP_LOAD_PAGE21,
    ARM64_RELOC_TLVP_LOAD_PAGEOFF12,
    ARM64_RELOC_ADDEND,
} from "../macho.cp";
import { ReadObjError, trimNulBytes } from "./mod.cp";
import { machoReadU32, machoReadU64 } from "./macho_file.cp";

const FEATURE_OBJECT_MACHO_LC: bool = true;

/// Extract a NUL-terminated string from a Mach-O load command using an `lc_str` offset.
@cfg(FEATURE_OBJECT_MACHO_LC)
pub fn machoReadLcString(cmd_data: []const u8, str_offset: u32): ReadObjError![]const u8 {
    const start = str_offset as usize;
    if (start >= cmd_data.len) { return ReadObjError.InvalidString; }
    return trimNulBytes(cmd_data[start..cmd_data.len]);
}

/// Parsed `LC_LOAD_DYLIB` / `LC_ID_DYLIB` / `LC_REEXPORT_DYLIB` / `LC_LOAD_WEAK_DYLIB`.
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug)]
pub struct ParsedDylibCommand {
    /// Load command ID (`LC_*_DYLIB`).
    pub cmd: u32 = LC_LOAD_DYLIB,
    /// Dylib install path bytes.
    pub name: []const u8,
    /// Build timestamp.
    pub timestamp: u32 = 0,
    /// Current version (`XXXX.YY.ZZ` packed).
    pub current_version: u32 = 0,
    /// Compatibility version (`XXXX.YY.ZZ` packed).
    pub compatibility_version: u32 = 0,

    /// Parse a dylib load command from `cmd_data`.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedDylibCommand {
        if (cmd_data.len < 24) { return ReadObjError.UnexpectedEof; }
        const cmd = machoReadU32(cmd_data, 0, endian)?;
        const name_off = machoReadU32(cmd_data, 8, endian)?;
        return ParsedDylibCommand {
            cmd: cmd,
            name: machoReadLcString(cmd_data, name_off)?,
            timestamp: machoReadU32(cmd_data, 12, endian)?,
            current_version: machoReadU32(cmd_data, 16, endian)?,
            compatibility_version: machoReadU32(cmd_data, 20, endian)?,
        };
    }

    /// Return true if this is a weak dylib dependency (`LC_LOAD_WEAK_DYLIB`).
    pub fn isWeak(): bool { return _.cmd == LC_LOAD_WEAK_DYLIB; }
    /// Return true if this dylib is re-exported (`LC_REEXPORT_DYLIB`).
    pub fn isReexport(): bool { return _.cmd == LC_REEXPORT_DYLIB; }
}

/// Parsed `LC_LOAD_DYLINKER` / `LC_ID_DYLINKER` / `LC_RPATH`.
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug)]
pub struct ParsedPathCommand {
    /// Load command ID.
    pub cmd: u32 = 0,
    /// Resolved path bytes.
    pub path: []const u8,

    /// Parse a path-bearing load command (`LC_RPATH`, `LC_LOAD_DYLINKER`, etc.).
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedPathCommand {
        if (cmd_data.len < 12) { return ReadObjError.UnexpectedEof; }
        const cmd = machoReadU32(cmd_data, 0, endian)?;
        const path_off = machoReadU32(cmd_data, 8, endian)?;
        return ParsedPathCommand {
            cmd: cmd,
            path: machoReadLcString(cmd_data, path_off)?,
        };
    }
}

/// Parsed `LC_SYMTAB` load command (24 bytes).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedSymtabCommand {
    /// File offset of the symbol table.
    pub symoff: u32 = 0,
    /// Number of symbol entries.
    pub nsyms: u32 = 0,
    /// File offset of the string table.
    pub stroff: u32 = 0,
    /// Size of the string table in bytes.
    pub strsize: u32 = 0,

    /// Parse a 24-byte `LC_SYMTAB` command.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedSymtabCommand {
        if (cmd_data.len < 24) { return ReadObjError.UnexpectedEof; }
        return ParsedSymtabCommand {
            symoff: machoReadU32(cmd_data, 8, endian)?,
            nsyms: machoReadU32(cmd_data, 12, endian)?,
            stroff: machoReadU32(cmd_data, 16, endian)?,
            strsize: machoReadU32(cmd_data, 20, endian)?,
        };
    }
}

/// Parsed `LC_DYSYMTAB` load command (80 bytes).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedDysymtabCommand {
    /// Index of first local symbol.
    pub ilocalsym: u32 = 0,
    /// Number of local symbols.
    pub nlocalsym: u32 = 0,
    /// Index of first externally defined symbol.
    pub iextdefsym: u32 = 0,
    /// Number of externally defined symbols.
    pub nextdefsym: u32 = 0,
    /// Index of first undefined symbol.
    pub iundefsym: u32 = 0,
    /// Number of undefined symbols.
    pub nundefsym: u32 = 0,
    /// File offset of indirect symbol table.
    pub indirectsymoff: u32 = 0,
    /// Number of indirect symbol entries.
    pub nindirectsyms: u32 = 0,
    /// File offset of external relocations.
    pub extreloff: u32 = 0,
    /// Number of external relocations.
    pub nextrel: u32 = 0,
    /// File offset of local relocations.
    pub locreloff: u32 = 0,
    /// Number of local relocations.
    pub nlocrel: u32 = 0,

    /// Parse an 80-byte `LC_DYSYMTAB` command.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedDysymtabCommand {
        if (cmd_data.len < 80) { return ReadObjError.UnexpectedEof; }
        return ParsedDysymtabCommand {
            ilocalsym: machoReadU32(cmd_data, 8, endian)?,
            nlocalsym: machoReadU32(cmd_data, 12, endian)?,
            iextdefsym: machoReadU32(cmd_data, 16, endian)?,
            nextdefsym: machoReadU32(cmd_data, 20, endian)?,
            iundefsym: machoReadU32(cmd_data, 24, endian)?,
            nundefsym: machoReadU32(cmd_data, 28, endian)?,
            indirectsymoff: machoReadU32(cmd_data, 56, endian)?,
            nindirectsyms: machoReadU32(cmd_data, 60, endian)?,
            extreloff: machoReadU32(cmd_data, 64, endian)?,
            nextrel: machoReadU32(cmd_data, 68, endian)?,
            locreloff: machoReadU32(cmd_data, 72, endian)?,
            nlocrel: machoReadU32(cmd_data, 76, endian)?,
        };
    }
}

/// Parsed `LC_DYLD_INFO` / `LC_DYLD_INFO_ONLY` load command (48 bytes).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedDyldInfoCommand {
    /// File offset of rebase info.
    pub rebase_off: u32 = 0,
    /// Byte size of rebase info.
    pub rebase_size: u32 = 0,
    /// File offset of bind info.
    pub bind_off: u32 = 0,
    /// Byte size of bind info.
    pub bind_size: u32 = 0,
    /// File offset of weak bind info.
    pub weak_bind_off: u32 = 0,
    /// Byte size of weak bind info.
    pub weak_bind_size: u32 = 0,
    /// File offset of lazy bind info.
    pub lazy_bind_off: u32 = 0,
    /// Byte size of lazy bind info.
    pub lazy_bind_size: u32 = 0,
    /// File offset of export trie.
    pub export_off: u32 = 0,
    /// Byte size of export trie.
    pub export_size: u32 = 0,

    /// Parse a 48-byte `LC_DYLD_INFO` command.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedDyldInfoCommand {
        if (cmd_data.len < 48) { return ReadObjError.UnexpectedEof; }
        return ParsedDyldInfoCommand {
            rebase_off: machoReadU32(cmd_data, 8, endian)?,
            rebase_size: machoReadU32(cmd_data, 12, endian)?,
            bind_off: machoReadU32(cmd_data, 16, endian)?,
            bind_size: machoReadU32(cmd_data, 20, endian)?,
            weak_bind_off: machoReadU32(cmd_data, 24, endian)?,
            weak_bind_size: machoReadU32(cmd_data, 28, endian)?,
            lazy_bind_off: machoReadU32(cmd_data, 32, endian)?,
            lazy_bind_size: machoReadU32(cmd_data, 36, endian)?,
            export_off: machoReadU32(cmd_data, 40, endian)?,
            export_size: machoReadU32(cmd_data, 44, endian)?,
        };
    }
}

/// Parsed `LC_BUILD_VERSION` load command (24 bytes + `ntools * 8`).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedBuildVersionCommand {
    /// Target platform (`PLATFORM_MACOS`, `PLATFORM_IOS`, etc.).
    pub platform: u32 = 0,
    /// Minimum OS version (`XXXX.YY.ZZ`).
    pub minos: u32 = 0,
    /// SDK version (`XXXX.YY.ZZ`).
    pub sdk: u32 = 0,
    /// Number of trailing `BuildToolVersion` records.
    pub ntools: u32 = 0,

    /// Parse a 24-byte `LC_BUILD_VERSION` header.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedBuildVersionCommand {
        if (cmd_data.len < 24) { return ReadObjError.UnexpectedEof; }
        return ParsedBuildVersionCommand {
            platform: machoReadU32(cmd_data, 8, endian)?,
            minos: machoReadU32(cmd_data, 12, endian)?,
            sdk: machoReadU32(cmd_data, 16, endian)?,
            ntools: machoReadU32(cmd_data, 20, endian)?,
        };
    }
}

/// Parsed `LC_VERSION_MIN_*` load command (16 bytes).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedVersionMinCommand {
    /// Load command ID (`LC_VERSION_MIN_MACOSX`, etc.).
    pub cmd: u32 = LC_VERSION_MIN_MACOSX,
    /// Minimum OS version (`XXXX.YY.ZZ`).
    pub version: u32 = 0,
    /// SDK version (`XXXX.YY.ZZ`).
    pub sdk: u32 = 0,

    /// Parse a 16-byte `LC_VERSION_MIN_*` command.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedVersionMinCommand {
        if (cmd_data.len < 16) { return ReadObjError.UnexpectedEof; }
        return ParsedVersionMinCommand {
            cmd: machoReadU32(cmd_data, 0, endian)?,
            version: machoReadU32(cmd_data, 8, endian)?,
            sdk: machoReadU32(cmd_data, 12, endian)?,
        };
    }
}

/// Parsed `LC_SOURCE_VERSION` load command (16 bytes).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedSourceVersionCommand {
    /// Packed `A.B.C.D.E` version (24.10.10.10.10 bits).
    pub version: u64 = 0,

    /// Parse a 16-byte `LC_SOURCE_VERSION` command.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedSourceVersionCommand {
        if (cmd_data.len < 16) { return ReadObjError.UnexpectedEof; }
        return ParsedSourceVersionCommand { version: machoReadU64(cmd_data, 8, endian)? };
    }
}

/// Parsed `LC_MAIN` entry point command (24 bytes).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedEntryPointCommand {
    /// File offset of `main()` relative to `__TEXT`.
    pub entryoff: u64 = 0,
    /// Initial stack size (0 = default).
    pub stacksize: u64 = 0,

    /// Parse a 24-byte `LC_MAIN` command.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedEntryPointCommand {
        if (cmd_data.len < 24) { return ReadObjError.UnexpectedEof; }
        return ParsedEntryPointCommand {
            entryoff: machoReadU64(cmd_data, 8, endian)?,
            stacksize: machoReadU64(cmd_data, 16, endian)?,
        };
    }
}

/// Parsed `LinkeditDataCommand` (`LC_CODE_SIGNATURE`, `LC_FUNCTION_STARTS`, `LC_DATA_IN_CODE`, `LC_DYLD_CHAINED_FIXUPS`, `LC_DYLD_EXPORTS_TRIE`).
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedLinkeditDataCommand {
    /// Load command ID.
    pub cmd: u32 = 0,
    /// File offset in `__LINKEDIT`.
    pub dataoff: u32 = 0,
    /// Byte length of the data blob.
    pub datasize: u32 = 0,

    /// Parse a 16-byte `LinkeditDataCommand`.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedLinkeditDataCommand {
        if (cmd_data.len < 16) { return ReadObjError.UnexpectedEof; }
        return ParsedLinkeditDataCommand {
            cmd: machoReadU32(cmd_data, 0, endian)?,
            dataoff: machoReadU32(cmd_data, 8, endian)?,
            datasize: machoReadU32(cmd_data, 12, endian)?,
        };
    }
}

/// Parsed `LC_ENCRYPTION_INFO` / `LC_ENCRYPTION_INFO_64` load command.
@cfg(FEATURE_OBJECT_MACHO_LC)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedEncryptionInfoCommand {
    /// File offset of encrypted range.
    pub cryptoff: u32 = 0,
    /// Byte length of encrypted range.
    pub cryptsize: u32 = 0,
    /// Encryption system ID (0 = not encrypted).
    pub cryptid: u32 = 0,

    /// Parse an encryption info load command.
    pub static fn parse(cmd_data: []const u8, endian: Endianness): ReadObjError!ParsedEncryptionInfoCommand {
        if (cmd_data.len < 20) { return ReadObjError.UnexpectedEof; }
        return ParsedEncryptionInfoCommand {
            cryptoff: machoReadU32(cmd_data, 8, endian)?,
            cryptsize: machoReadU32(cmd_data, 12, endian)?,
            cryptid: machoReadU32(cmd_data, 16, endian)?,
        };
    }
}

/// Decode a Mach-O relocation `(arch, r_type, r_pcrel, r_length)` into generic `RelocationFlags`.
@cfg(FEATURE_OBJECT_MACHO_LC)
pub fn decodeMachORelocationFlags(arch: Architecture, r_type: u8, r_pcrel: bool, r_length: u8): RelocationFlags {
    const bits: u8 = ((1 as u8) << (r_length as u3)) * 8;
    if (arch == Architecture.X86_64) {
        if (r_type == (X86_64_RELOC_UNSIGNED as u8)) {
            return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, bits);
        }
        if (r_type == (X86_64_RELOC_SIGNED as u8) && r_pcrel) {
            return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.X86RipRelative, bits);
        }
        if (r_type == (X86_64_RELOC_BRANCH as u8) && r_pcrel) {
            return RelocationFlags.generic(RelocationKind.Relative, RelocationEncoding.X86Branch, bits);
        }
        if (r_type == (X86_64_RELOC_GOT_LOAD as u8) && r_pcrel) {
            return RelocationFlags.generic(RelocationKind.GotRelative, RelocationEncoding.X86RipRelativeMovq, bits);
        }
        if (r_type == (X86_64_RELOC_GOT as u8) && r_pcrel) {
            return RelocationFlags.generic(RelocationKind.GotRelative, RelocationEncoding.X86RipRelative, bits);
        }
        return RelocationFlags.machO(r_type, r_pcrel, r_length);
    }
    if (arch == Architecture.Aarch64) {
        if (r_type == (ARM64_RELOC_UNSIGNED as u8)) {
            return RelocationFlags.generic(RelocationKind.Absolute, RelocationEncoding.Generic, bits);
        }
        if (r_type == (ARM64_RELOC_BRANCH26 as u8) && r_pcrel) {
            return RelocationFlags.generic(RelocationKind.PltRelative, RelocationEncoding.AArch64Call, 26);
        }
        return RelocationFlags.machO(r_type, r_pcrel, r_length);
    }
    return RelocationFlags.machO(r_type, r_pcrel, r_length);
}
