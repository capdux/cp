// Core utility, POSIX /proc & /sys I/O, parsing, sanitization, and platform helpers.
// Ported from systeminformation/lib/util.js.
const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");

pub const LIB_VERSION: []const u8 = "5.33.32";

/// Supported host operating system platforms.
pub enum Platform {
    linux,
    darwin,
    win32,
    freebsd,
    openbsd,
    netbsd,
    sunos,
    unknown,
}

/// Returns the compile-time target platform.
pub fn currentPlatform(): Platform {
    return switch (builtin.os.tag) {
        .linux => .linux,
        .macos => .darwin,
        .windows => .win32,
        .freebsd => .freebsd,
        .openbsd => .openbsd,
        .netbsd => .netbsd,
        .illumos => .sunos,
        else => .unknown,
    };
}

pub fn isLinux(): bool {
    return currentPlatform() == .linux;
}

pub fn isDarwin(): bool {
    return currentPlatform() == .darwin;
}

pub fn isWindows(): bool {
    return currentPlatform() == .win32;
}

pub fn isFreeBSD(): bool {
    return currentPlatform() == .freebsd;
}

pub fn isOpenBSD(): bool {
    return currentPlatform() == .openbsd;
}

pub fn isNetBSD(): bool {
    return currentPlatform() == .netbsd;
}

pub fn isBSD(): bool {
    const p = currentPlatform();
    return p == .freebsd or p == .openbsd or p == .netbsd;
}

pub fn isSunOS(): bool {
    return currentPlatform() == .sunos;
}

pub fn platformName(p: Platform): []const u8 {
    return switch (p) {
        .linux => "linux",
        .darwin => "darwin",
        .win32 => "win32",
        .freebsd => "freebsd",
        .openbsd => "openbsd",
        .netbsd => "netbsd",
        .sunos => "sunos",
        .unknown => "unknown",
    };
}

pub fn currentArchName(): []const u8 {
    return switch (builtin.cpu.arch) {
        .x86_64 => "x64",
        .x86 => "ia32",
        .aarch64 => "arm64",
        .arm => "arm",
        .riscv64 => "riscv64",
        .powerpc64, .powerpc64le => "ppc64",
        .s390x => "s390x",
        .mips, .mipsel => "mips",
        .mips64, .mips64el => "mips64",
        else => "unknown",
    };
}

/// No-op helper matching upstream `util.noop`.
pub fn noop() {}

// ============================================================================
// Fixed-capacity stack string container (avoids heap churn for small fields)
// ============================================================================

pub struct SmallStr {
    pub buf: [128]u8 = std.mem.zeroes([128]u8),
    pub len: usize = 0,

    pub static fn empty(): SmallStr {
        return SmallStr{};
    }

    pub static fn fromSlice(s: []const u8): SmallStr {
        let out = SmallStr{};
        out.set(s);
        return out;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, b: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = b;
            _.len += 1;
        }
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn eqlIgnoreCase(other: []const u8): bool {
        return std.ascii.eqlIgnoreCase(_.buf[0.._.len], other);
    }

    pub fn clear(*_) {
        _.len = 0;
    }
}

pub struct MedStr {
    pub buf: [256]u8 = std.mem.zeroes([256]u8),
    pub len: usize = 0,

    pub static fn empty(): MedStr {
        return MedStr{};
    }

    pub static fn fromSlice(s: []const u8): MedStr {
        let out = MedStr{};
        out.set(s);
        return out;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, b: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = b;
            _.len += 1;
        }
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn eqlIgnoreCase(other: []const u8): bool {
        return std.ascii.eqlIgnoreCase(_.buf[0.._.len], other);
    }

    pub fn clear(*_) {
        _.len = 0;
    }
}

pub struct LongStr {
    pub buf: [1024]u8 = std.mem.zeroes([1024]u8),
    pub len: usize = 0,

    pub static fn empty(): LongStr {
        return LongStr{};
    }

    pub static fn fromSlice(s: []const u8): LongStr {
        let out = LongStr{};
        out.set(s);
        return out;
    }

    pub fn set(*_, s: []const u8) {
        const n = if (s.len > _.buf.len) _.buf.len else s.len;
        if (n > 0) @memcpy(_.buf[0..n], s[0..n]);
        _.len = n;
    }

    pub fn append(*_, s: []const u8) {
        if (_.len >= _.buf.len) return;
        const avail = _.buf.len - _.len;
        const n = if (s.len > avail) avail else s.len;
        if (n > 0) {
            @memcpy(_.buf[_.len .. _.len + n], s[0..n]);
            _.len += n;
        }
    }

    pub fn appendByte(*_, b: u8) {
        if (_.len < _.buf.len) {
            _.buf[_.len] = b;
            _.len += 1;
        }
    }

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: []const u8): bool {
        return std.mem.eql(u8, _.buf[0.._.len], other);
    }

    pub fn clear(*_) {
        _.len = 0;
    }
}

// ============================================================================
// Linux POSIX low-level /proc & /sys file and directory readers
// ============================================================================

fn isLinuxSyscallErr(rc: usize): bool {
    const s: isize = @bitCast(rc);
    return s < 0 and s >= -4095;
}

