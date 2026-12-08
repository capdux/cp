// Linux ELF shared library enumeration, program header inspection, and PT_NOTE GNU build-id parsing.
const std = @import("std");
const builtin = @import("builtin");
import { Svma, Avma, Bias, IterationControl, SharedLibraryId } from "./types.cp";

// Standard ELF program header types (p_type).
pub const PT_NULL: u32 = 0;
pub const PT_LOAD: u32 = 1;
pub const PT_DYNAMIC: u32 = 2;
pub const PT_INTERP: u32 = 3;
pub const PT_NOTE: u32 = 4;
pub const PT_SHLIB: u32 = 5;
pub const PT_PHDR: u32 = 6;
pub const PT_TLS: u32 = 7;
pub const PT_GNU_EH_FRAME: u32 = 0x6474e550;
pub const PT_GNU_STACK: u32 = 0x6474e551;
pub const PT_GNU_RELRO: u32 = 0x6474e552;

// ELF program header flags (p_flags).
pub const PF_X: u32 = 0x1;
pub const PF_W: u32 = 0x2;
pub const PF_R: u32 = 0x4;

// GNU note type for build-id.
pub const NT_GNU_BUILD_ID: u32 = 3;

/// 64-bit ELF Program Header (`Elf64_Phdr`).
pub const Elf64Phdr = struct {
    p_type: u32,
    p_flags: u32,
    p_offset: u64,
    p_vaddr: u64,
    p_paddr: u64,
    p_filesz: u64,
    p_memsz: u64,
    p_align: u64,
};

/// ELF Note header (`Elf32_Nhdr`, used on both 32-bit and 64-bit Linux per readelf).
pub const ElfNhdr = struct {
    n_namesz: u32,
    n_descsz: u32,
    n_type: u32,
};

/// A parsed ELF `PT_NOTE` entry.
pub const ElfNote = struct {
    note_type: u32,
    name: []const u8,
    desc: []const u8,
};

/// Iterator over ELF notes in a `PT_NOTE` byte slice with 4-byte or 8-byte alignment.
pub const ElfNoteIter = struct {
    data: []const u8,
    offset: usize,
    alignment: usize,

    pub static fn init(data: []const u8, p_align: usize): ElfNoteIter {
        const align_val: usize = if (p_align < 4) 4 else p_align;
        return ElfNoteIter {
            data: data,
            offset: 0,
            alignment: align_val,
        };
    }

    static fn alignUp(val: usize, alignment: usize): usize? {
        if (alignment != 4 and alignment != 8) return null;
        const mask = alignment - 1;
        const sum = std.math.add(usize, val, mask) catch return null;
        return sum & ~mask;
    }

    pub fn next(*_): ElfNote? {
        if (_.alignment != 4 and _.alignment != 8) return null;
        if (_.offset + 12 > _.data.len) return null;

        const n_namesz = std.mem.readInt(u32, _.data[_.offset .. _.offset + 4][0..4], .little);
        const n_descsz = std.mem.readInt(u32, _.data[_.offset + 4 .. _.offset + 8][0..4], .little);
        const n_type = std.mem.readInt(u32, _.data[_.offset + 8 .. _.offset + 12][0..4], .little);
        _.offset += 12;

        const name_size: usize = @intCast(n_namesz);
        if (_.offset + name_size > _.data.len) return null;
        const name = _.data[_.offset .. _.offset + name_size];
        _.offset += name_size;

        _.offset = alignUp(_.offset, _.alignment) orelse return null;

        const desc_size: usize = @intCast(n_descsz);
        if (_.offset + desc_size > _.data.len) return null;
        const desc = _.data[_.offset .. _.offset + desc_size];
        _.offset += desc_size;

        _.offset = alignUp(_.offset, _.alignment) orelse _.data.len;

        return ElfNote {
            note_type: n_type,
            name: name,
            desc: desc,
        };
    }
};

/// Searches a `PT_NOTE` payload for `NT_GNU_BUILD_ID` with name `"GNU\0"`.
pub fn parseGnuBuildId(note_data: []const u8, p_align: usize): ([]const u8)? {
    let it = ElfNoteIter.init(note_data, p_align);
    while (note := it.next()) {
        if (note.note_type == NT_GNU_BUILD_ID and std.mem.eql(u8, note.name, "GNU\x00")) {
            return note.desc;
        }
    }
    return null;
}

