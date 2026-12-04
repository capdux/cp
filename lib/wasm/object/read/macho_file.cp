// Source: crates.io/object (https://github.com/gimli-rs/object)
// Mach-O 32/64-bit file header, universal (fat) binary, load command iterator,
// and segment readers mirroring `object::read::macho::{file, fat, load_command, segment}`.

import {
    Architecture,
    BinaryFormat,
    Endianness,
    FileFlags,
    SegmentFlags,
    SubArchitecture,
} from "../common.cp";
import {
    u32FromBeBytes,
    u32FromLeBytes,
    u64FromBeBytes,
    u64FromLeBytes,
} from "../endian.cp";
import {
    MH_MAGIC,
    MH_CIGAM,
    MH_MAGIC_64,
    MH_CIGAM_64,
    FAT_MAGIC,
    FAT_CIGAM,
    FAT_MAGIC_64,
    FAT_CIGAM_64,
    MH_OBJECT,
    MH_EXECUTE,
    MH_DYLIB,
    MH_BUNDLE,
    MH_CORE,
    CPU_TYPE_X86,
    CPU_TYPE_X86_64,
    CPU_TYPE_ARM,
    CPU_TYPE_ARM64,
    CPU_TYPE_ARM64_32,
    CPU_TYPE_POWERPC,
    CPU_TYPE_POWERPC64,
    CPU_SUBTYPE_ARM64E,
    CPU_SUBTYPE_MASK,
    LC_SEGMENT,
    LC_SEGMENT_64,
    LC_SYMTAB,
    LC_UUID,
    LC_MAIN,
    LC_LOAD_DYLIB,
    LC_ID_DYLIB,
} from "../macho.cp";
import {
    CodeView,
    FileRange,
    ObjectKind,
    ReadObjError,
    trimNulBytes,
} from "./mod.cp";
import { Object, ObjectSegment } from "./traits.cp";

const FEATURE_OBJECT_MACHO: bool = true;

// ============================================================================
// Mach-O Reader Traits (`MachHeader`, `FatArch`, `MachOSegmentTrait`)
// ============================================================================

/// A trait for generic access to `MachHeader32` and `MachHeader64`
/// mirroring `object::read::macho::MachHeader`.
@cfg(FEATURE_OBJECT_MACHO)
pub trait MachHeader {
    /// Return true if 64-bit Mach-O (`MH_MAGIC_64` / `MH_CIGAM_64`).
    fn isType64(): bool;
    /// Return true if little-endian.
    fn isLittleEndian(): bool;
    /// Raw magic word.
    fn magic(): u32;
    /// CPU type (`CPU_TYPE_*`).
    fn cputype(): u32;
    /// CPU subtype (`CPU_SUBTYPE_*`).
    fn cpusubtype(): u32;
    /// Mach-O file type (`MH_OBJECT`, `MH_EXECUTE`, `MH_DYLIB`, etc.).
    fn filetype(): u32;
    /// Number of load commands.
    fn ncmds(): u32;
    /// Total byte size of all load commands.
    fn sizeofcmds(): u32;
    /// Header flags (`MH_*`).
    fn flags(): u32;
}

/// A trait for generic access to `FatArch32` and `FatArch64`
/// mirroring `object::read::macho::FatArch`.
@cfg(FEATURE_OBJECT_MACHO)
pub trait FatArch {
    /// Target CPU type.
    fn cputype(): u32;
    /// Target CPU subtype.
    fn cpusubtype(): u32;
    /// Byte offset of this slice in the universal binary.
    fn offset(): u64;
    /// Byte size of this slice.
    fn size(): u64;
    /// Power-of-two alignment exponent.
    fn alignment(): u32;
}

/// A trait for generic access to `SegmentCommand32` and `SegmentCommand64`
/// mirroring `object::read::macho::Segment`.
@cfg(FEATURE_OBJECT_MACHO)
pub trait MachOSegmentTrait {
    /// Load command ID (`LC_SEGMENT` or `LC_SEGMENT_64`).
    fn cmd(): u32;
    /// Load command size in bytes.
    fn cmdsize(): u32;
    /// 16-byte segment name (`__TEXT`, `__DATA`, etc.).
    fn segname(): [16]u8;
    /// Virtual memory address.
    fn vmaddr(): u64;
    /// Virtual memory size.
    fn vmsize(): u64;
    /// File offset.
    fn fileoff(): u64;
    /// File size.
    fn filesize(): u64;
    /// Maximum VM protection.
    fn maxprot(): u32;
    /// Initial VM protection.
    fn initprot(): u32;
    /// Number of sections in this segment.
    fn nsects(): u32;
    /// Segment flags (`SG_*`).
    fn segFlags(): u32;
}