/// Opens a file read-only on Linux and returns its raw fd, or null on failure.
pub fn openReadOnlyFd(path: []const u8): i32? {
    if (comptime builtin.os.tag != .linux) return null;
    if (path.len == 0 or path.len >= 4096) return null;
    let zpath: [4096]u8 = undefined;
    @memcpy(zpath[0..path.len], path);
    zpath[path.len] = 0;
    let flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
    flags.ACCMODE = .RDONLY;
    flags.CLOEXEC = true;
    const rc = unsafe {
        std.os.linux.openat(std.os.linux.AT.FDCWD, @ptrCast(&zpath[0]), flags, 0)
    };
    if (isLinuxSyscallErr(rc)) return null;
    return @intCast(@as(isize, @bitCast(rc)));
}

/// Closes a Linux file descriptor if non-negative.
pub fn closeFd(fd: i32) {
    if (comptime builtin.os.tag == .linux) {
        if (fd >= 0) {
            * = std.os.linux.close(fd);
        }
    }
}

/// Returns true if `path` can be opened for reading (or directory listing).
pub fn pathExists(path: []const u8): bool {
    if (comptime builtin.os.tag != .linux) return false;
    if (path.len == 0 or path.len >= 4096) return false;
    let zpath: [4096]u8 = undefined;
    @memcpy(zpath[0..path.len], path);
    zpath[path.len] = 0;
    const rc = unsafe {
        std.os.linux.faccessat(std.os.linux.AT.FDCWD, @ptrCast(&zpath[0]), 0, 0)
    };
    return !isLinuxSyscallErr(rc);
}

/// Reads up to `out.len` bytes from a file into `out` and returns the slice read.
pub fn readFileIntoBuf(path: []const u8, out: []u8): ([]const u8)? {
    if (comptime builtin.os.tag != .linux) return null;
    const fd = openReadOnlyFd(path) orelse return null;
    defer closeFd(fd);
    let total: usize = 0;
    while (total < out.len) {
        const rc = unsafe {
            std.os.linux.read(fd, @ptrCast(&out[total]), out.len - total)
        };
        if (isLinuxSyscallErr(rc)) {
            if (total > 0) return out[0..total];
            return null;
        }
        if (rc == 0) break;
        total += rc;
    }
    return out[0..total];
}

/// Reads a small file (such as `/sys/...` or `/proc/...`) and returns trimmed text into `out`.
pub fn readFileTrimmedBuf(path: []const u8, out: []u8): ([]const u8)? {
    if (raw := readFileIntoBuf(path, out)) {
        return std.mem.trim(u8, out[0..raw.len], " \t\r\n\x00");
    }
    return null;
}

/// Reads an entire file (including virtual `/proc` files of unknown size) into an allocated buffer.
pub fn readFileAlloc(allocator: std.mem.Allocator, path: []const u8, max_bytes: usize): ![]u8 {
    if (comptime builtin.os.tag != .linux) return error.Unsupported;
    const fd = openReadOnlyFd(path) orelse return error.OpenFailed;
    defer closeFd(fd);

    let list = OwnedBytes.init(allocator);

    let chunk: [4096]u8 = undefined;
    while (list.items.len < max_bytes) {
        const want = @min(chunk.len, max_bytes - list.items.len);
        const rc = unsafe {
            std.os.linux.read(fd, @ptrCast(&chunk[0]), want)
        };
        if (isLinuxSyscallErr(rc)) return error.ReadFailed;
        if (rc == 0) break;
        list.appendSlice(chunk[0..rc])?;
    }
    return list.toOwnedSlice();
}

/// Reads a symlink target into `out` and returns the target slice.
pub fn readLinkIntoBuf(path: []const u8, out: []u8): ([]const u8)? {
    if (comptime builtin.os.tag != .linux) return null;
    if (path.len == 0 or path.len >= 4096 or out.len == 0) return null;
    let zpath: [4096]u8 = undefined;
    @memcpy(zpath[0..path.len], path);
    zpath[path.len] = 0;
    const rc = unsafe {
        std.os.linux.readlinkat(std.os.linux.AT.FDCWD, @ptrCast(&zpath[0]), @ptrCast(&out[0]), out.len)
    };
    if (isLinuxSyscallErr(rc)) return null;
    return out[0..rc];
}

/// Lists directory entry names (excluding `.` and `..`) into an allocated slice of owned strings.
pub fn listDirNamesAlloc(allocator: std.mem.Allocator, dir_path: []const u8): ![][]u8 {
    if (comptime builtin.os.tag != .linux) return error.Unsupported;
    if (dir_path.len == 0 or dir_path.len >= 4096) return error.InvalidPath;
    let zpath: [4096]u8 = undefined;
    @memcpy(zpath[0..dir_path.len], dir_path);
    zpath[dir_path.len] = 0;

    let flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
    flags.ACCMODE = .RDONLY;
    flags.DIRECTORY = true;
    flags.CLOEXEC = true;

    const fd_rc = unsafe {
        std.os.linux.openat(std.os.linux.AT.FDCWD, @ptrCast(&zpath[0]), flags, 0)
    };
    if (isLinuxSyscallErr(fd_rc)) return error.OpenFailed;
    const fd: i32 = @intCast(@as(isize, @bitCast(fd_rc)));
    defer closeFd(fd);

    let names = std.ArrayListUnmanaged([]u8).empty;
    errdefer {
        for (item of names.items) unsafe { allocator.free(item); }
        names.deinit(allocator);
    }

    let raw: [8192]u8 = undefined;
    while (true) {
        const nread = unsafe {
            std.os.linux.getdents64(fd, @ptrCast(&raw[0]), raw.len)
        };
        if (isLinuxSyscallErr(nread)) break;
        if (nread == 0) break;

        let offset: usize = 0;
        while (offset + 19 <= nread) {
            const reclen = std.mem.readInt(u16, raw[offset + 16 .. offset + 18][0..2], .little);
            if (reclen == 0 or offset + reclen > nread) break;
            const name_start = offset + 19;
            let name_end = name_start;
            while (name_end < offset + reclen and raw[name_end] != 0) {
                name_end += 1;
            }
            const name = raw[name_start..name_end];
            if (name.len > 0 and !std.mem.eql(u8, name, ".") and !std.mem.eql(u8, name, "..")) {
                const copy = unsafe { allocator.dupe(u8, name) }?;
                names.append(allocator, copy)?;
            }
            offset += reclen;
        }
    }
    return names.toOwnedSlice(allocator);
}