/// A mapped segment in a Linux ELF shared library.
pub const LinuxSegment = struct {
    phdr: Elf64Phdr,

    pub static fn fromPhdr(phdr: Elf64Phdr): LinuxSegment {
        return LinuxSegment { phdr: phdr };
    }

    pub fn name(): []const u8 {
        return switch (_.phdr.p_type) {
            PT_NULL => "NULL",
            PT_LOAD => "LOAD",
            PT_DYNAMIC => "DYNAMIC",
            PT_INTERP => "INTERP",
            PT_NOTE => "NOTE",
            PT_SHLIB => "SHLIB",
            PT_PHDR => "PHDR",
            PT_TLS => "TLS",
            PT_GNU_EH_FRAME => "GNU_EH_FRAME",
            PT_GNU_STACK => "GNU_STACK",
            PT_GNU_RELRO => "GNU_RELRO",
            else => "(unknown segment type)",
        };
    }

    pub fn isCode(): bool {
        return _.phdr.p_type == PT_LOAD and (_.phdr.p_flags & PF_X) != 0;
    }

    pub fn isLoad(): bool {
        return _.phdr.p_type == PT_LOAD;
    }

    pub fn isNote(): bool {
        return _.phdr.p_type == PT_NOTE;
    }

    pub fn statedVirtualMemoryAddress(): Svma {
        return Svma.from(@intCast(_.phdr.p_vaddr));
    }

    pub fn len(): usize {
        return @intCast(_.phdr.p_memsz);
    }

    pub fn actualVirtualMemoryAddress(shlib: *const LinuxSharedLibrary): Avma {
        return _.statedVirtualMemoryAddress().addBias(shlib.virtualMemoryBias());
    }

    pub fn containsSvma(address: Svma): bool {
        const start = _.statedVirtualMemoryAddress().value;
        const end = start +% _.len();
        return start <= address.value and address.value < end;
    }

    pub fn containsAvma(shlib: *const LinuxSharedLibrary, address: Avma): bool {
        const start = _.actualVirtualMemoryAddress(shlib).value;
        const end = start +% _.len();
        return start <= address.value and address.value < end;
    }
};

/// Iterator over a Linux shared library's segments.
pub const LinuxSegmentIter = struct {
    headers: []const Elf64Phdr,
    index: usize,

    pub fn next(*_): LinuxSegment? {
        if (_.index >= _.headers.len) return null;
        const seg = LinuxSegment.fromPhdr(_.headers[_.index]);
        _.index += 1;
        return seg;
    }
};

/// A shared library mapped in a Linux process.
pub const LinuxSharedLibrary = struct {
    lib_name: []const u8,
    base_addr: usize,
    headers: []const Elf64Phdr,
    build_id: ([]const u8)?,

    pub static fn fromPhdrs(
        lib_name: []const u8,
        base_addr: usize,
        headers: []const Elf64Phdr,
        build_id: ([]const u8)?,
    ): LinuxSharedLibrary {
        return LinuxSharedLibrary {
            lib_name: lib_name,
            base_addr: base_addr,
            headers: headers,
            build_id: build_id,
        };
    }

    pub fn name(): []const u8 {
        return _.lib_name;
    }

    pub fn debugName(): ([]const u8)? {
        return null;
    }

    pub fn id(): SharedLibraryId? {
        if (bid := _.build_id) {
            return SharedLibraryId.gnuBuildId(bid);
        }
        return null;
    }

    pub fn debugId(): SharedLibraryId? {
        return _.id();
    }

    pub fn segments(): LinuxSegmentIter {
        return LinuxSegmentIter {
            headers: _.headers,
            index: 0,
        };
    }

    pub fn virtualMemoryBias(): Bias {
        return Bias.from(_.base_addr);
    }

    pub fn actualLoadAddr(): Avma {
        let it = _.segments();
        while (seg := it.next()) {
            if (seg.isLoad()) {
                return seg.actualVirtualMemoryAddress(&_);
            }
        }
        return Avma.from(std.math.maxInt(usize));
    }

    pub fn statedLoadAddr(): Svma {
        let it = _.segments();
        while (seg := it.next()) {
            if (seg.isLoad()) {
                return seg.statedVirtualMemoryAddress();
            }
        }
        return Svma.from(std.math.maxInt(usize));
    }

    pub fn len(): usize {
        let max_end: usize = 0;
        let found = false;
        let it = _.segments();
        while (seg := it.next()) {
            if (seg.isLoad()) {
                const seg_end = seg.actualVirtualMemoryAddress(&_) .value +% seg.len();
                if (!found or seg_end > max_end) {
                    max_end = seg_end;
                    found = true;
                }
            }
        }
        if (!found) return 0;
        const start = _.actualLoadAddr().value;
        return max_end -% start;
    }

    pub fn avmaToSvma(address: Avma): Svma {
        return address.subBias(_.virtualMemoryBias());
    }

    /// Enumerates all shared libraries loaded in the current Linux process by parsing
    /// `/proc/self/maps` and grouping mapped segments by backing image path.
    pub static fn each(
        comptime Context: type,
        ctx: *Context,
        callback: fn (*Context, *const LinuxSharedLibrary) IterationControl,
    ) {
        if (comptime builtin.os.tag != .linux) return;

        let maps_buf = readProcSelfMaps(std.heap.page_allocator) catch return;
        defer std.heap.page_allocator.free(maps_buf);

        iterateProcMaps(maps_buf, Context, ctx, callback);
    }
};

