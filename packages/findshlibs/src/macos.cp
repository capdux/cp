// macOS / iOS Mach-O shared library segment and LC_UUID parsing.
const std = @import("std");
import { Svma, Avma, Bias, IterationControl, SharedLibraryId } from "./types.cp";

// Mach-O magic numbers and load command constants.
pub const MH_MAGIC: u32 = 0xfeedface;
pub const MH_MAGIC_64: u32 = 0xfeedfacf;
pub const LC_SEGMENT: u32 = 0x1;
pub const LC_SEGMENT_64: u32 = 0x19;
pub const LC_UUID: u32 = 0x1b;

/// Parsed Mach-O 64-bit header (`mach_header_64`).
pub const MachHeader64 = struct {
    magic: u32,
    cputype: i32,
    cpusubtype: i32,
    filetype: u32,
    ncmds: u32,
    sizeofcmds: u32,
    flags: u32,
    reserved: u32,
};

/// Parsed Mach-O 64-bit segment command (`segment_command_64`).
pub const SegmentCommand64 = struct {
    segname: [16]u8,
    vmaddr: u64,
    vmsize: u64,
    fileoff: u64,
    filesize: u64,
    maxprot: i32,
    initprot: i32,
    nsects: u32,
    flags: u32,

    pub fn nameSlice(): []const u8 {
        const nul = std.mem.indexOfScalar(u8, &_.segname, 0) orelse 16;
        return _.segname[0..nul];
    }
};

/// A mapped segment in a Mach-O shared library.
pub const MacSegment = struct {
    cmd: SegmentCommand64,

    pub static fn fromCommand(cmd: SegmentCommand64): MacSegment {
        return MacSegment { cmd: cmd };
    }

    pub fn name(): []const u8 {
        return _.cmd.nameSlice();
    }

    pub fn isCode(): bool {
        return std.mem.eql(u8, _.name(), "__TEXT");
    }

    pub fn isLoad(): bool {
        return !std.mem.eql(u8, _.name(), "__PAGEZERO");
    }

    pub fn statedVirtualMemoryAddress(): Svma {
        return Svma.from(@intCast(_.cmd.vmaddr));
    }

    pub fn len(): usize {
        return @intCast(_.cmd.vmsize);
    }

    pub fn actualVirtualMemoryAddress(shlib: *const MacSharedLibrary): Avma {
        return _.statedVirtualMemoryAddress().addBias(shlib.virtualMemoryBias());
    }

    pub fn containsSvma(address: Svma): bool {
        const start = _.statedVirtualMemoryAddress().value;
        const end = start +% _.len();
        return start <= address.value and address.value < end;
    }

    pub fn containsAvma(shlib: *const MacSharedLibrary, address: Avma): bool {
        const start = _.actualVirtualMemoryAddress(shlib).value;
        const end = start +% _.len();
        return start <= address.value and address.value < end;
    }
};

/// Iterator over Mach-O segments.
pub const MacSegmentIter = struct {
    commands: []const SegmentCommand64,
    index: usize,

    pub fn next(*_): MacSegment? {
        if (_.index >= _.commands.len) return null;
        const seg = MacSegment.fromCommand(_.commands[_.index]);
        _.index += 1;
        return seg;
    }
};

/// Result of parsing a Mach-O 64-bit header and load commands from raw bytes.
pub const ParsedMachO = struct {
    header: MachHeader64,
    segments: [32]SegmentCommand64,
    segment_count: usize,
    uuid: ([16]u8)?,

    pub fn segmentSlice(): []const SegmentCommand64 {
        return _.segments[0.._.segment_count];
    }
};