// ============================================================================
// Endian Helpers & Architecture Mapping
// ============================================================================

/// Read a 32-bit integer from `data` at `off` using `endian`.
pub fn machoReadU32(data: []const u8, off: usize, endian: Endianness): ReadObjError!u32 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [4]u8 = [data[off], data[off + 1], data[off + 2], data[off + 3]];
    if (endian == Endianness.Big) { return u32FromBeBytes(b); }
    return u32FromLeBytes(b);
}

/// Read a 64-bit integer from `data` at `off` using `endian`.
pub fn machoReadU64(data: []const u8, off: usize, endian: Endianness): ReadObjError!u64 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    const b: [8]u8 = [
        data[off], data[off + 1], data[off + 2], data[off + 3],
        data[off + 4], data[off + 5], data[off + 6], data[off + 7],
    ];
    if (endian == Endianness.Big) { return u64FromBeBytes(b); }
    return u64FromLeBytes(b);
}

/// Map a Mach-O `cputype` constant to an `Architecture`.
@cfg(FEATURE_OBJECT_MACHO)
pub fn machoCpuArchitecture(cputype: u32): Architecture {
    match (cputype) {
        CPU_TYPE_X86 => { return Architecture.I386; }
        CPU_TYPE_X86_64 => { return Architecture.X86_64; }
        CPU_TYPE_ARM => { return Architecture.Arm; }
        CPU_TYPE_ARM64 => { return Architecture.Aarch64; }
        CPU_TYPE_ARM64_32 => { return Architecture.Aarch64Ilp32; }
        CPU_TYPE_POWERPC => { return Architecture.PowerPc; }
        CPU_TYPE_POWERPC64 => { return Architecture.PowerPc64; }
        _ => { return Architecture.Unknown; }
    }
}

/// Map a Mach-O `(cputype, cpusubtype)` pair to an optional `SubArchitecture`.
@cfg(FEATURE_OBJECT_MACHO)
pub fn machoCpuSubArchitecture(cputype: u32, cpusubtype: u32): SubArchitecture? {
    if (cputype == CPU_TYPE_ARM64 && (cpusubtype & (0xFFFFFFFF - CPU_SUBTYPE_MASK)) == CPU_SUBTYPE_ARM64E) {
        return SubArchitecture.Arm64E;
    }
    return null;
}

// ============================================================================
// Parsed Mach-O Header, Fat Binary, Load Commands, Segments, and MachOFile
// ============================================================================

/// Decoded Mach-O 32-bit or 64-bit header implementing `MachHeader`.
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedMachHeader {
    /// True if 64-bit Mach-O.
    pub is_64: bool = true,
    /// Detected endianness.
    pub endian: Endianness = Endianness.Little,
    /// Raw magic word.
    pub raw_magic: u32 = MH_MAGIC_64,
    /// CPU type.
    pub cpu_type: u32 = 0,
    /// CPU subtype.
    pub cpu_subtype: u32 = 0,
    /// File type (`MH_*`).
    pub file_type: u32 = 0,
    /// Number of load commands.
    pub num_cmds: u32 = 0,
    /// Byte size of load commands.
    pub size_of_cmds: u32 = 0,
    /// Header flags.
    pub hdr_flags: u32 = 0,
    /// Size of this header in bytes (28 for 32-bit, 32 for 64-bit).
    pub header_size: usize = 32,

    /// Parse a Mach-O 32/64 header from `data`.
    pub static fn parse(data: []const u8): ReadObjError!ParsedMachHeader {
        if (data.len < 28) { return ReadObjError.UnexpectedEof; }
        const b4: [4]u8 = [data[0], data[1], data[2], data[3]];
        const m_be = u32FromBeBytes(b4);
        let is64 = false;
        let end = Endianness.Little;
        if (m_be == MH_MAGIC_64) {
            is64 = true;
            end = Endianness.Big;
        } else if (m_be == MH_CIGAM_64) {
            is64 = true;
            end = Endianness.Little;
        } else if (m_be == MH_MAGIC) {
            is64 = false;
            end = Endianness.Big;
        } else if (m_be == MH_CIGAM) {
            is64 = false;
            end = Endianness.Little;
        } else {
            return ReadObjError.InvalidMagic;
        }
        const hsz: usize = if (is64) 32 else 28;
        if (data.len < hsz) { return ReadObjError.UnexpectedEof; }
        return ParsedMachHeader {
            is_64: is64,
            endian: end,
            raw_magic: machoReadU32(data, 0, end)?,
            cpu_type: machoReadU32(data, 4, end)?,
            cpu_subtype: machoReadU32(data, 8, end)?,
            file_type: machoReadU32(data, 12, end)?,
            num_cmds: machoReadU32(data, 16, end)?,
            size_of_cmds: machoReadU32(data, 20, end)?,
            hdr_flags: machoReadU32(data, 24, end)?,
            header_size: hsz,
        };
    }
}