/// Frees a slice of directory entry names returned by `listDirNamesAlloc`.
pub fn freeStringSlice(allocator: std.mem.Allocator, items: [][]u8) {
    for (item of items) unsafe { allocator.free(item); }
    unsafe { allocator.free(items); }
}

/// Joins two path components with `/` into `out`.
pub fn joinPathBuf(base: []const u8, child: []const u8, out: []u8): ([]const u8)? {
    const trimmed_base = std.mem.trimEnd(u8, base, "/");
    const trimmed_child = std.mem.trimStart(u8, child, "/");
    const need = trimmed_base.len + 1 + trimmed_child.len;
    if (need > out.len) return null;
    @memcpy(out[0..trimmed_base.len], trimmed_base);
    out[trimmed_base.len] = '/';
    @memcpy(out[trimmed_base.len + 1 .. need], trimmed_child);
    return out[0..need];
}

/// Joins three path components with `/` into `out`.
pub fn joinPath3Buf(a: []const u8, b: []const u8, c: []const u8, out: []u8): ([]const u8)? {
    const ta = std.mem.trimEnd(u8, a, "/");
    const tb = std.mem.trim(u8, b, "/");
    const tc = std.mem.trimStart(u8, c, "/");
    const need = ta.len + 1 + tb.len + 1 + tc.len;
    if (need > out.len) return null;
    let pos: usize = 0;
    @memcpy(out[pos .. pos + ta.len], ta);
    pos += ta.len;
    out[pos] = '/';
    pos += 1;
    @memcpy(out[pos .. pos + tb.len], tb);
    pos += tb.len;
    out[pos] = '/';
    pos += 1;
    @memcpy(out[pos .. pos + tc.len], tc);
    return out[0..need];
}

// ============================================================================
// Clock and monotonic time utilities
// ============================================================================

/// Returns monotonic nanoseconds since an unspecified epoch (matches `util.nanoSeconds`).
pub fn nanoSeconds(): i64 {
    if (comptime builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = std.mem.zeroes(std.os.linux.timespec);
        const rc = std.os.linux.clock_gettime(.MONOTONIC, &ts);
        if (!isLinuxSyscallErr(rc)) {
            return @as(i64, ts.sec) * 1_000_000_000 + @as(i64, ts.nsec);
        }
    }
    return 0;
}

/// Returns wall-clock epoch time in milliseconds.
pub fn currentTimeMillis(): i64 {
    if (comptime builtin.os.tag == .linux) {
        let ts: std.os.linux.timespec = std.mem.zeroes(std.os.linux.timespec);
        const rc = std.os.linux.clock_gettime(.REALTIME, &ts);
        if (!isLinuxSyscallErr(rc)) {
            return @as(i64, ts.sec) * 1000 + @divTrunc(@as(i64, ts.nsec), 1_000_000);
        }
    }
    return 0;
}

/// Returns wall-clock epoch time in seconds.
pub fn currentTimeSeconds(): i64 {
    return @divTrunc(currentTimeMillis(), 1000);
}

/// Reads system uptime in seconds from `/proc/uptime` on Linux.
pub fn readUptimeSeconds(): f64 {
    let buf: [128]u8 = undefined;
    const text = readFileTrimmedBuf("/proc/uptime", &buf) orelse return 0.0;
    let it = std.mem.tokenizeAny(u8, text, " \t");
    const first = it.next() orelse return 0.0;
    return toFloat(first, 0.0);
}

// ============================================================================
// Case-insensitive string operations & trimming
// ============================================================================

pub fn asciiLower(c: u8): u8 {
    return if (c >= 'A' and c <= 'Z') c + 32 else c;
}

pub fn asciiUpper(c: u8): u8 {
    return if (c >= 'a' and c <= 'z') c - 32 else c;
}

pub fn isAsciiSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n' or c == 0x0b or c == 0x0c;
}

pub fn isAsciiDigit(c: u8): bool {
    return c >= '0' and c <= '9';
}

pub fn isAsciiHex(c: u8): bool {
    return (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
}

pub fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

pub fn isAsciiAlnum(c: u8): bool {
    return isAsciiAlpha(c) or isAsciiDigit(c);
}

pub fn trimSpaces(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

pub fn stripQuotes(s: []const u8): []const u8 {
    let t = trimSpaces(s);
    if (t.len >= 2) {
        if ((t[0] == '"' and t[t.len - 1] == '"') or (t[0] == '\'' and t[t.len - 1] == '\'')) {
            t = t[1 .. t.len - 1];
        }
    }
    return t;
}

pub fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

pub fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

pub fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return eqlIgnoreCase(haystack[haystack.len - suffix.len ..], suffix);
}

pub fn indexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

pub fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    return indexOfIgnoreCase(haystack, needle) != null;
}