/// A single parsed line from `/proc/self/maps`.
pub const ProcMapEntry = struct {
    start: usize,
    end: usize,
    readable: bool,
    writable: bool,
    executable: bool,
    offset: u64,
    pathname: []const u8,
};

/// Parses a single line of `/proc/self/maps` format:
/// `7f000000-7f001000 r-xp 00000000 08:01 12345 /usr/lib/libc.so.6`
pub fn parseProcMapsLine(line: []const u8): ProcMapEntry? {
    const trimmed = std.mem.trim(u8, line, " \t\r\n");
    if (trimmed.len == 0) return null;

    let parts = std.mem.tokenizeAny(u8, trimmed, " \t");
    const addr_range = parts.next() orelse return null;
    const perms = parts.next() orelse return null;
    const offset_str = parts.next() orelse return null;
    * = parts.next() orelse return null; // dev
    * = parts.next() orelse return null; // inode

    const dash = std.mem.indexOfScalar(u8, addr_range, '-') orelse return null;
    const start = std.fmt.parseInt(usize, addr_range[0..dash], 16) catch return null;
    const end = std.fmt.parseInt(usize, addr_range[dash + 1 ..], 16) catch return null;
    if (end < start or perms.len < 3) return null;

    const offset = std.fmt.parseInt(u64, offset_str, 16) catch return null;
    const rest = std.mem.trimStart(u8, parts.rest(), " \t");

    return ProcMapEntry {
        start: start,
        end: end,
        readable: perms[0] == 'r',
        writable: perms[1] == 'w',
        executable: perms[2] == 'x',
        offset: offset,
        pathname: rest,
    };
}

/// Iterates parsed `/proc/self/maps` text, grouping contiguous mappings with the same
/// non-empty file path into `LinuxSharedLibrary` instances and invoking `callback`.
pub fn iterateProcMaps(
    maps_text: []const u8,
    comptime Context: type,
    ctx: *Context,
    callback: fn (*Context, *const LinuxSharedLibrary) IterationControl,
) {
    let lines = std.mem.splitScalar(u8, maps_text, '\n');
    let cur_name: []const u8 = "";
    let cur_base: usize = 0;
    let phdrs: [64]Elf64Phdr = undefined;
    let phdr_count: usize = 0;

    while (line := lines.next()) {
        const entry = parseProcMapsLine(line) orelse continue;
        if (entry.pathname.len == 0) continue;
        // Skip pseudo-mappings like [heap], [stack], [vvar] except [vdso]
        if (entry.pathname[0] == '[' and !std.mem.eql(u8, entry.pathname, "[vdso]")) continue;

        if (cur_name.len > 0 and !std.mem.eql(u8, cur_name, entry.pathname)) {
            const shlib = LinuxSharedLibrary.fromPhdrs(cur_name, cur_base, phdrs[0..phdr_count], null);
            if (callback(ctx, &shlib) == .Break) return;
            phdr_count = 0;
            cur_name = "";
        }

        if (cur_name.len == 0) {
            cur_name = entry.pathname;
            cur_base = entry.start;
            phdr_count = 0;
        }

        if (phdr_count < phdrs.len) {
            let flags: u32 = 0;
            if (entry.readable) flags |= PF_R;
            if (entry.writable) flags |= PF_W;
            if (entry.executable) flags |= PF_X;
            phdrs[phdr_count] = Elf64Phdr {
                p_type: PT_LOAD,
                p_flags: flags,
                p_offset: entry.offset,
                p_vaddr: @intCast(entry.start -% cur_base),
                p_paddr: @intCast(entry.start -% cur_base),
                p_filesz: @intCast(entry.end -% entry.start),
                p_memsz: @intCast(entry.end -% entry.start),
                p_align: 4096,
            };
            phdr_count += 1;
        }
    }

    if (cur_name.len > 0 and phdr_count > 0) {
        const shlib = LinuxSharedLibrary.fromPhdrs(cur_name, cur_base, phdrs[0..phdr_count], null);
        * = callback(ctx, &shlib);
    }
}

fn readProcSelfMaps(allocator: std.mem.Allocator): ![]u8 {
    if (comptime builtin.os.tag != .linux) return error.Unsupported;
    let flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
    flags.ACCMODE = .RDONLY;
    flags.CLOEXEC = true;
    const path: [:0]const u8 = "/proc/self/maps";
    const fd_rc = std.os.linux.openat(std.os.linux.AT.FDCWD, path.ptr, flags, 0);
    const fd_signed: isize = @bitCast(fd_rc);
    if (fd_signed < 0) return error.OpenFailed;
    const fd: i32 = @intCast(fd_signed);
    defer {
        * = std.os.linux.close(fd);
    }

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let chunk: [4096]u8 = undefined;
    while (true) {
        const n_rc = std.os.linux.read(fd, &chunk, chunk.len);
        const n_signed: isize = @bitCast(n_rc);
        if (n_signed <= 0) break;
        const n: usize = @intCast(n_signed);
        out.appendSlice(allocator, chunk[0..n])?;
    }
    return out.toOwnedSlice(allocator);
}
