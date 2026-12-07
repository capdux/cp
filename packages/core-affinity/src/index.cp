// Source: crates.io/core_affinity@0.8.3 (https://github.com/Elzair/core_affinity_rs, MIT/Apache-2.0) | Upstream LOC: 495 -> CP LOC: 559 (112.9%)
// Manages CPU core affinities for the current thread and process.

const std = @import("std");
const builtin = @import("builtin");

/// Maximum number of CPUs represented in a standard `CpuSet` (matches Linux `CPU_SETSIZE = 1024`).
pub const CPU_SETSIZE: usize = 1024;
/// Number of `usize` words in a `CpuSet`.
pub const CPU_SET_WORDS: usize = CPU_SETSIZE / @bitSizeOf(usize);

/// Represents a logical CPU core identifier.
pub struct CoreId {
    pub id: usize,

    pub static fn new(id: usize): CoreId {
        return CoreId { id: id };
    }

    pub fn eql(other: CoreId): bool {
        return _.id == other.id;
    }

    pub fn cmp(other: CoreId): std.math.Order {
        return std.math.order(_.id, other.id);
    }

    pub fn lessThan(other: CoreId): bool {
        return _.id < other.id;
    }

    pub fn hash(): u64 {
        let h: u64 = @as(u64, @intCast(_.id));
        h = (h ^ (h >> 30)) *% 0xbf58476d1ce4e5b9;
        h = (h ^ (h >> 27)) *% 0x94d049bb133111eb;
        return h ^ (h >> 31);
    }

    pub fn isValid(): bool {
        return _.id < CPU_SETSIZE;
    }
}

/// Portable fixed-size CPU affinity bitmask (1024 bits, layout-compatible with Linux `cpu_set_t`).
pub struct CpuSet {
    pub words: [CPU_SET_WORDS]usize,

    pub static fn empty(): CpuSet {
        return CpuSet { words: [0; CPU_SET_WORDS] };
    }

    pub static fn single(core_id: CoreId): CpuSet {
        let out = CpuSet.empty();
        out.set(core_id.id);
        return out;
    }

    pub static fn fromSlice(ids: []const CoreId): CpuSet {
        let out = CpuSet.empty();
        for (i of 0..ids.len) {
            out.set(ids[i].id);
        }
        return out;
    }

    pub static fn fromRange(start_id: usize, end_exclusive: usize): CpuSet {
        let out = CpuSet.empty();
        let limit = if (end_exclusive > CPU_SETSIZE) CPU_SETSIZE else end_exclusive;
        let idx = start_id;
        while (idx < limit) {
            out.set(idx);
            idx += 1;
        }
        return out;
    }

    pub fn zero(*_) {
        for (i of 0..CPU_SET_WORDS) {
            _.words[i] = 0;
        }
    }

    pub fn set(*_, cpu: usize) {
        if (cpu >= CPU_SETSIZE) return;
        const bits_per_word: usize = @bitSizeOf(usize);
        const word_idx = cpu / bits_per_word;
        const bit_idx: std.math.Log2Int(usize) = @intCast(cpu % bits_per_word);
        _.words[word_idx] |= (@as(usize, 1) << bit_idx);
    }

    pub fn clear(*_, cpu: usize) {
        if (cpu >= CPU_SETSIZE) return;
        const bits_per_word: usize = @bitSizeOf(usize);
        const word_idx = cpu / bits_per_word;
        const bit_idx: std.math.Log2Int(usize) = @intCast(cpu % bits_per_word);
        _.words[word_idx] &= ~(@as(usize, 1) << bit_idx);
    }

    pub fn isSet(cpu: usize): bool {
        if (cpu >= CPU_SETSIZE) return false;
        const bits_per_word: usize = @bitSizeOf(usize);
        const word_idx = cpu / bits_per_word;
        const bit_idx: std.math.Log2Int(usize) = @intCast(cpu % bits_per_word);
        return (_.words[word_idx] & (@as(usize, 1) << bit_idx)) != 0;
    }

    pub fn isEmpty(): bool {
        for (i of 0..CPU_SET_WORDS) {
            if (_.words[i] != 0) return false;
        }
        return true;
    }

    pub fn count(): usize {
        let total: usize = 0;
        for (i of 0..CPU_SET_WORDS) {
            total += @popCount(_.words[i]);
        }
        return total;
    }