pub fn toLowerBuf(s: []const u8, out: []u8): []const u8 {
    const n = @min(s.len, out.len);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = asciiLower(s[i]);
    }
    return out[0..n];
}

pub fn toUpperBuf(s: []const u8, out: []u8): []const u8 {
    const n = @min(s.len, out.len);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        out[i] = asciiUpper(s[i]);
    }
    return out[0..n];
}

// ============================================================================
// Number & Hex parsing (mirrors util.toInt / parseFloat / hex helpers)
// ============================================================================

/// Parses a signed 64-bit integer from a string, tolerating leading/trailing whitespace
/// and trailing non-numeric units (like JS `parseInt`).
pub fn toI64(s: []const u8, fallback: i64): i64 {
    let t = trimSpaces(s);
    if (t.len == 0) return fallback;
    let neg = false;
    if (t[0] == '-') {
        neg = true;
        t = t[1..];
    } else if (t[0] == '+') {
        t = t[1..];
    }
    let end: usize = 0;
    while (end < t.len and isAsciiDigit(t[end])) {
        end += 1;
    }
    if (end == 0) return fallback;
    const val = std.fmt.parseInt(i64, t[0..end], 10) catch return fallback;
    return if (neg) -val else val;
}

pub fn toInt(s: []const u8): i32 {
    const v = toI64(s, 0);
    if (v > std.math.maxInt(i32)) return std.math.maxInt(i32);
    if (v < std.math.minInt(i32)) return std.math.minInt(i32);
    return @intCast(v);
}

pub fn toU64(s: []const u8, fallback: u64): u64 {
    let t = trimSpaces(s);
    if (t.len == 0) return fallback;
    if (t[0] == '+') t = t[1..];
    let end: usize = 0;
    while (end < t.len and isAsciiDigit(t[end])) {
        end += 1;
    }
    if (end == 0) return fallback;
    return std.fmt.parseInt(u64, t[0..end], 10) catch return fallback;
}

pub fn toU32(s: []const u8, fallback: u32): u32 {
    const v = toU64(s, fallback);
    if (v > std.math.maxInt(u32)) return std.math.maxInt(u32);
    return @intCast(v);
}

pub fn toU16(s: []const u8, fallback: u16): u16 {
    const v = toU64(s, fallback);
    if (v > std.math.maxInt(u16)) return std.math.maxInt(u16);
    return @intCast(v);
}

/// Parses a floating-point number from a string, tolerating trailing unit text (like JS `parseFloat`).
pub fn toFloat(s: []const u8, fallback: f64): f64 {
    let t = trimSpaces(s);
    if (t.len == 0) return fallback;
    let end: usize = 0;
    if (t[end] == '+' or t[end] == '-') end += 1;
    let saw_digit = false;
    while (end < t.len and isAsciiDigit(t[end])) {
        saw_digit = true;
        end += 1;
    }
    if (end < t.len and (t[end] == '.' or t[end] == ',')) {
        end += 1;
        while (end < t.len and isAsciiDigit(t[end])) {
            saw_digit = true;
            end += 1;
        }
    }
    if (!saw_digit) return fallback;
    if (end < t.len and (t[end] == 'e' or t[end] == 'E')) {
        let epos = end + 1;
        if (epos < t.len and (t[epos] == '+' or t[epos] == '-')) epos += 1;
        let edigit = false;
        while (epos < t.len and isAsciiDigit(t[epos])) {
            edigit = true;
            epos += 1;
        }
        if (edigit) end = epos;
    }
    // Replace comma decimal separator if present
    let norm: [64]u8 = undefined;
    if (end > norm.len) return fallback;
    let i: usize = 0;
    while (i < end) : (i += 1) {
        norm[i] = if (t[i] == ',') '.' else t[i];
    }
    return std.fmt.parseFloat(f64, norm[0..end]) catch return fallback;
}

pub fn parseHexU64(s: []const u8, fallback: u64): u64 {
    let t = trimSpaces(s);
    if (std.mem.startsWith(u8, t, "0x") or std.mem.startsWith(u8, t, "0X")) {
        t = t[2..];
    }
    let end: usize = 0;
    while (end < t.len and isAsciiHex(t[end])) {
        end += 1;
    }
    if (end == 0) return fallback;
    return std.fmt.parseInt(u64, t[0..end], 16) catch return fallback;
}

pub fn parseHexU32(s: []const u8, fallback: u32): u32 {
    const v = parseHexU64(s, fallback);
    if (v > std.math.maxInt(u32)) return std.math.maxInt(u32);
    return @intCast(v);
}

pub fn parseHexU16(s: []const u8, fallback: u16): u16 {
    const v = parseHexU64(s, fallback);
    if (v > std.math.maxInt(u16)) return std.math.maxInt(u16);
    return @intCast(v);
}

