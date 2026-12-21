// /proc/<pid>/{maps,smaps,smaps_rollup,pagemap,limits,clear_refs,ns,fdinfo} parsers.
// Mirrors crates.io/procfs-core/src/process/{mod.rs,limit.rs,pagemap.rs,smaps_rollup.rs,clear_refs.rs,namespaces.rs}.

const std = @import("std");
import { startsWith } from "cap:ascii";
import {
    LineIter,
    SplitWhitespace,
    trimAscii,
    splitOnce,
    parseU64,
    parseI64,
    parseU32,
    parseI32,
    parseHexU64,
    parseHexU32,
} from "./error.cp";

// ============================================================================
// Memory Map Permissions & Path (/proc/<pid>/maps, smaps, smaps_rollup)
// ============================================================================

/// VMA permissions bitflags (`rwxp`/`rwxs`).
pub struct MMPermissions {
    bits: u8,

    pub const READ: u8 = 0x01;
    pub const WRITE: u8 = 0x02;
    pub const EXECUTE: u8 = 0x04;
    pub const SHARED: u8 = 0x08;
    pub const PRIVATE: u8 = 0x10;

    pub static fn parse(s: []const u8): !MMPermissions {
        if (s.len < 4) {
            return error.InvalidPermissions;
        }
        let b: u8 = 0;
        if (s[0] == 'r') { b |= MMPermissions.READ; }
        if (s[1] == 'w') { b |= MMPermissions.WRITE; }
        if (s[2] == 'x') { b |= MMPermissions.EXECUTE; }
        if (s[3] == 's') { b |= MMPermissions.SHARED; }
        if (s[3] == 'p') { b |= MMPermissions.PRIVATE; }
        return MMPermissions { bits: b };
    }

    pub fn contains(flag: u8): bool {
        return (_.bits & flag) == flag;
    }

    pub fn formatStr(buf: *[4]u8): []const u8 {
        buf[0] = if (_.contains(MMPermissions.READ)) 'r' else '-';
        buf[1] = if (_.contains(MMPermissions.WRITE)) 'w' else '-';
        buf[2] = if (_.contains(MMPermissions.EXECUTE)) 'x' else '-';
        buf[3] = if (_.contains(MMPermissions.SHARED)) 's' else if (_.contains(MMPermissions.PRIVATE)) 'p' else '-';
        return buf[0..4];
    }
}

/// Classification of the pathname column of `/proc/<pid>/maps`.
pub enum MMapPathKind: u8 {
    path,
    heap,
    stack,
    tstack,
    vdso,
    vvar,
    vsyscall,
    rollup,
    anonymous,
    other,
}

pub struct MMapPath {
    kind: MMapPathKind,
    text: []u8,
    tid: i32,

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !MMapPath {
        const s = trimAscii(raw);
        if (s.len == 0) {
            return MMapPath { kind: MMapPathKind.anonymous, text: &.{} , tid: 0 };
        }
        if (std.mem.eql(u8, s, "[heap]")) {
            return MMapPath { kind: MMapPathKind.heap, text: &.{}, tid: 0 };
        }
        if (std.mem.eql(u8, s, "[stack]")) {
            return MMapPath { kind: MMapPathKind.stack, text: &.{}, tid: 0 };
        }
        if (std.mem.eql(u8, s, "[vdso]")) {
            return MMapPath { kind: MMapPathKind.vdso, text: &.{}, tid: 0 };
        }
        if (std.mem.eql(u8, s, "[vvar]")) {
            return MMapPath { kind: MMapPathKind.vvar, text: &.{}, tid: 0 };
        }
        if (std.mem.eql(u8, s, "[vsyscall]")) {
            return MMapPath { kind: MMapPathKind.vsyscall, text: &.{}, tid: 0 };
        }
        if (std.mem.eql(u8, s, "[rollup]")) {
            return MMapPath { kind: MMapPathKind.rollup, text: &.{}, tid: 0 };
        }
        if (startsWith(s, "[stack:") and s[s.len - 1] == ']') {
            const tid_val = parseI32(s[7..s.len - 1]) catch 0;
            return MMapPath { kind: MMapPathKind.tstack, text: &.{}, tid: tid_val };
        }
        if (s[0] == '[' and s[s.len - 1] == ']') {
            return MMapPath {
                kind: MMapPathKind.other,
                text: try unsafe { alloc.dupe(u8, s[1..s.len - 1]) },
                tid: 0,
            };
        }
        return MMapPath {
            kind: MMapPathKind.path,
            text: try unsafe { alloc.dupe(u8, s) },
            tid: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) {
            unsafe { alloc.free(_.text); }
            _.text = &.{};
        }
    }
}