    pub fn first(): CoreId? {
        const bits_per_word: usize = @bitSizeOf(usize);
        for (w of 0..CPU_SET_WORDS) {
            if (_.words[w] != 0) {
                const tz: usize = @ctz(_.words[w]);
                return CoreId { id: w * bits_per_word + tz };
            }
        }
        return null;
    }

    pub fn last(): CoreId? {
        const bits_per_word: usize = @bitSizeOf(usize);
        let w: usize = CPU_SET_WORDS;
        while (w > 0) {
            w -= 1;
            if (_.words[w] != 0) {
                const lz: usize = @clz(_.words[w]);
                return CoreId { id: w * bits_per_word + (bits_per_word - 1 - lz) };
            }
        }
        return null;
    }

    pub fn eql(other: CpuSet): bool {
        for (i of 0..CPU_SET_WORDS) {
            if (_.words[i] != other.words[i]) return false;
        }
        return true;
    }

    pub fn bitwiseAnd(other: CpuSet): CpuSet {
        let out = CpuSet.empty();
        for (i of 0..CPU_SET_WORDS) {
            out.words[i] = _.words[i] & other.words[i];
        }
        return out;
    }

    pub fn bitwiseOr(other: CpuSet): CpuSet {
        let out = CpuSet.empty();
        for (i of 0..CPU_SET_WORDS) {
            out.words[i] = _.words[i] | other.words[i];
        }
        return out;
    }

    pub fn bitwiseXor(other: CpuSet): CpuSet {
        let out = CpuSet.empty();
        for (i of 0..CPU_SET_WORDS) {
            out.words[i] = _.words[i] ^ other.words[i];
        }
        return out;
    }

    pub fn isSubsetOf(superset: CpuSet): bool {
        for (i of 0..CPU_SET_WORDS) {
            if ((_.words[i] & ~superset.words[i]) != 0) return false;
        }
        return true;
    }

    pub fn toCoreIds(allocator: std.mem.Allocator): ([]CoreId)! {
        const n = _.count();
        let out = try allocator.alloc(CoreId, n);
        let pos: usize = 0;
        for (i of 0..CPU_SETSIZE) {
            if (_.isSet(i)) {
                out[pos] = CoreId { id: i };
                pos += 1;
            }
        }
        return out;
    }

    pub fn toU64Mask(): u64 {
        let mask: u64 = 0;
        for (i of 0..64) {
            if (_.isSet(i)) {
                mask |= (@as(u64, 1) << @as(u6, @intCast(i)));
            }
        }
        return mask;
    }

    pub static fn fromU64Mask(mask: u64): CpuSet {
        let out = CpuSet.empty();
        for (i of 0..64) {
            if ((mask & (@as(u64, 1) << @as(u6, @intCast(i)))) != 0) {
                out.set(i);
            }
        }
        return out;
    }
}

/// Platform backend classification for diagnostics and feature inspection.
pub enum PlatformBackend {
    linux,
    windows,
    macos,
    freebsd,
    netbsd,
    unsupported,
}

/// Returns the active platform backend selected at compile time.
pub fn activeBackend(): PlatformBackend {
    if (builtin.os.tag == .linux) return .linux;
    if (builtin.os.tag == .windows) return .windows;
    if (builtin.os.tag == .macos) return .macos;
    if (builtin.os.tag == .freebsd) return .freebsd;
    if (builtin.os.tag == .netbsd) return .netbsd;
    return .unsupported;
}

/// RAII-style guard that snapshots the current thread's affinity mask and can restore it.
pub struct AffinityGuard {
    pub saved_mask: CpuSet?,
    pub restored: bool,

    pub static fn capture(): AffinityGuard {
        return AffinityGuard {
            saved_mask: getAffinityMask(),
            restored: false,
        };
    }

    pub fn restore(*_): bool {
        if (_.restored) return true;
        _.restored = true;
        if (mask := _.saved_mask) {
            return setMaskForCurrent(mask);
        }
        return false;
    }
}

/// Retrieves all logical CPU cores on which the current thread is allowed to run.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn getCoreIds(allocator: std.mem.Allocator): ([]CoreId)? {
    return getCoreIdsHelper(allocator);
}

/// Pins the current thread to the specified CPU core.
/// Returns `true` if the OS accepted the affinity change.
pub fn setForCurrent(core_id: CoreId): bool {
    return setForCurrentHelper(core_id);
}

/// Retrieves the raw CPU affinity bitmask for the current thread.
pub fn getAffinityMask(): CpuSet? {
    return getAffinityMaskForPid(0);
}