/// Parses human-readable byte sizes such as "16 GiB", "512MB", "4096K", "1.5T".
pub fn parseHumanSize(s: []const u8): u64 {
    const t = trimSpaces(s);
    if (t.len == 0) return 0;
    const val = toFloat(t, 0.0);
    if (val <= 0.0) return 0;

    // Locate unit suffix
    let idx: usize = 0;
    while (idx < t.len and (isAsciiDigit(t[idx]) or t[idx] == '.' or t[idx] == ',' or t[idx] == ' ' or t[idx] == '+')) {
        idx += 1;
    }
    const unit = trimSpaces(t[idx..]);
    let mult: f64 = 1.0;
    if (unit.len > 0) {
        const c = asciiUpper(unit[0]);
        const is_binary = unit.len >= 2 and (unit[1] == 'i' or unit[1] == 'I');
        const base: f64 = if (is_binary or unit.len == 1) 1024.0 else 1000.0;
        if (c == 'K') {
            mult = base;
        } else if (c == 'M') {
            mult = base * base;
        } else if (c == 'G') {
            mult = base * base * base;
        } else if (c == 'T') {
            mult = base * base * base * base;
        } else if (c == 'P') {
            mult = base * base * base * base * base;
        }
    }
    return @intFromFloat(val * mult);
}

/// Rounds `value` to `decimals` decimal places.
pub fn roundTo(value: f64, decimals: u8): f64 {
    if (decimals == 0) return @round(value);
    let factor: f64 = 1.0;
    let i: u8 = 0;
    while (i < decimals) : (i += 1) {
        factor *= 10.0;
    }
    return @round(value * factor) / factor;
}

pub fn mathMinF64(a: f64, b: f64): f64 {
    return if (a < b) a else b;
}

pub fn mathMaxF64(a: f64, b: f64): f64 {
    return if (a > b) a else b;
}

pub fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// ============================================================================
// Sanitization & escape decoding (mirrors util.sanitizeShellString & cleanString)
// ============================================================================

/// Sanitizes shell command parameters by stripping dangerous metacharacters.
/// Matches upstream `util.sanitizeShellString`.
pub fn sanitizeShellString(s: []const u8, strict: bool, out: []u8): []const u8 {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < s.len and pos < out.len) : (i += 1) {
        const c = s[i];
        const forbidden = (c == '>' or c == '<' or c == '*' or c == '?' or
            c == '[' or c == ']' or c == '|' or c == '`' or c == '$' or
            c == ';' or c == '&' or c == '(' or c == ')' or c == '#' or
            c == '\'' or c == '"' or c == '\\' or c == '\n' or c == '\r' or
            c == '\t' or c == 0);
        if (forbidden) continue;
        if (strict and (c == ' ' or c == '/' or c == '~' or c == '!')) continue;
        out[pos] = c;
        pos += 1;
    }
    return out[0..pos];
}

/// Cleans control characters and collapses repeated whitespace into single spaces.
pub fn cleanString(s: []const u8, out: []u8): []const u8 {
    let pos: usize = 0;
    let prev_space = true;
    let i: usize = 0;
    while (i < s.len and pos < out.len) : (i += 1) {
        const c = s[i];
        if (c < 0x20 or c == 0x7f) {
            if (!prev_space) {
                out[pos] = ' ';
                pos += 1;
                prev_space = true;
            }
            continue;
        }
        if (c == ' ') {
            if (!prev_space) {
                out[pos] = ' ';
                pos += 1;
                prev_space = true;
            }
        } else {
            out[pos] = c;
            pos += 1;
            prev_space = false;
        }
    }
    if (pos > 0 and out[pos - 1] == ' ') pos -= 1;
    return out[0..pos];
}

/// Decodes octal/hex/backslash escape sequences (such as `\040` in `/proc/mounts`).
pub fn decodeEscapeSequence(s: []const u8, out: []u8): []const u8 {
    let pos: usize = 0;
    let i: usize = 0;
    while (i < s.len and pos < out.len) {
        if (s[i] == '\\' and i + 1 < s.len) {
            const next = s[i + 1];
            if (next >= '0' and next <= '7' and i + 3 < s.len and
                s[i + 2] >= '0' and s[i + 2] <= '7' and
                s[i + 3] >= '0' and s[i + 3] <= '7')
            {
                const oct: u8 = ((next - '0') << 6) | ((s[i + 2] - '0') << 3) | (s[i + 3] - '0');
                out[pos] = oct;
                pos += 1;
                i += 4;
                continue;
            } else if (next == 'x' and i + 3 < s.len and isAsciiHex(s[i + 2]) and isAsciiHex(s[i + 3])) {
                const hv = std.fmt.parseInt(u8, s[i + 2 .. i + 4], 16) catch '?';
                out[pos] = hv;
                pos += 1;
                i += 4;
                continue;
            } else if (next == 'n') {
                out[pos] = '\n';
                pos += 1;
                i += 2;
                continue;
            } else if (next == 't') {
                out[pos] = '\t';
                pos += 1;
                i += 2;
                continue;
            } else if (next == 'r') {
                out[pos] = '\r';
                pos += 1;
                i += 2;
                continue;
            } else if (next == '\\') {
                out[pos] = '\\';
                pos += 1;
                i += 2;
                continue;
            }
        }
        out[pos] = s[i];
        pos += 1;
        i += 1;
    }
    return out[0..pos];
}

// ============================================================================
// Multi-line key/value, CSV, INI, and columnar table parsers
// ============================================================================

/// Extracts a value from multi-line text where a line starts with `property` followed by `separator`.
/// Matches upstream `util.getValue(lines, property, separator, trimmed, lineMatch)`.
pub fn getValue(text: []const u8, property: []const u8, separator: u8, trimmed: bool, line_match: bool): []const u8 {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line_raw := it.next()) {
        const line = std.mem.trimEnd(u8, line_raw, "\r");
        const candidate = if (trimmed) std.mem.trimStart(u8, line, " \t") else line;
        if (line_match) {
            if (!containsIgnoreCase(candidate, property)) continue;
        } else {
            if (!startsWithIgnoreCase(candidate, property)) continue;
        }
        if (sep_idx := std.mem.indexOfScalar(u8, candidate, separator)) {
            const key_part = trimSpaces(candidate[0..sep_idx]);
            if (line_match or eqlIgnoreCase(key_part, property) or startsWithIgnoreCase(key_part, property)) {
                return trimSpaces(candidate[sep_idx + 1 ..]);
            }
        }
    }
    return "";
}

