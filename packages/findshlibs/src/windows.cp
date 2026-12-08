// Windows PE/COFF shared library segment, PE signature, and CodeView PDB 7.0 parser.
const std = @import("std");
import { Svma, Avma, Bias, IterationControl, SharedLibraryId } from "./types.cp";

pub const IMAGE_DOS_SIGNATURE: u16 = 0x5A4D; // "MZ"
pub const IMAGE_NT_SIGNATURE: u32 = 0x00004550; // "PE\0\0"
pub const IMAGE_SCN_CNT_CODE: u32 = 0x00000020;
pub const IMAGE_SCN_MEM_EXECUTE: u32 = 0x20000000;
pub const CV_SIGNATURE_RSDS: u32 = 0x53445352; // "RSDS"

/// Parsed PE section header (`IMAGE_SECTION_HEADER`).
pub const PeSectionHeader = struct {
    name_bytes: [8]u8,
    virtual_size: u32,
    virtual_address: u32,
    size_of_raw_data: u32,
    pointer_to_raw_data: u32,
    characteristics: u32,

    pub fn nameSlice(): []const u8 {
        const nul = std.mem.indexOfScalar(u8, &_.name_bytes, 0) orelse 8;
        return _.name_bytes[0..nul];
    }
};

/// Parsed CodeView PDB 7.0 (`RSDS`) record.
pub const CodeViewPdb70 = struct {
    guid: [16]u8,
    age: u32,
    pdb_path: []const u8,
};

/// Parses a Windows CodeView PDB 7.0 (`RSDS`) debug record, converting the mixed-endian
/// Microsoft GUID layout into canonical big-endian UUID byte order.
pub fn parseCodeViewPdb70(data: []const u8): !CodeViewPdb70 {
    if (data.len < 24) return error.InvalidCodeView;
    const sig = std.mem.readInt(u32, data[0..4], .little);
    if (sig != CV_SIGNATURE_RSDS) return error.InvalidCodeView;

    // Microsoft GUID: Data1 (u32 LE), Data2 (u16 LE), Data3 (u16 LE), Data4 ([8]u8)
    let guid: [16]u8 = undefined;
    guid[0] = data[7];
    guid[1] = data[6];
    guid[2] = data[5];
    guid[3] = data[4];
    guid[4] = data[9];
    guid[5] = data[8];
    guid[6] = data[11];
    guid[7] = data[10];
    @memcpy(guid[8..16], data[12..20]);

    const age = std.mem.readInt(u32, data[20..24], .little);
    const tail = data[24..];
    const nul = std.mem.indexOfScalar(u8, tail, 0) orelse tail.len;

    return CodeViewPdb70 {
        guid: guid,
        age: age,
        pdb_path: tail[0..nul],
    };
}