/// Optional smaps metrics attached to a `MemoryMap` when parsing `/proc/<pid>/smaps`.
pub struct SmapsStats {
    size_kb: u64,
    rss_kb: u64,
    pss_kb: u64,
    shared_clean_kb: u64,
    shared_dirty_kb: u64,
    private_clean_kb: u64,
    private_dirty_kb: u64,
    referenced_kb: u64,
    anonymous_kb: u64,
    swap_kb: u64,
    swap_pss_kb: u64,
    locked_kb: u64,

    pub static fn zeroed(): SmapsStats {
        return SmapsStats {
            size_kb: 0, rss_kb: 0, pss_kb: 0,
            shared_clean_kb: 0, shared_dirty_kb: 0,
            private_clean_kb: 0, private_dirty_kb: 0,
            referenced_kb: 0, anonymous_kb: 0,
            swap_kb: 0, swap_pss_kb: 0, locked_kb: 0,
        };
    }

    pub fn applyKeyVal(*_, key: []const u8, val_str: []const u8) {
        let sp = SplitWhitespace.init(val_str);
        const num_s = sp.next() orelse return;
        const v = parseU64(num_s) catch return;
        if (std.mem.eql(u8, key, "Size")) { _.size_kb = v; }
        else if (std.mem.eql(u8, key, "Rss")) { _.rss_kb = v; }
        else if (std.mem.eql(u8, key, "Pss")) { _.pss_kb = v; }
        else if (std.mem.eql(u8, key, "Shared_Clean")) { _.shared_clean_kb = v; }
        else if (std.mem.eql(u8, key, "Shared_Dirty")) { _.shared_dirty_kb = v; }
        else if (std.mem.eql(u8, key, "Private_Clean")) { _.private_clean_kb = v; }
        else if (std.mem.eql(u8, key, "Private_Dirty")) { _.private_dirty_kb = v; }
        else if (std.mem.eql(u8, key, "Referenced")) { _.referenced_kb = v; }
        else if (std.mem.eql(u8, key, "Anonymous")) { _.anonymous_kb = v; }
        else if (std.mem.eql(u8, key, "Swap")) { _.swap_kb = v; }
        else if (std.mem.eql(u8, key, "SwapPss")) { _.swap_pss_kb = v; }
        else if (std.mem.eql(u8, key, "Locked")) { _.locked_kb = v; }
    }
}

/// A single virtual memory mapping from `/proc/<pid>/maps` or `/proc/<pid>/smaps`.
pub struct MemoryMap {
    start_address: u64,
    end_address: u64,
    perms: MMPermissions,
    offset: u64,
    dev_major: u32,
    dev_minor: u32,
    inode: u64,
    pathname: MMapPath,
    smaps: SmapsStats,