/// Counts non-empty lines matching a case-insensitive prefix.
pub fn countLines(text: []const u8, starting_with: []const u8): usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (line_raw := it.next()) {
        const line = trimSpaces(line_raw);
        if (line.len == 0) continue;
        if (starting_with.len == 0 or startsWithIgnoreCase(line, starting_with)) {
            count += 1;
        }
    }
    return count;
}

/// Key-value pair extracted from a line.
pub struct KeyValue {
    pub key: []const u8,
    pub value: []const u8,
}

/// Splits a single `key<sep>value` line into trimmed key and value.
pub fn splitKeyValue(line: []const u8, sep: u8): KeyValue? {
    const clean = std.mem.trimEnd(u8, line, "\r");
    const idx = std.mem.indexOfScalar(u8, clean, sep) orelse return null;
    return KeyValue{
        .key = trimSpaces(clean[0..idx]),
        .value = trimSpaces(clean[idx + 1 ..]),
    };
}

/// Parses a single RFC-4180 CSV line into up to `out.len` field slices (handles double quotes).
pub fn parseCsvLine(line: []const u8, delimiter: u8, out: [][]const u8): usize {
    const clean = std.mem.trimEnd(u8, line, "\r\n");
    if (clean.len == 0 or out.len == 0) return 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i <= clean.len and count < out.len) {
        if (i == clean.len) {
            out[count] = "";
            count += 1;
            break;
        }
        if (clean[i] == '"') {
            i += 1;
            const start = i;
            while (i < clean.len) {
                if (clean[i] == '"') {
                    if (i + 1 < clean.len and clean[i + 1] == '"') {
                        i += 2;
                        continue;
                    }
                    break;
                }
                i += 1;
            }
            out[count] = clean[start..i];
            count += 1;
            if (i < clean.len and clean[i] == '"') i += 1;
            if (i < clean.len and clean[i] == delimiter) {
                i += 1;
            } else {
                break;
            }
        } else {
            const start = i;
            while (i < clean.len and clean[i] != delimiter) {
                i += 1;
            }
            out[count] = trimSpaces(clean[start..i]);
            count += 1;
            if (i < clean.len and clean[i] == delimiter) {
                i += 1;
            } else {
                break;
            }
        }
    }
    return count;
}

/// Extracts a key from a specific `[section]` in INI-formatted text.
pub fn parseIniValue(text: []const u8, section: []const u8, key: []const u8): []const u8 {
    let in_section = section.len == 0;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0 or line[0] == '#' or line[0] == ';') continue;
        if (line[0] == '[' and line[line.len - 1] == ']') {
            const sec_name = trimSpaces(line[1 .. line.len - 1]);
            in_section = eqlIgnoreCase(sec_name, section);
            continue;
        }
        if (!in_section) continue;
        if (kv := splitKeyValue(line, '=')) {
            if (eqlIgnoreCase(kv.key, key)) {
                return stripQuotes(kv.value);
            }
        }
    }
    return "";
}

/// Column definition detected from a fixed-width header line (e.g. `wmic` / `df` / `ps`).
pub struct ColumnSpan {
    pub name: []const u8,
    pub start: usize,
    pub end: usize,
}

/// Detects fixed-width column boundaries from a space-separated header line.
pub fn detectColumns(header_line: []const u8, out: []ColumnSpan): usize {
    const clean = std.mem.trimEnd(u8, header_line, "\r\n");
    let count: usize = 0;
    let i: usize = 0;
    while (i < clean.len and count < out.len) {
        while (i < clean.len and clean[i] == ' ') i += 1;
        if (i >= clean.len) break;
        const start = i;
        while (i < clean.len and clean[i] != ' ') i += 1;
        if (count > 0) {
            out[count - 1] = ColumnSpan{
                .name = out[count - 1].name,
                .start = out[count - 1].start,
                .end = start,
            };
        }
        out[count] = ColumnSpan{
            .name = clean[start..i],
            .start = start,
            .end = clean.len,
        };
        count += 1;
    }
    return count;
}

/// Extracts a column slice from a data line given a detected `ColumnSpan`.
pub fn extractColumn(line: []const u8, col: ColumnSpan, is_last: bool): []const u8 {
    const clean = std.mem.trimEnd(u8, line, "\r\n");
    if (col.start >= clean.len) return "";
    const end = if (is_last or col.end > clean.len) clean.len else col.end;
    return trimSpaces(clean[col.start..end]);
}

/// Splits whitespace-separated tokens into `out` and returns the number of tokens.
pub fn splitWhitespace(line: []const u8, out: [][]const u8): usize {
    let it = std.mem.tokenizeAny(u8, line, " \t\r\n");
    let count: usize = 0;
    while (tok := it.next()) {
        if (count >= out.len) break;
        out[count] = tok;
        count += 1;
    }
    return count;
}

// ============================================================================
// Date & time parsing (ISO-8601, WMI CIM_DATETIME, US/EU date strings)
// ============================================================================