impl MachHeader for ParsedMachHeader {
    fn isType64(): bool { return _.is_64; }
    fn isLittleEndian(): bool { return _.endian == Endianness.Little; }
    fn magic(): u32 { return _.raw_magic; }
    fn cputype(): u32 { return _.cpu_type; }
    fn cpusubtype(): u32 { return _.cpu_subtype; }
    fn filetype(): u32 { return _.file_type; }
    fn ncmds(): u32 { return _.num_cmds; }
    fn sizeofcmds(): u32 { return _.size_of_cmds; }
    fn flags(): u32 { return _.hdr_flags; }
}

/// Decoded universal (fat) Mach-O architecture entry implementing `FatArch`.
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedFatArch {
    /// CPU type.
    pub cpu_type: u32 = 0,
    /// CPU subtype.
    pub cpu_subtype: u32 = 0,
    /// Slice file offset.
    pub slice_offset: u64 = 0,
    /// Slice file size.
    pub slice_size: u64 = 0,
    /// Power-of-two alignment.
    pub slice_align: u32 = 0,

    /// Return the raw Mach-O slice bytes for this architecture from `fat_data`.
    pub fn data(fat_data: []const u8): ReadObjError![]const u8 {
        const start = _.slice_offset as usize;
        const byte_len = _.slice_size as usize;
        if (start > fat_data.len || byte_len > fat_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return fat_data[start..(start + byte_len)];
    }

    /// Return the target `Architecture`.
    pub fn architecture(): Architecture {
        return machoCpuArchitecture(_.cpu_type);
    }
}

impl FatArch for ParsedFatArch {
    fn cputype(): u32 { return _.cpu_type; }
    fn cpusubtype(): u32 { return _.cpu_subtype; }
    fn offset(): u64 { return _.slice_offset; }
    fn size(): u64 { return _.slice_size; }
    fn alignment(): u32 { return _.slice_align; }
}

/// Parsed universal (fat) Mach-O binary (`object::read::macho::MachOFatFile`).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOFatFile {
    /// Complete fat binary bytes.
    pub data: []const u8,
    /// True if 64-bit fat header (`FAT_MAGIC_64`).
    pub is_64: bool = false,
    /// Number of architecture slices.
    pub nfat_arch: u32 = 0,

    /// Parse a universal Mach-O binary header from `data`.
    pub static fn parse(data: []const u8): ReadObjError!MachOFatFile {
        if (data.len < 8) { return ReadObjError.UnexpectedEof; }
        const magic = machoReadU32(data, 0, Endianness.Big)?;
        let is64 = false;
        if (magic == FAT_MAGIC) {
            is64 = false;
        } else if (magic == FAT_MAGIC_64) {
            is64 = true;
        } else {
            return ReadObjError.InvalidMagic;
        }
        const count = machoReadU32(data, 4, Endianness.Big)?;
        return MachOFatFile { data: data, is_64: is64, nfat_arch: count };
    }

    /// Read the `idx`-th `ParsedFatArch` entry.
    pub fn archAt(idx: usize): ReadObjError!ParsedFatArch? {
        if (idx >= (_.nfat_arch as usize)) { return null; }
        if (_.is_64) {
            const off = 8 + idx * 32;
            if (off + 32 > _.data.len) { return ReadObjError.UnexpectedEof; }
            return ParsedFatArch {
                cpu_type: machoReadU32(_.data, off, Endianness.Big)?,
                cpu_subtype: machoReadU32(_.data, off + 4, Endianness.Big)?,
                slice_offset: machoReadU64(_.data, off + 8, Endianness.Big)?,
                slice_size: machoReadU64(_.data, off + 16, Endianness.Big)?,
                slice_align: machoReadU32(_.data, off + 24, Endianness.Big)?,
            };
        }
        const off = 8 + idx * 20;
        if (off + 20 > _.data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedFatArch {
            cpu_type: machoReadU32(_.data, off, Endianness.Big)?,
            cpu_subtype: machoReadU32(_.data, off + 4, Endianness.Big)?,
            slice_offset: (machoReadU32(_.data, off + 8, Endianness.Big)?) as u64,
            slice_size: (machoReadU32(_.data, off + 12, Endianness.Big)?) as u64,
            slice_align: machoReadU32(_.data, off + 16, Endianness.Big)?,
        };
    }
}

/// A single raw Mach-O load command (`cmd`, `cmdsize`, and full command slice).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOLoadCommand {
    /// Load command ID (`LC_*`).
    pub cmd: u32 = 0,
    /// Load command byte size.
    pub cmdsize: u32 = 0,
    /// Full byte slice of the load command (including 8-byte header).
    pub data: []const u8,
}