    pub static fn parseHeaderLine(alloc: std.mem.Allocator, line: []const u8): !MemoryMap {
        let sp = SplitWhitespace.init(line);
        const addr_s = sp.next() orelse return error.Incomplete;
        const perm_s = sp.next() orelse return error.Incomplete;
        const off_s = sp.next() orelse return error.Incomplete;
        const dev_s = sp.next() orelse return error.Incomplete;
        const ino_s = sp.next() orelse return error.Incomplete;
        const path_rest = sp.restTrimmed();

        const addr_pair = splitOnce(addr_s, '-') orelse return error.Incomplete;
        const dev_pair = splitOnce(dev_s, ':') orelse return error.Incomplete;

        return MemoryMap {
            start_address: try parseHexU64(addr_pair.left),
            end_address: try parseHexU64(addr_pair.right),
            perms: try MMPermissions.parse(perm_s),
            offset: try parseHexU64(off_s),
            dev_major: try parseHexU32(dev_pair.left),
            dev_minor: try parseHexU32(dev_pair.right),
            inode: try parseU64(ino_s),
            pathname: try MMapPath.parse(alloc, path_rest),
            smaps: SmapsStats.zeroed(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pathname.deinit(alloc);
    }

    pub fn sizeBytes(): u64 {
        if (_.end_address >= _.start_address) {
            return _.end_address - _.start_address;
        }
        return 0;
    }
}

/// Collection of VMAs parsed from `/proc/<pid>/maps` or `/proc/<pid>/smaps`.
pub struct MemoryMaps {
    maps: std.ArrayListUnmanaged(MemoryMap),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !MemoryMaps {
        let out = MemoryMaps { maps: std.ArrayListUnmanaged(MemoryMap).empty };
        errdefer out.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            // Check if this is a smaps key:value line (contains ':' before any '-')
            if (isSmapsDetailLine(trimmed)) {
                if (out.maps.items.len > 0) {
                    if (pair := splitOnce(trimmed, ':')) {
                        const last_idx = out.maps.items.len - 1;
                        out.maps.items[last_idx].smaps.applyKeyVal(trimAscii(pair.left), trimAscii(pair.right));
                    }
                }
                continue;
            }
            try out.maps.append(alloc, try MemoryMap.parseHeaderLine(alloc, trimmed));
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*m of _.maps.items) { m.deinit(alloc); }
        _.maps.deinit(alloc);
    }

    pub fn len(): usize { return _.maps.items.len; }
}

fn isSmapsDetailLine(line: []const u8): bool {
    let i: usize = 0;
    while (i < line.len) {
        if (line[i] == ':') { return true; }
        if (line[i] == '-' or line[i] == ' ') { return false; }
        i += 1;
    }
    return false;
}

/// Aggregated `/proc/<pid>/smaps_rollup` summary.
pub struct SmapsRollup {
    maps: MemoryMaps,

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !SmapsRollup {
        return SmapsRollup { maps: try MemoryMaps.parse(alloc, data) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.maps.deinit(alloc);
    }

    pub fn stats(): SmapsStats? {
        if (_.maps.maps.items.len == 0) { return null; }
        return _.maps.maps.items[0].smaps;
    }
}

// ============================================================================
// Pagemap (/proc/<pid>/pagemap 64-bit entry decoder)
// ============================================================================

/// Decoded 64-bit `/proc/<pid>/pagemap` entry (MemoryPage or SwapPage).
pub struct PageInfo {
    raw: u64,

    pub const BIT_SOFT_DIRTY: u64 = 1 << 55;
    pub const BIT_MMAP_EXCLUSIVE: u64 = 1 << 56;
    pub const BIT_UFFD_WP: u64 = 1 << 57;
    pub const BIT_FILE_OR_SHARED_ANON: u64 = 1 << 61;
    pub const BIT_SWAPPED: u64 = 1 << 62;
    pub const BIT_PRESENT: u64 = 1 << 63;

    pub static fn fromU64(raw: u64): PageInfo {
        return PageInfo { raw: raw };
    }

    pub static fn fromLeBytes(bytes: [8]u8): PageInfo {
        return PageInfo { raw: std.mem.readInt(u64, &bytes, .little) };
    }

    pub fn isPresent(): bool { return (_.raw & PageInfo.BIT_PRESENT) != 0; }
    pub fn isSwapped(): bool { return (_.raw & PageInfo.BIT_SWAPPED) != 0; }
    pub fn isSoftDirty(): bool { return (_.raw & PageInfo.BIT_SOFT_DIRTY) != 0; }
    pub fn isMmapExclusive(): bool { return (_.raw & PageInfo.BIT_MMAP_EXCLUSIVE) != 0; }
    pub fn isFileOrSharedAnon(): bool { return (_.raw & PageInfo.BIT_FILE_OR_SHARED_ANON) != 0; }

    /// Page frame number (bits 0..54) when present in RAM.
    pub fn pageFrameNumber(): u64 {
        return _.raw & 0x007f_ffff_ffff_ffff;
    }

    /// Swap type (bits 0..4) when swapped.
    pub fn swapType(): u8 {
        return @intCast(_.raw & 0x1f);
    }

    /// Swap offset (bits 5..54) when swapped.
    pub fn swapOffset(): u64 {
        return (_.raw >> 5) & 0x0003_ffff_ffff_ffff;
    }
}

// ============================================================================
// Resource Limits (/proc/<pid>/limits)
// ============================================================================

pub enum LimitValueKind: u8 {
    unlimited,
    value,
}

pub struct LimitValue {
    kind: LimitValueKind,
    val: u64,

    pub static fn parse(s: []const u8): !LimitValue {
        const t = trimAscii(s);
        if (std.mem.eql(u8, t, "unlimited")) {
            return LimitValue { kind: LimitValueKind.unlimited, val: 0 };
        }
        return LimitValue { kind: LimitValueKind.value, val: try parseU64(t) };
    }