pub struct ParsedDateTime {
    pub year: u16 = 0,
    pub month: u8 = 0,
    pub day: u8 = 0,
    pub hour: u8 = 0,
    pub minute: u8 = 0,
    pub second: u8 = 0,
    pub valid: bool = false,
}

/// Parses ISO (`YYYY-MM-DD[ HH:MM:SS]`), WMI (`YYYYMMDDHHMMSS...`), or US (`MM/DD/YYYY`) dates.
pub fn parseDateTime(s: []const u8): ParsedDateTime {
    const t = trimSpaces(s);
    let out = ParsedDateTime{};
    if (t.len < 8) return out;

    // WMI CIM_DATETIME: 20240315123045.000000+000
    if (t.len >= 14 and isAsciiDigit(t[0]) and isAsciiDigit(t[4]) and isAsciiDigit(t[6])) {
        out.year = toU16(t[0..4], 0);
        out.month = @intCast(@min(toU16(t[4..6], 0), 12));
        out.day = @intCast(@min(toU16(t[6..8], 0), 31));
        out.hour = @intCast(@min(toU16(t[8..10], 0), 23));
        out.minute = @intCast(@min(toU16(t[10..12], 0), 59));
        out.second = @intCast(@min(toU16(t[12..14], 0), 59));
        out.valid = out.year >= 1900 and out.month >= 1 and out.day >= 1;
        return out;
    }

    // ISO-8601: YYYY-MM-DD or YYYY/MM/DD
    if (t.len >= 10 and (t[4] == '-' or t[4] == '/') and (t[7] == '-' or t[7] == '/')) {
        out.year = toU16(t[0..4], 0);
        out.month = @intCast(@min(toU16(t[5..7], 0), 12));
        out.day = @intCast(@min(toU16(t[8..10], 0), 31));
        if (t.len >= 19 and (t[10] == ' ' or t[10] == 'T')) {
            out.hour = @intCast(@min(toU16(t[11..13], 0), 23));
            out.minute = @intCast(@min(toU16(t[14..16], 0), 59));
            out.second = @intCast(@min(toU16(t[17..19], 0), 59));
        }
        out.valid = out.year >= 1900 and out.month >= 1 and out.day >= 1;
        return out;
    }

    // US format: MM/DD/YYYY
    if (t.len >= 10 and t[2] == '/' and t[5] == '/') {
        out.month = @intCast(@min(toU16(t[0..2], 0), 12));
        out.day = @intCast(@min(toU16(t[3..5], 0), 31));
        out.year = toU16(t[6..10], 0);
        out.valid = out.year >= 1900 and out.month >= 1 and out.day >= 1;
        return out;
    }

    return out;
}

/// Formats a `ParsedDateTime` as `YYYY-MM-DD` into `out`.
pub fn formatIsoDate(dt: ParsedDateTime, out: []u8): []const u8 {
    if (!dt.valid or out.len < 10) return "";
    return std.fmt.bufPrint(out, "{d:0>4}-{d:0>2}-{d:0>2}", .{ dt.year, dt.month, dt.day }) catch "";
}

/// Formats a `ParsedDateTime` as `YYYY-MM-DD HH:MM:SS` into `out`.
pub fn formatIsoDateTime(dt: ParsedDateTime, out: []u8): []const u8 {
    if (!dt.valid or out.len < 19) return "";
    return std.fmt.bufPrint(out, "{d:0>4}-{d:0>2}-{d:0>2} {d:0>2}:{d:0>2}:{d:0>2}", .{
        dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second,
    }) catch "";
}

// ============================================================================
// Environment & container / WSL / Raspberry Pi detection helpers
// ============================================================================

/// Detects if the current Linux host is running inside WSL (Windows Subsystem for Linux).
pub fn isWsl(): bool {
    if (comptime builtin.os.tag != .linux) return false;
    let buf: [512]u8 = undefined;
    const ver = readFileTrimmedBuf("/proc/version", &buf) orelse return false;
    return containsIgnoreCase(ver, "microsoft") or containsIgnoreCase(ver, "wsl");
}

/// Detects if the current Linux host is running inside a container (Docker/Podman/LXC).
pub fn isContainer(): bool {
    if (comptime builtin.os.tag != .linux) return false;
    if (pathExists("/.dockerenv") or pathExists("/run/.containerenv")) return true;
    let buf: [2048]u8 = undefined;
    const cg = readFileIntoBuf("/proc/1/cgroup", &buf) orelse return false;
    return containsIgnoreCase(cg, "docker") or
        containsIgnoreCase(cg, "kubepods") or
        containsIgnoreCase(cg, "containerd") or
        containsIgnoreCase(cg, "lxc");
}

/// Checks if a `/proc/cpuinfo` text indicates a Raspberry Pi board.
pub fn isRaspberryCpuInfo(cpuinfo: []const u8): bool {
    return containsIgnoreCase(cpuinfo, "BCM2708") or
        containsIgnoreCase(cpuinfo, "BCM2709") or
        containsIgnoreCase(cpuinfo, "BCM2710") or
        containsIgnoreCase(cpuinfo, "BCM2711") or
        containsIgnoreCase(cpuinfo, "BCM2712") or
        containsIgnoreCase(cpuinfo, "BCM2835") or
        containsIgnoreCase(cpuinfo, "BCM2836") or
        containsIgnoreCase(cpuinfo, "BCM2837") or
        containsIgnoreCase(cpuinfo, "Raspberry Pi");
}