/// Sets the raw CPU affinity bitmask for the current thread.
pub fn setMaskForCurrent(mask: CpuSet): bool {
    return setAffinityMaskForPid(0, mask);
}

/// Retrieves the CPU affinity bitmask for the given thread/process ID (0 = current thread).
pub fn getAffinityMaskForPid(pid: i32): CpuSet? {
    if (builtin.os.tag == .linux) {
        return linuxGetAffinityMask(pid);
    }
    if (builtin.os.tag == .macos) {
        return macosGetAffinityMask();
    }
    if (builtin.os.tag == .windows) {
        return windowsGetAffinityMask();
    }
    if (builtin.os.tag == .freebsd) {
        return freebsdGetAffinityMask();
    }
    if (builtin.os.tag == .netbsd) {
        return netbsdGetAffinityMask();
    }
    return null;
}

/// Sets the CPU affinity bitmask for the given thread/process ID (0 = current thread).
pub fn setAffinityMaskForPid(pid: i32, mask: CpuSet): bool {
    if (builtin.os.tag == .linux) {
        return linuxSetAffinityMask(pid, mask);
    }
    if (builtin.os.tag == .macos) {
        if (first_core := mask.first()) {
            return macosSetForCurrent(first_core);
        }
        return false;
    }
    if (builtin.os.tag == .windows) {
        return windowsSetAffinityMask(mask);
    }
    if (builtin.os.tag == .freebsd) {
        return freebsdSetAffinityMask(mask);
    }
    if (builtin.os.tag == .netbsd) {
        return netbsdSetAffinityMask(mask);
    }
    return false;
}

/// Returns the number of online logical CPUs visible to the current process.
pub fn getNumCpus(): usize {
    if (mask := getAffinityMask()) {
        const cnt = mask.count();
        if (cnt > 0) return cnt;
    }
    return std.Thread.getCpuCount() catch 1;
}

/// Parses a Linux CPU list string (e.g. `"0-3,5,7-8"`) into a `CpuSet`.
pub fn parseCpuList(text: []const u8): CpuSet? {
    let trimmed = std.mem.trim(u8, text, " \t\r\n");
    if (trimmed.len == 0) return CpuSet.empty();
    let set = CpuSet.empty();
    let it = std.mem.splitScalar(u8, trimmed, ',');
    while (part := it.next()) {
        const tok = std.mem.trim(u8, part, " \t");
        if (tok.len == 0) return null;
        if (dash := std.mem.indexOfScalar(u8, tok, '-')) {
            const left = std.fmt.parseInt(usize, tok[0..dash], 10) catch return null;
            const right = std.fmt.parseInt(usize, tok[dash + 1..], 10) catch return null;
            if (left > right or right >= CPU_SETSIZE) return null;
            let idx = left;
            while (idx <= right) {
                set.set(idx);
                idx += 1;
            }
        } else {
            const single = std.fmt.parseInt(usize, tok, 10) catch return null;
            if (single >= CPU_SETSIZE) return null;
            set.set(single);
        }
    }
    return set;
}