    pub fn isUnlimited(): bool { return _.kind == LimitValueKind.unlimited; }
}

pub struct Limit {
    soft_limit: LimitValue,
    hard_limit: LimitValue,

    pub static fn unlimited(): Limit {
        const u = LimitValue { kind: LimitValueKind.unlimited, val: 0 };
        return Limit { soft_limit: u, hard_limit: u };
    }
}

/// Complete `/proc/<pid>/limits` table (all 16 POSIX/Linux RLIMIT_* entries).
pub struct Limits {
    max_cpu_time: Limit,
    max_file_size: Limit,
    max_data_size: Limit,
    max_stack_size: Limit,
    max_core_file_size: Limit,
    max_resident_set: Limit,
    max_processes: Limit,
    max_open_files: Limit,
    max_locked_memory: Limit,
    max_address_space: Limit,
    max_file_locks: Limit,
    max_pending_signals: Limit,
    max_msgqueue_size: Limit,
    max_nice_priority: Limit,
    max_realtime_priority: Limit,
    max_realtime_timeout: Limit,

    pub static fn parse(data: []const u8): !Limits {
        let lim = Limits {
            max_cpu_time: Limit.unlimited(),
            max_file_size: Limit.unlimited(),
            max_data_size: Limit.unlimited(),
            max_stack_size: Limit.unlimited(),
            max_core_file_size: Limit.unlimited(),
            max_resident_set: Limit.unlimited(),
            max_processes: Limit.unlimited(),
            max_open_files: Limit.unlimited(),
            max_locked_memory: Limit.unlimited(),
            max_address_space: Limit.unlimited(),
            max_file_locks: Limit.unlimited(),
            max_pending_signals: Limit.unlimited(),
            max_msgqueue_size: Limit.unlimited(),
            max_nice_priority: Limit.unlimited(),
            max_realtime_priority: Limit.unlimited(),
            max_realtime_timeout: Limit.unlimited(),
        };

        let lines = LineIter.init(data);
        * = lines.next(); // skip header "Limit   Soft Limit   Hard Limit   Units"
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            const parsed = parseLimitLine(trimmed) catch continue;
            if (startsWith(trimmed, "Max cpu time")) { lim.max_cpu_time = parsed; }
            else if (startsWith(trimmed, "Max file size")) { lim.max_file_size = parsed; }
            else if (startsWith(trimmed, "Max data size")) { lim.max_data_size = parsed; }
            else if (startsWith(trimmed, "Max stack size")) { lim.max_stack_size = parsed; }
            else if (startsWith(trimmed, "Max core file size")) { lim.max_core_file_size = parsed; }
            else if (startsWith(trimmed, "Max resident set")) { lim.max_resident_set = parsed; }
            else if (startsWith(trimmed, "Max processes")) { lim.max_processes = parsed; }
            else if (startsWith(trimmed, "Max open files")) { lim.max_open_files = parsed; }
            else if (startsWith(trimmed, "Max locked memory")) { lim.max_locked_memory = parsed; }
            else if (startsWith(trimmed, "Max address space")) { lim.max_address_space = parsed; }
            else if (startsWith(trimmed, "Max file locks")) { lim.max_file_locks = parsed; }
            else if (startsWith(trimmed, "Max pending signals")) { lim.max_pending_signals = parsed; }
            else if (startsWith(trimmed, "Max msgqueue size")) { lim.max_msgqueue_size = parsed; }
            else if (startsWith(trimmed, "Max nice priority")) { lim.max_nice_priority = parsed; }
            else if (startsWith(trimmed, "Max realtime priority")) { lim.max_realtime_priority = parsed; }
            else if (startsWith(trimmed, "Max realtime timeout")) { lim.max_realtime_timeout = parsed; }
        }
        return lim;
    }
}

fn parseLimitLine(line: []const u8): !Limit {
    // Columns are separated by 2+ spaces: "<Name>   <Soft>   <Hard>   [Units]"
    let cols: [4][]const u8 = ["", "", "", ""];
    let col_idx: usize = 0;
    let i: usize = 0;
    while (i < line.len and col_idx < 4) {
        while (i < line.len and line[i] == ' ') { i += 1; }
        if (i >= line.len) { break; }
        const start = i;
        while (i < line.len) {
            if (line[i] == ' ' and i + 1 < line.len and line[i + 1] == ' ') {
                break;
            }
            i += 1;
        }
        cols[col_idx] = trimAscii(line[start..i]);
        col_idx += 1;
    }
    if (col_idx < 3) {
        return error.Incomplete;
    }
    return Limit {
        soft_limit: try LimitValue.parse(cols[1]),
        hard_limit: try LimitValue.parse(cols[2]),
    };
}

// ============================================================================
// ClearRefs, Namespaces, FDTarget, Autogroup
// ============================================================================

/// Value written to `/proc/<pid>/clear_refs`.
pub enum ClearRefs: u8 {
    all = 1,
    anonymous = 2,
    file_mapped = 3,
    soft_dirty = 4,
    peak_rss = 5,