/// Iterator over Mach-O load commands (`object::read::macho::LoadCommandIterator`).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct LoadCommandIterator {
    /// Slice covering all load commands.
    pub data: []const u8,
    /// Endianness.
    pub endian: Endianness = Endianness.Little,
    /// Remaining commands to yield.
    pub remaining: u32 = 0,
    /// Current byte offset in `data`.
    pub offset: usize = 0,

    /// Return the next load command, or `null` when finished.
    pub fn next(*_): ReadObjError!MachOLoadCommand? {
        if (_.remaining == 0 || _.offset + 8 > _.data.len) {
            return null;
        }
        const cmd = machoReadU32(_.data, _.offset, _.endian)?;
        const cmdsize = machoReadU32(_.data, _.offset + 4, _.endian)?;
        if (cmdsize < 8 || (cmdsize as usize) > _.data.len - _.offset) {
            return ReadObjError.InvalidHeader;
        }
        const slice = _.data[_.offset..(_.offset + (cmdsize as usize))];
        _.offset += cmdsize as usize;
        _.remaining -= 1;
        return MachOLoadCommand { cmd: cmd, cmdsize: cmdsize, data: slice };
    }
}

/// Decoded Mach-O 32-bit or 64-bit segment command implementing `MachOSegmentTrait` and `ObjectSegment`.
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOSegment {
    /// Complete Mach-O file bytes.
    pub file_data: []const u8,
    /// Load command ID.
    pub cmd_id: u32 = LC_SEGMENT_64,
    /// Load command byte size.
    pub cmd_size: u32 = 0,
    /// 16-byte segment name.
    pub seg_name: [16]u8,
    /// Virtual memory address.
    pub vm_addr: u64 = 0,
    /// Virtual memory size.
    pub vm_size: u64 = 0,
    /// File offset.
    pub file_off: u64 = 0,
    /// File size.
    pub file_size: u64 = 0,
    /// Maximum VM protection.
    pub max_prot: u32 = 0,
    /// Initial VM protection.
    pub init_prot: u32 = 0,
    /// Number of sections in this segment.
    pub num_sects: u32 = 0,
    /// Segment flags.
    pub seg_flags: u32 = 0,

    /// Parse a `LC_SEGMENT` or `LC_SEGMENT_64` load command slice.
    pub static fn parse(file_data: []const u8, cmd_slice: []const u8, is_64: bool, endian: Endianness): ReadObjError!MachOSegment {
        const min_sz: usize = if (is_64) 72 else 56;
        if (cmd_slice.len < min_sz) { return ReadObjError.UnexpectedEof; }
        let sname: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            sname[i] = cmd_slice[8 + i];
            i += 1;
        }
        if (is_64) {
            return MachOSegment {
                file_data: file_data,
                cmd_id: machoReadU32(cmd_slice, 0, endian)?,
                cmd_size: machoReadU32(cmd_slice, 4, endian)?,
                seg_name: sname,
                vm_addr: machoReadU64(cmd_slice, 24, endian)?,
                vm_size: machoReadU64(cmd_slice, 32, endian)?,
                file_off: machoReadU64(cmd_slice, 40, endian)?,
                file_size: machoReadU64(cmd_slice, 48, endian)?,
                max_prot: machoReadU32(cmd_slice, 56, endian)?,
                init_prot: machoReadU32(cmd_slice, 60, endian)?,
                num_sects: machoReadU32(cmd_slice, 64, endian)?,
                seg_flags: machoReadU32(cmd_slice, 68, endian)?,
            };
        }
        return MachOSegment {
            file_data: file_data,
            cmd_id: machoReadU32(cmd_slice, 0, endian)?,
            cmd_size: machoReadU32(cmd_slice, 4, endian)?,
            seg_name: sname,
            vm_addr: (machoReadU32(cmd_slice, 24, endian)?) as u64,
            vm_size: (machoReadU32(cmd_slice, 28, endian)?) as u64,
            file_off: (machoReadU32(cmd_slice, 32, endian)?) as u64,
            file_size: (machoReadU32(cmd_slice, 36, endian)?) as u64,
            max_prot: machoReadU32(cmd_slice, 40, endian)?,
            init_prot: machoReadU32(cmd_slice, 44, endian)?,
            num_sects: machoReadU32(cmd_slice, 48, endian)?,
            seg_flags: machoReadU32(cmd_slice, 52, endian)?,
        };
    }
}