/// Parses a little-endian Mach-O 64-bit image header, `LC_SEGMENT_64` commands, and `LC_UUID`.
pub fn parseMachO64(bytes: []const u8): !ParsedMachO {
    if (bytes.len < 32) return error.InvalidMachO;
    const magic = std.mem.readInt(u32, bytes[0..4], .little);
    if (magic != MH_MAGIC_64) return error.InvalidMachO;

    const header = MachHeader64 {
        magic: magic,
        cputype: std.mem.readInt(i32, bytes[4..8], .little),
        cpusubtype: std.mem.readInt(i32, bytes[8..12], .little),
        filetype: std.mem.readInt(u32, bytes[12..16], .little),
        ncmds: std.mem.readInt(u32, bytes[16..20], .little),
        sizeofcmds: std.mem.readInt(u32, bytes[20..24], .little),
        flags: std.mem.readInt(u32, bytes[24..28], .little),
        reserved: std.mem.readInt(u32, bytes[28..32], .little),
    };

    let result = ParsedMachO {
        header: header,
        segments: undefined,
        segment_count: 0,
        uuid: null,
    };

    let offset: usize = 32;
    let cmd_idx: u32 = 0;
    while (cmd_idx < header.ncmds and offset + 8 <= bytes.len) {
        const cmd = std.mem.readInt(u32, bytes[offset .. offset + 4][0..4], .little);
        const cmdsize = std.mem.readInt(u32, bytes[offset + 4 .. offset + 8][0..4], .little);
        if (cmdsize < 8 or offset + cmdsize > bytes.len) break;

        if (cmd == LC_SEGMENT_64 and cmdsize >= 72 and result.segment_count < result.segments.len) {
            let segname: [16]u8 = undefined;
            @memcpy(&segname, bytes[offset + 8 .. offset + 24]);
            result.segments[result.segment_count] = SegmentCommand64 {
                segname: segname,
                vmaddr: std.mem.readInt(u64, bytes[offset + 24 .. offset + 32][0..8], .little),
                vmsize: std.mem.readInt(u64, bytes[offset + 32 .. offset + 40][0..8], .little),
                fileoff: std.mem.readInt(u64, bytes[offset + 40 .. offset + 48][0..8], .little),
                filesize: std.mem.readInt(u64, bytes[offset + 48 .. offset + 56][0..8], .little),
                maxprot: std.mem.readInt(i32, bytes[offset + 56 .. offset + 60][0..4], .little),
                initprot: std.mem.readInt(i32, bytes[offset + 60 .. offset + 64][0..4], .little),
                nsects: std.mem.readInt(u32, bytes[offset + 64 .. offset + 68][0..4], .little),
                flags: std.mem.readInt(u32, bytes[offset + 68 .. offset + 72][0..4], .little),
            };
            result.segment_count += 1;
        } else if (cmd == LC_UUID and cmdsize >= 24) {
            let u: [16]u8 = undefined;
            @memcpy(&u, bytes[offset + 8 .. offset + 24]);
            result.uuid = u;
        }

        offset += cmdsize;
        cmd_idx += 1;
    }

    return result;
}

/// A shared library on macOS / iOS.
pub const MacSharedLibrary = struct {
    lib_name: []const u8,
    slide: usize,
    commands: []const SegmentCommand64,
    uuid_val: ([16]u8)?,

    pub static fn new(
        lib_name: []const u8,
        slide: usize,
        commands: []const SegmentCommand64,
        uuid_val: ([16]u8)?,
    ): MacSharedLibrary {
        return MacSharedLibrary {
            lib_name: lib_name,
            slide: slide,
            commands: commands,
            uuid_val: uuid_val,
        };
    }

    pub fn name(): []const u8 { return _.lib_name; }
    pub fn debugName(): ([]const u8)? { return null; }

    pub fn id(): SharedLibraryId? {
        if (u := _.uuid_val) {
            return SharedLibraryId.uuid(u);
        }
        return null;
    }

    pub fn debugId(): SharedLibraryId? { return _.id(); }

    pub fn segments(): MacSegmentIter {
        return MacSegmentIter { commands: _.commands, index: 0 };
    }

    pub fn virtualMemoryBias(): Bias {
        return Bias.from(_.slide);
    }

    pub fn actualLoadAddr(): Avma {
        let it = _.segments();
        while (seg := it.next()) {
            if (seg.isLoad()) return seg.actualVirtualMemoryAddress(&_);
        }
        return Avma.from(std.math.maxInt(usize));
    }

    pub fn statedLoadAddr(): Svma {
        let it = _.segments();
        while (seg := it.next()) {
            if (seg.isLoad()) return seg.statedVirtualMemoryAddress();
        }
        return Svma.from(std.math.maxInt(usize));
    }

    pub fn len(): usize {
        let max_end: usize = 0;
        let found = false;
        let it = _.segments();
        while (seg := it.next()) {
            if (seg.isLoad()) {
                const seg_end = seg.actualVirtualMemoryAddress(&_).value +% seg.len();
                if (!found or seg_end > max_end) {
                    max_end = seg_end;
                    found = true;
                }
            }
        }
        if (!found) return 0;
        return max_end -% _.actualLoadAddr().value;
    }

    pub fn avmaToSvma(address: Avma): Svma {
        return address.subBias(_.virtualMemoryBias());
    }
};