/// Checks if the current Linux host is a Raspberry Pi.
pub fn isRaspberry(): bool {
    if (comptime builtin.os.tag != .linux) return false;
    let buf: [4096]u8 = undefined;
    const text = readFileIntoBuf("/proc/cpuinfo", &buf) orelse return false;
    return isRaspberryCpuInfo(text);
}

/// Decoded Raspberry Pi hardware revision info.
pub struct RpiInfo {
    pub valid: bool = false,
    pub model: []const u8 = "",
    pub revision: []const u8 = "",
    pub processor: []const u8 = "",
    pub manufacturer: []const u8 = "",
    pub memory_mb: u32 = 0,
}

/// Decodes a new-style 32-bit Raspberry Pi revision code (bit 23 set).
pub fn decodeRpiRevision(rev_hex: []const u8): RpiInfo {
    let info = RpiInfo{};
    const code = parseHexU32(rev_hex, 0);
    if (code == 0) return info;

    // New-style revision bit 23 == 1
    if ((code & 0x00800000) != 0) {
        info.valid = true;
        const mem_bits = (code >> 20) & 0x7;
        info.memory_mb = switch (mem_bits) {
            0 => 256,
            1 => 512,
            2 => 1024,
            3 => 2048,
            4 => 4096,
            5 => 8192,
            6 => 16384,
            else => 0,
        };
        const mfg_bits = (code >> 16) & 0xf;
        info.manufacturer = switch (mfg_bits) {
            0 => "Sony UK",
            1 => "Egoman",
            2 => "Embest",
            3 => "Sony Japan",
            4 => "Embest",
            5 => "Stadium",
            else => "Unknown",
        };
        const proc_bits = (code >> 12) & 0xf;
        info.processor = switch (proc_bits) {
            0 => "BCM2835",
            1 => "BCM2836",
            2 => "BCM2837",
            3 => "BCM2711",
            4 => "BCM2712",
            else => "Unknown",
        };
        const type_bits = (code >> 4) & 0xff;
        info.model = switch (type_bits) {
            0x00 => "Raspberry Pi Model A",
            0x01 => "Raspberry Pi Model B",
            0x02 => "Raspberry Pi Model A+",
            0x03 => "Raspberry Pi Model B+",
            0x04 => "Raspberry Pi 2 Model B",
            0x06 => "Raspberry Pi Compute Module 1",
            0x08 => "Raspberry Pi 3 Model B",
            0x09 => "Raspberry Pi Zero",
            0x0a => "Raspberry Pi Compute Module 3",
            0x0c => "Raspberry Pi Zero W",
            0x0d => "Raspberry Pi 3 Model B+",
            0x0e => "Raspberry Pi 3 Model A+",
            0x10 => "Raspberry Pi Compute Module 3+",
            0x11 => "Raspberry Pi 4 Model B",
            0x12 => "Raspberry Pi Zero 2 W",
            0x13 => "Raspberry Pi 400",
            0x14 => "Raspberry Pi Compute Module 4",
            0x15 => "Raspberry Pi Compute Module 4S",
            0x17 => "Raspberry Pi 5",
            0x18 => "Raspberry Pi Compute Module 5",
            0x19 => "Raspberry Pi 500",
            else => "Raspberry Pi",
        };
    }
    return info;
}

/// Normalizes common placeholder DMI strings ("To be filled by O.E.M.", "None", "Default string", etc.) to "".
pub fn normalizeDmiValue(raw: []const u8): []const u8 {
    const s = trimSpaces(raw);
    if (s.len == 0) return "";
    if (eqlIgnoreCase(s, "none") or
        eqlIgnoreCase(s, "n/a") or
        eqlIgnoreCase(s, "unknown") or
        eqlIgnoreCase(s, "not specified") or
        eqlIgnoreCase(s, "not available") or
        eqlIgnoreCase(s, "default string") or
        eqlIgnoreCase(s, "system manufacturer") or
        eqlIgnoreCase(s, "system product name") or
        eqlIgnoreCase(s, "system version") or
        eqlIgnoreCase(s, "system serial number") or
        eqlIgnoreCase(s, "base board serial number") or
        eqlIgnoreCase(s, "chassis serial number") or
        eqlIgnoreCase(s, "asset tag") or
        startsWithIgnoreCase(s, "to be filled by"))
    {
        return "";
    }
    return s;
}

/// Formats a byte count into human-readable string (e.g., "16.00 GiB").
pub fn formatBytes(bytes: u64, out: []u8): []const u8 {
    const f: f64 = @floatFromInt(bytes);
    if (bytes >= 1024 * 1024 * 1024 * 1024) {
        return std.fmt.bufPrint(out, "{d:.2} TiB", .{f / (1024.0 * 1024.0 * 1024.0 * 1024.0)}) catch "";
    }
    if (bytes >= 1024 * 1024 * 1024) {
        return std.fmt.bufPrint(out, "{d:.2} GiB", .{f / (1024.0 * 1024.0 * 1024.0)}) catch "";
    }
    if (bytes >= 1024 * 1024) {
        return std.fmt.bufPrint(out, "{d:.2} MiB", .{f / (1024.0 * 1024.0)}) catch "";
    }
    if (bytes >= 1024) {
        return std.fmt.bufPrint(out, "{d:.2} KiB", .{f / 1024.0}) catch "";
    }
    return std.fmt.bufPrint(out, "{d} B", .{bytes}) catch "";
}