impl MachOSegmentTrait for MachOSegment {
    fn cmd(): u32 { return _.cmd_id; }
    fn cmdsize(): u32 { return _.cmd_size; }
    fn segname(): [16]u8 { return _.seg_name; }
    fn vmaddr(): u64 { return _.vm_addr; }
    fn vmsize(): u64 { return _.vm_size; }
    fn fileoff(): u64 { return _.file_off; }
    fn filesize(): u64 { return _.file_size; }
    fn maxprot(): u32 { return _.max_prot; }
    fn initprot(): u32 { return _.init_prot; }
    fn nsects(): u32 { return _.num_sects; }
    fn segFlags(): u32 { return _.seg_flags; }
}

impl ObjectSegment for MachOSegment {
    fn address(): u64 { return _.vm_addr; }
    fn size(): u64 { return _.vm_size; }
    fn alignment(): u64 { return 4096; }
    fn fileRange(): FileRange { return FileRange { offset: _.file_off, size: _.file_size }; }
    fn data(): ReadObjError![]const u8 {
        const start = _.file_off as usize;
        const byte_len = _.file_size as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn dataRange(range_addr: u64, range_size: u64): ReadObjError!([]const u8)? {
        if (range_addr < _.vm_addr) { return null; }
        const rel = range_addr - _.vm_addr;
        if (rel > _.file_size || range_size > _.file_size - rel) { return null; }
        const start = (_.file_off + rel) as usize;
        const byte_len = range_size as usize;
        if (start > _.file_data.len || byte_len > _.file_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return _.file_data[start..(start + byte_len)];
    }
    fn nameBytes(): ReadObjError!([]const u8)? {
        return trimNulBytes(_.seg_name[0..16]);
    }
    fn flags(): SegmentFlags {
        return SegmentFlags.machO(_.seg_flags, _.max_prot, _.init_prot);
    }
}

/// A parsed Mach-O 32-bit or 64-bit object file implementing `Object` (`object::read::macho::MachOFile`).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOFile {
    /// Complete Mach-O file bytes.
    pub data: []const u8,
    /// Decoded Mach-O header.
    pub header: ParsedMachHeader,
    /// Count of segments.
    pub num_segments: usize = 0,
    /// Count of sections across all segments.
    pub num_sections: usize = 0,
    /// Count of symbols in `LC_SYMTAB`.
    pub num_symbols: usize = 0,
    /// File offset of `LC_SYMTAB` symbol table.
    pub symoff: u32 = 0,
    /// File offset of `LC_SYMTAB` string table.
    pub stroff: u32 = 0,
    /// Size of `LC_SYMTAB` string table.
    pub strsize: u32 = 0,
    /// Optional 16-byte UUID from `LC_UUID`.
    pub uuid_bytes: [16]u8,
    /// Whether `LC_UUID` was found.
    pub has_uuid: bool = false,
    /// Entry point offset from `LC_MAIN`.
    pub entry_offset: u64 = 0,

    /// Parse a Mach-O 32/64 file from `data`.
    pub static fn parse(data: []const u8): ReadObjError!MachOFile {
        const hdr = ParsedMachHeader.parse(data)?;
        const cmds_start = hdr.header_size;
        const cmds_end = cmds_start + (hdr.size_of_cmds as usize);
        if (cmds_end > data.len) { return ReadObjError.UnexpectedEof; }

        let iter = LoadCommandIterator {
            data: data[cmds_start..cmds_end],
            endian: hdr.endian,
            remaining: hdr.num_cmds,
            offset: 0,
        };
        let segs: usize = 0;
        let sects: usize = 0;
        let nsyms: usize = 0;
        let symoff_v: u32 = 0;
        let stroff_v: u32 = 0;
        let strsize_v: u32 = 0;
        let uuid_arr: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let found_uuid = false;
        let entry_off: u64 = 0;

        while (true) {
            const cmd_opt = iter.next()?;
            if (cmd_opt == null) { break; }
            const lc = cmd_opt ?? MachOLoadCommand { data: data[0..0] };
            if (lc.cmd == LC_SEGMENT || lc.cmd == LC_SEGMENT_64) {
                const seg = MachOSegment.parse(data, lc.data, lc.cmd == LC_SEGMENT_64, hdr.endian)?;
                segs += 1;
                sects += seg.num_sects as usize;
            } else if (lc.cmd == LC_SYMTAB && lc.data.len >= 24) {
                symoff_v = machoReadU32(lc.data, 8, hdr.endian)?;
                nsyms = (machoReadU32(lc.data, 12, hdr.endian)?) as usize;
                stroff_v = machoReadU32(lc.data, 16, hdr.endian)?;
                strsize_v = machoReadU32(lc.data, 20, hdr.endian)?;
            } else if (lc.cmd == LC_UUID && lc.data.len >= 24) {
                let k: usize = 0;
                while (k < 16) {
                    uuid_arr[k] = lc.data[8 + k];
                    k += 1;
                }
                found_uuid = true;
            } else if (lc.cmd == LC_MAIN && lc.data.len >= 24) {
                entry_off = machoReadU64(lc.data, 8, hdr.endian)?;
            }
        }

        return MachOFile {
            data: data,
            header: hdr,
            num_segments: segs,
            num_sections: sects,
            num_symbols: nsyms,
            symoff: symoff_v,
            stroff: stroff_v,
            strsize: strsize_v,
            uuid_bytes: uuid_arr,
            has_uuid: found_uuid,
            entry_offset: entry_off,
        };
    }

    /// Return a `LoadCommandIterator` over all load commands in this file.
    pub fn loadCommands(): LoadCommandIterator {
        const start = _.header.header_size;
        const end = start + (_.header.size_of_cmds as usize);
        return LoadCommandIterator {
            data: _.data[start..end],
            endian: _.header.endian,
            remaining: _.header.num_cmds,
            offset: 0,
        };
    }
}

impl Object for MachOFile {
    fn architecture(): Architecture { return machoCpuArchitecture(_.header.cpu_type); }
    fn subArchitecture(): SubArchitecture? { return machoCpuSubArchitecture(_.header.cpu_type, _.header.cpu_subtype); }
    fn endianness(): Endianness { return _.header.endian; }
    fn isLittleEndian(): bool { return _.header.endian == Endianness.Little; }
    fn is64(): bool { return _.header.is_64; }
    fn format(): BinaryFormat { return BinaryFormat.MachO; }
    fn kind(): ObjectKind {
        match (_.header.file_type) {
            MH_OBJECT => { return ObjectKind.Relocatable; }
            MH_EXECUTE => { return ObjectKind.Executable; }
            MH_DYLIB => { return ObjectKind.Dynamic; }
            MH_BUNDLE => { return ObjectKind.Dynamic; }
            MH_CORE => { return ObjectKind.Core; }
            _ => { return ObjectKind.Unknown; }
        }
    }
    fn hasDebugSymbols(): bool { return false; }
    fn machUuid(): ReadObjError!([16]u8)? {
        if (_.has_uuid) { return _.uuid_bytes; }
        return null;
    }
    fn buildId(): ReadObjError!([]const u8)? { return null; }
    fn gnuDebuglink(): ReadObjError!([]const u8)? { return null; }
    fn pdbInfo(): ReadObjError!CodeView? { return null; }
    fn entry(): u64 { return _.entry_offset; }
    fn relativeAddressBase(): u64 { return 0; }
    fn flags(): FileFlags { return FileFlags.machO(_.header.hdr_flags); }
    fn segmentCount(): usize { return _.num_segments; }
    fn sectionCount(): usize { return _.num_sections; }
    fn symbolCount(): usize { return _.num_symbols; }
    fn dynamicSymbolCount(): usize { return 0; }
    fn comdatCount(): usize { return 0; }
}