    pub fn asStr(): []const u8 {
        return switch (_) {
            ClearRefs.all => "1",
            ClearRefs.anonymous => "2",
            ClearRefs.file_mapped => "3",
            ClearRefs.soft_dirty => "4",
            ClearRefs.peak_rss => "5",
        };
    }
}

/// Namespace symlink target (`net:[4026531992]`) from `/proc/<pid>/ns/*`.
pub struct Namespace {
    ns_type: []u8,
    identifier: u64,

    pub static fn parseSymlink(alloc: std.mem.Allocator, target: []const u8): !Namespace {
        const colon = splitOnce(trimAscii(target), ':') orelse return error.InvalidNamespace;
        const bracket = colon.right;
        if (bracket.len < 3 or bracket[0] != '[' or bracket[bracket.len - 1] != ']') {
            return error.InvalidNamespace;
        }
        const id = try parseU64(bracket[1..bracket.len - 1]);
        return Namespace {
            ns_type: try unsafe { alloc.dupe(u8, colon.left) },
            identifier: id,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ns_type.len > 0) { unsafe { alloc.free(_.ns_type); } _.ns_type = &.{}; }
    }
}

/// File descriptor target classification from `/proc/<pid>/fd/<n>` symlink text.
pub enum FDTargetKind: u8 {
    path,
    socket,
    net,
    pipe,
    anon_inode,
    memfd,
    other,
}

pub struct FDTarget {
    kind: FDTargetKind,
    inode: u64,
    text: []u8,

    pub static fn parse(alloc: std.mem.Allocator, target: []const u8): !FDTarget {
        const s = trimAscii(target);
        if (startsWith(s, "socket:[") and s[s.len - 1] == ']') {
            return FDTarget { kind: FDTargetKind.socket, inode: try parseU64(s[8..s.len - 1]), text: &.{} };
        }
        if (startsWith(s, "pipe:[") and s[s.len - 1] == ']') {
            return FDTarget { kind: FDTargetKind.pipe, inode: try parseU64(s[6..s.len - 1]), text: &.{} };
        }
        if (startsWith(s, "net:[") and s[s.len - 1] == ']') {
            return FDTarget { kind: FDTargetKind.net, inode: try parseU64(s[5..s.len - 1]), text: &.{} };
        }
        if (startsWith(s, "anon_inode:[") and s[s.len - 1] == ']') {
            return FDTarget { kind: FDTargetKind.anon_inode, inode: 0, text: try unsafe { alloc.dupe(u8, s[12..s.len - 1]) } };
        }
        if (startsWith(s, "/memfd:")) {
            return FDTarget { kind: FDTargetKind.memfd, inode: 0, text: try unsafe { alloc.dupe(u8, s[7..]) } };
        }
        if (s.len > 0 and s[0] == '/') {
            return FDTarget { kind: FDTargetKind.path, inode: 0, text: try unsafe { alloc.dupe(u8, s) } };
        }
        return FDTarget { kind: FDTargetKind.other, inode: 0, text: try unsafe { alloc.dupe(u8, s) } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) { unsafe { alloc.free(_.text); } _.text = &.{}; }
    }
}

/// Autogroup entry from `/proc/<pid>/autogroup` (e.g. `/autogroup-12 nice 0`).
pub struct Autogroup {
    id: u64,
    nice: i32,

    pub static fn parse(data: []const u8): !Autogroup {
        let sp = SplitWhitespace.init(data);
        const grp = sp.next() orelse return error.Incomplete;
        * = sp.next() orelse return error.Incomplete; // "nice"
        const nice_s = sp.next() orelse return error.Incomplete;
        const dash = splitOnce(grp, '-') orelse return error.Incomplete;
        return Autogroup {
            id: try parseU64(dash.right),
            nice: try parseI32(nice_s),
        };
    }
}