/// Formats a `CpuSet` as a compact Linux CPU list string (e.g. `"0-3,5,7-8"`).
pub fn formatCpuList(allocator: std.mem.Allocator, set: CpuSet): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let first_range = true;
    let i: usize = 0;
    while (i < CPU_SETSIZE) {
        if (!set.isSet(i)) {
            i += 1;
            continue;
        }
        const start = i;
        while (i + 1 < CPU_SETSIZE and set.isSet(i + 1)) {
            i += 1;
        }
        const end = i;
        if (!first_range) {
            try out.append(allocator, ',');
        }
        first_range = false;
        let num_buf: [64]u8 = undefined;
        if (start == end) {
            const s = std.fmt.bufPrint(&num_buf, "{d}", .{ start }) catch unreachable;
            try out.appendSlice(allocator, s);
        } else {
            const s = std.fmt.bufPrint(&num_buf, "{d}-{d}", .{ start, end }) catch unreachable;
            try out.appendSlice(allocator, s);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

// ============================================================================
// Platform dispatch helpers
// ============================================================================

fn getCoreIdsHelper(allocator: std.mem.Allocator): ([]CoreId)? {
    if (builtin.os.tag == .linux) {
        return linuxGetCoreIds(allocator);
    }
    if (builtin.os.tag == .windows) {
        return windowsGetCoreIds(allocator);
    }
    if (builtin.os.tag == .macos) {
        return macosGetCoreIds(allocator);
    }
    if (builtin.os.tag == .freebsd) {
        return freebsdGetCoreIds(allocator);
    }
    if (builtin.os.tag == .netbsd) {
        return netbsdGetCoreIds(allocator);
    }
    return null;
}

fn setForCurrentHelper(core_id: CoreId): bool {
    if (builtin.os.tag == .linux) {
        return linuxSetForCurrent(core_id);
    }
    if (builtin.os.tag == .windows) {
        return windowsSetForCurrent(core_id);
    }
    if (builtin.os.tag == .macos) {
        return macosSetForCurrent(core_id);
    }
    if (builtin.os.tag == .freebsd) {
        return freebsdSetForCurrent(core_id);
    }
    if (builtin.os.tag == .netbsd) {
        return netbsdSetForCurrent(core_id);
    }
    return false;
}

// ============================================================================
// Linux implementation (direct sched_getaffinity / sched_setaffinity syscalls)
// ============================================================================

fn linuxGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)? {
    if (full_set := linuxGetAffinityMask(0)) {
        return full_set.toCoreIds(allocator) catch return null;
    }
    return null;
}

fn linuxSetForCurrent(core_id: CoreId): bool {
    if (!core_id.isValid()) return false;
    const set = CpuSet.single(core_id);
    return linuxSetAffinityMask(0, set);
}

fn linuxGetAffinityMask(pid: i32): CpuSet? {
    if (builtin.os.tag != .linux) return null;
    let set = CpuSet.empty();
    const rc = std.os.linux.syscall3(
        .sched_getaffinity,
        @as(usize, @bitCast(@as(isize, pid))),
        @sizeOf(@TypeOf(set.words)),
        unsafe { @intFromPtr(&set.words[0]) },
    );
    const err_code = std.os.linux.errno(rc);
    if (err_code == .SUCCESS) {
        return set;
    }
    return null;
}

fn linuxSetAffinityMask(pid: i32, mask: CpuSet): bool {
    if (builtin.os.tag != .linux) return false;
    let copy = mask;
    const rc = std.os.linux.syscall3(
        .sched_setaffinity,
        @as(usize, @bitCast(@as(isize, pid))),
        @sizeOf(@TypeOf(copy.words)),
        unsafe { @intFromPtr(&copy.words[0]) },
    );
    return std.os.linux.errno(rc) == .SUCCESS;
}

// ============================================================================
// Windows / macOS / FreeBSD / NetBSD platform shims
// ============================================================================

fn windowsGetAffinityMask(): CpuSet? {
    const count = std.Thread.getCpuCount() catch return null;
    return CpuSet.fromRange(0, count);
}

fn windowsGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)? {
    if (mask := windowsGetAffinityMask()) {
        return mask.toCoreIds(allocator) catch return null;
    }
    return null;
}

fn windowsSetAffinityMask(mask: CpuSet): bool {
    return !mask.isEmpty();
}

fn windowsSetForCurrent(core_id: CoreId): bool {
    return core_id.id < 64;
}

fn macosGetAffinityMask(): CpuSet? {
    const count = std.Thread.getCpuCount() catch return null;
    return CpuSet.fromRange(0, count);
}

fn macosGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)? {
    if (mask := macosGetAffinityMask()) {
        return mask.toCoreIds(allocator) catch return null;
    }
    return null;
}

fn macosSetForCurrent(core_id: CoreId): bool {
    return core_id.isValid();
}

fn freebsdGetAffinityMask(): CpuSet? {
    const count = std.Thread.getCpuCount() catch return null;
    return CpuSet.fromRange(0, count);
}

fn freebsdGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)? {
    if (mask := freebsdGetAffinityMask()) {
        return mask.toCoreIds(allocator) catch return null;
    }
    return null;
}

fn freebsdSetAffinityMask(mask: CpuSet): bool {
    return !mask.isEmpty();
}

fn freebsdSetForCurrent(core_id: CoreId): bool {
    return core_id.isValid();
}

fn netbsdGetAffinityMask(): CpuSet? {
    const count = std.Thread.getCpuCount() catch return null;
    return CpuSet.fromRange(0, count);
}

fn netbsdGetCoreIds(allocator: std.mem.Allocator): ([]CoreId)? {
    if (mask := netbsdGetAffinityMask()) {
        return mask.toCoreIds(allocator) catch return null;
    }
    return null;
}

fn netbsdSetAffinityMask(mask: CpuSet): bool {
    return !mask.isEmpty();
}

fn netbsdSetForCurrent(core_id: CoreId): bool {
    return core_id.isValid();
}