/// A mapped section/segment in a Windows PE/COFF image.
pub const WinSegment = struct {
    section: PeSectionHeader,

    pub static fn fromSection(section: PeSectionHeader): WinSegment {
        return WinSegment { section: section };
    }

    pub fn name(): []const u8 {
        return _.section.nameSlice();
    }

    pub fn isCode(): bool {
        return (_.section.characteristics & IMAGE_SCN_CNT_CODE) != 0 or
            (_.section.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
    }

    pub fn isLoad(): bool {
        return _.section.virtual_size > 0;
    }

    pub fn statedVirtualMemoryAddress(): Svma {
        return Svma.from(@intCast(_.section.virtual_address));
    }

    pub fn len(): usize {
        return @intCast(_.section.virtual_size);
    }

    pub fn actualVirtualMemoryAddress(shlib: *const WinSharedLibrary): Avma {
        return _.statedVirtualMemoryAddress().addBias(shlib.virtualMemoryBias());
    }

    pub fn containsSvma(address: Svma): bool {
        const start = _.statedVirtualMemoryAddress().value;
        const end = start +% _.len();
        return start <= address.value and address.value < end;
    }

    pub fn containsAvma(shlib: *const WinSharedLibrary, address: Avma): bool {
        const start = _.actualVirtualMemoryAddress(shlib).value;
        const end = start +% _.len();
        return start <= address.value and address.value < end;
    }
};

/// Iterator over Windows PE segments.
pub const WinSegmentIter = struct {
    sections: []const PeSectionHeader,
    index: usize,

    pub fn next(*_): WinSegment? {
        if (_.index >= _.sections.len) return null;
        const seg = WinSegment.fromSection(_.sections[_.index]);
        _.index += 1;
        return seg;
    }
};

/// Parsed PE/COFF header summary.
pub const ParsedPeImage = struct {
    timestamp: u32,
    size_of_image: u32,
    image_base: u64,
    sections: [32]PeSectionHeader,
    section_count: usize,

    pub fn sectionSlice(): []const PeSectionHeader {
        return _.sections[0.._.section_count];
    }
};

/// Parses DOS header, NT header (PE32 or PE32+), and section headers from raw PE bytes.
pub fn parsePeHeaders(bytes: []const u8): !ParsedPeImage {
    if (bytes.len < 64) return error.InvalidPe;
    const dos_magic = std.mem.readInt(u16, bytes[0..2], .little);
    if (dos_magic != IMAGE_DOS_SIGNATURE) return error.InvalidPe;

    const e_lfanew: usize = @intCast(std.mem.readInt(u32, bytes[60..64], .little));
    if (e_lfanew + 24 > bytes.len) return error.InvalidPe;

    const nt_sig = std.mem.readInt(u32, bytes[e_lfanew .. e_lfanew + 4][0..4], .little);
    if (nt_sig != IMAGE_NT_SIGNATURE) return error.InvalidPe;

    const coff_off = e_lfanew + 4;
    const num_sections = std.mem.readInt(u16, bytes[coff_off + 2 .. coff_off + 4][0..2], .little);
    const timestamp = std.mem.readInt(u32, bytes[coff_off + 4 .. coff_off + 8][0..4], .little);
    const opt_size = std.mem.readInt(u16, bytes[coff_off + 16 .. coff_off + 18][0..2], .little);

    const opt_off = coff_off + 20;
    if (opt_off + opt_size > bytes.len or opt_size < 60) return error.InvalidPe;

    const opt_magic = std.mem.readInt(u16, bytes[opt_off .. opt_off + 2][0..2], .little);
    const image_base: u64 = if (opt_magic == 0x20b)
        std.mem.readInt(u64, bytes[opt_off + 24 .. opt_off + 32][0..8], .little)
    else
        @intCast(std.mem.readInt(u32, bytes[opt_off + 28 .. opt_off + 32][0..4], .little));
    const size_of_image = std.mem.readInt(u32, bytes[opt_off + 56 .. opt_off + 60][0..4], .little);

    let result = ParsedPeImage {
        timestamp: timestamp,
        size_of_image: size_of_image,
        image_base: image_base,
        sections: undefined,
        section_count: 0,
    };

    let sec_off = opt_off + opt_size;
    let i: u16 = 0;
    while (i < num_sections and result.section_count < result.sections.len and sec_off + 40 <= bytes.len) {
        let name_bytes: [8]u8 = undefined;
        @memcpy(&name_bytes, bytes[sec_off .. sec_off + 8]);
        result.sections[result.section_count] = PeSectionHeader {
            name_bytes: name_bytes,
            virtual_size: std.mem.readInt(u32, bytes[sec_off + 8 .. sec_off + 12][0..4], .little),
            virtual_address: std.mem.readInt(u32, bytes[sec_off + 12 .. sec_off + 16][0..4], .little),
            size_of_raw_data: std.mem.readInt(u32, bytes[sec_off + 16 .. sec_off + 20][0..4], .little),
            pointer_to_raw_data: std.mem.readInt(u32, bytes[sec_off + 20 .. sec_off + 24][0..4], .little),
            characteristics: std.mem.readInt(u32, bytes[sec_off + 36 .. sec_off + 40][0..4], .little),
        };
        result.section_count += 1;
        sec_off += 40;
        i += 1;
    }

    return result;
}

/// A shared library (EXE or DLL) on Windows.
pub const WinSharedLibrary = struct {
    lib_name: []const u8,
    base_addr: usize,
    timestamp: u32,
    size_of_image: u32,
    sections: []const PeSectionHeader,
    pdb: CodeViewPdb70?,

    pub static fn new(
        lib_name: []const u8,
        base_addr: usize,
        timestamp: u32,
        size_of_image: u32,
        sections: []const PeSectionHeader,
        pdb: CodeViewPdb70?,
    ): WinSharedLibrary {
        return WinSharedLibrary {
            lib_name: lib_name,
            base_addr: base_addr,
            timestamp: timestamp,
            size_of_image: size_of_image,
            sections: sections,
            pdb: pdb,
        };
    }

    pub fn name(): []const u8 { return _.lib_name; }

    pub fn debugName(): ([]const u8)? {
        if (p := _.pdb) return p.pdb_path;
        return null;
    }

    pub fn id(): SharedLibraryId? {
        return SharedLibraryId.peSignature(_.timestamp, _.size_of_image);
    }

    pub fn debugId(): SharedLibraryId? {
        if (p := _.pdb) {
            return SharedLibraryId.pdbSignature(p.guid, p.age);
        }
        return null;
    }

    pub fn segments(): WinSegmentIter {
        return WinSegmentIter { sections: _.sections, index: 0 };
    }

    pub fn virtualMemoryBias(): Bias {
        return Bias.from(_.base_addr);
    }

    pub fn actualLoadAddr(): Avma {
        return Avma.from(_.base_addr);
    }

    pub fn statedLoadAddr(): Svma {
        return Svma.from(0);
    }

    pub fn len(): usize {
        return @intCast(_.size_of_image);
    }

    pub fn avmaToSvma(address: Avma): Svma {
        return address.subBias(_.virtualMemoryBias());
    }
};
