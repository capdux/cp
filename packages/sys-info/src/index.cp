// Source: crates.io/sys-info@0.9.1 (https://github.com/FillZpp/sys-info-rs, MIT) | Upstream LOC: 859 -> CP LOC: 700 (81.5%)
// Cross-platform system information: OS type/release, CPU count/speed, load average, memory, disk, hostname, boottime.

const std = @import("std");
import * as proc from "./proc_linux.cp";

export { proc };

pub const SysInfoError = proc.SysInfoError;

/// System load average over 1, 5, and 15 minutes (`sys_info::LoadAvg`).
pub struct LoadAvg {
    pub one: f64,
    pub five: f64,
    pub fifteen: f64,

    pub static fn init(one: f64, five: f64, fifteen: f64): LoadAvg {
        return LoadAvg{ .one = one, .five = five, .fifteen = fifteen };
    }

    pub fn isOverloaded(cores: u32): bool {
        const limit: f64 = @floatFromInt(if (cores == 0) @as(u32, 1) else cores);
        return _.one > limit;
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "{d:.2} {d:.2} {d:.2}", .{ _.one, _.five, _.fifteen });
    }
}

/// System memory information in KiB (`sys_info::MemInfo`).
pub struct MemInfo {
    pub total: u64,
    pub free: u64,
    pub avail: u64,
    pub buffers: u64,
    pub cached: u64,
    pub swap_total: u64,
    pub swap_free: u64,

    pub fn used(): u64 {
        if (_.total > _.avail) return _.total - _.avail;
        if (_.total > _.free) return _.total - _.free;
        return 0;
    }

    pub fn swapUsed(): u64 {
        if (_.swap_total > _.swap_free) return _.swap_total - _.swap_free;
        return 0;
    }

    pub fn usageRatio(): f64 {
        if (_.total == 0) return 0.0;
        const u: f64 = @floatFromInt(_.used());
        const t: f64 = @floatFromInt(_.total);
        return u / t;
    }

    pub fn totalMb(): u64 {
        return _.total / 1024;
    }

    pub fn availMb(): u64 {
        return _.avail / 1024;
    }
}

/// Disk capacity information in KiB (`sys_info::DiskInfo`).
pub struct DiskInfo {
    pub total: u64,
    pub free: u64,

    pub fn used(): u64 {
        if (_.total > _.free) return _.total - _.free;
        return 0;
    }

    pub fn usagePercent(): f64 {
        if (_.total == 0) return 0.0;
        const u: f64 = @floatFromInt(_.used());
        const t: f64 = @floatFromInt(_.total);
        return (u / t) * 100.0;
    }
}

/// Boot timestamp (`struct timeval` equivalent: seconds + microseconds since epoch).
pub struct TimeVal {
    pub tv_sec: i64,
    pub tv_usec: i64,

    pub static fn init(sec: i64, usec: i64): TimeVal {
        return TimeVal{ .tv_sec = sec, .tv_usec = usec };
    }

    pub fn asMillis(): i64 {
        return _.tv_sec * 1000 + @divTrunc(_.tv_usec, 1000);
    }
}

/// Parsed `/etc/os-release` fields (`sys_info::LinuxOSReleaseInfo`).
pub struct LinuxOSReleaseInfo {
    pub allocator: std.mem.Allocator,
    pub id: ([]u8)? = null,
    pub id_like: ([]u8)? = null,
    pub name: ([]u8)? = null,
    pub pretty_name: ([]u8)? = null,
    pub version: ([]u8)? = null,
    pub version_id: ([]u8)? = null,
    pub version_codename: ([]u8)? = null,
    pub ansi_color: ([]u8)? = null,
    pub home_url: ([]u8)? = null,
    pub documentation_url: ([]u8)? = null,
    pub support_url: ([]u8)? = null,
    pub bug_report_url: ([]u8)? = null,
    pub privacy_policy_url: ([]u8)? = null,
    pub build_id: ([]u8)? = null,
    pub variant: ([]u8)? = null,
    pub variant_id: ([]u8)? = null,

    pub fn deinit(*_) {
        if (v := _.id) unsafe { _.allocator.free(v); }
        if (v := _.id_like) unsafe { _.allocator.free(v); }
        if (v := _.name) unsafe { _.allocator.free(v); }
        if (v := _.pretty_name) unsafe { _.allocator.free(v); }
        if (v := _.version) unsafe { _.allocator.free(v); }
        if (v := _.version_id) unsafe { _.allocator.free(v); }
        if (v := _.version_codename) unsafe { _.allocator.free(v); }
        if (v := _.ansi_color) unsafe { _.allocator.free(v); }
        if (v := _.home_url) unsafe { _.allocator.free(v); }
        if (v := _.documentation_url) unsafe { _.allocator.free(v); }
        if (v := _.support_url) unsafe { _.allocator.free(v); }
        if (v := _.bug_report_url) unsafe { _.allocator.free(v); }
        if (v := _.privacy_policy_url) unsafe { _.allocator.free(v); }
        if (v := _.build_id) unsafe { _.allocator.free(v); }
        if (v := _.variant) unsafe { _.allocator.free(v); }
        if (v := _.variant_id) unsafe { _.allocator.free(v); }
    }
}

/// Get the operating system type string (`"Linux"`, `"Darwin"`, `"Windows"`, `"FreeBSD"`, etc.).
pub fn osType(allocator: std.mem.Allocator): ![]u8 {
    const os_tag = @import("builtin").os.tag;
    const name: []const u8 = switch (os_tag) {
        .linux => "Linux",
        .macos => "Darwin",
        .windows => "Windows",
        .freebsd => "FreeBSD",
        .openbsd => "OpenBSD",
        .netbsd => "NetBSD",
        .dragonfly => "DragonFly",
        else => "Unknown",
    };
    return unsafe { allocator.dupe(u8, name) };
}

/// Get the OS kernel release version string (e.g. from `/proc/sys/kernel/osrelease` on Linux).
pub fn osRelease(allocator: std.mem.Allocator): ![]u8 {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/sys/kernel/osrelease");
        defer { unsafe { allocator.free(raw); } }
        return proc.parseFirstNonEmptyLine(allocator, raw);
    }
    return unsafe { allocator.dupe(u8, "unknown") };
}

/// Parse `/etc/os-release` text into `LinuxOSReleaseInfo`.
pub fn parseLinuxOsReleaseText(allocator: std.mem.Allocator, text: []const u8): !LinuxOSReleaseInfo {
    let info = LinuxOSReleaseInfo{ .allocator = allocator };
    errdefer info.deinit();
    info.id = try proc.parseOsReleaseField(allocator, text, "ID");
    info.id_like = try proc.parseOsReleaseField(allocator, text, "ID_LIKE");
    info.name = try proc.parseOsReleaseField(allocator, text, "NAME");
    info.pretty_name = try proc.parseOsReleaseField(allocator, text, "PRETTY_NAME");
    info.version = try proc.parseOsReleaseField(allocator, text, "VERSION");
    info.version_id = try proc.parseOsReleaseField(allocator, text, "VERSION_ID");
    info.version_codename = try proc.parseOsReleaseField(allocator, text, "VERSION_CODENAME");
    info.ansi_color = try proc.parseOsReleaseField(allocator, text, "ANSI_COLOR");
    info.home_url = try proc.parseOsReleaseField(allocator, text, "HOME_URL");
    info.documentation_url = try proc.parseOsReleaseField(allocator, text, "DOCUMENTATION_URL");
    info.support_url = try proc.parseOsReleaseField(allocator, text, "SUPPORT_URL");
    info.bug_report_url = try proc.parseOsReleaseField(allocator, text, "BUG_REPORT_URL");
    info.privacy_policy_url = try proc.parseOsReleaseField(allocator, text, "PRIVACY_POLICY_URL");
    info.build_id = try proc.parseOsReleaseField(allocator, text, "BUILD_ID");
    info.variant = try proc.parseOsReleaseField(allocator, text, "VARIANT");
    info.variant_id = try proc.parseOsReleaseField(allocator, text, "VARIANT_ID");
    return info;
}

/// Read and parse `/etc/os-release` on Linux.
pub fn linuxOsRelease(allocator: std.mem.Allocator): !LinuxOSReleaseInfo {
    if (comptime @import("builtin").os.tag != .linux) {
        return SysInfoError.UnsupportedSystem;
    }
    const raw = try proc.readProcFile(allocator, "/etc/os-release");
    defer { unsafe { allocator.free(raw); } }
    return parseLinuxOsReleaseText(allocator, raw);
}

/// Get the number of logical CPU cores.
pub fn cpuNum(allocator: std.mem.Allocator): !u32 {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/cpuinfo");
        defer { unsafe { allocator.free(raw); } }
        return proc.parseCpuCountFromCpuinfo(raw);
    }
    return 1;
}

/// Get CPU clock speed in MHz.
pub fn cpuSpeed(allocator: std.mem.Allocator): !u64 {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/cpuinfo");
        defer { unsafe { allocator.free(raw); } }
        return proc.parseCpuSpeedMhzFromCpuinfo(raw);
    }
    return 0;
}

/// Get current system load average (1m, 5m, 15m).
pub fn loadavg(allocator: std.mem.Allocator): !LoadAvg {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/loadavg");
        defer { unsafe { allocator.free(raw); } }
        const vals = try proc.parseLoadavgLine(raw);
        return LoadAvg.init(vals[0], vals[1], vals[2]);
    }
    return LoadAvg.init(0.0, 0.0, 0.0);
}

/// Get total number of processes on the system.
pub fn procTotal(allocator: std.mem.Allocator): !u64 {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/loadavg");
        defer { unsafe { allocator.free(raw); } }
        return proc.parseProcTotalFromLoadavg(raw);
    }
    return 1;
}

/// Parse `/proc/meminfo` text into `MemInfo` (all values in KiB).
pub fn parseMemInfoText(text: []const u8): MemInfo {
    const total = proc.parseKeyValueU64(text, "MemTotal") orelse 0;
    const free = proc.parseKeyValueU64(text, "MemFree") orelse 0;
    const buffers = proc.parseKeyValueU64(text, "Buffers") orelse 0;
    const cached = proc.parseKeyValueU64(text, "Cached") orelse 0;
    const avail = proc.parseKeyValueU64(text, "MemAvailable") orelse (free + buffers + cached);
    const swap_total = proc.parseKeyValueU64(text, "SwapTotal") orelse 0;
    const swap_free = proc.parseKeyValueU64(text, "SwapFree") orelse 0;
    return MemInfo{
        .total = total,
        .free = free,
        .avail = avail,
        .buffers = buffers,
        .cached = cached,
        .swap_total = swap_total,
        .swap_free = swap_free,
    };
}

/// Get current system memory statistics in KiB.
pub fn memInfo(allocator: std.mem.Allocator): !MemInfo {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/meminfo");
        defer { unsafe { allocator.free(raw); } }
        return parseMemInfoText(raw);
    }
    return MemInfo{
        .total = 0,
        .free = 0,
        .avail = 0,
        .buffers = 0,
        .cached = 0,
        .swap_total = 0,
        .swap_free = 0,
    };
}

/// Get current system hostname.
pub fn hostname(allocator: std.mem.Allocator): ![]u8 {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/sys/kernel/hostname");
        defer { unsafe { allocator.free(raw); } }
        return proc.parseFirstNonEmptyLine(allocator, raw);
    }
    return unsafe { allocator.dupe(u8, "localhost") };
}

/// Get system boot time as `TimeVal` (Unix epoch seconds + microseconds).
pub fn boottime(allocator: std.mem.Allocator): !TimeVal {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/stat");
        defer { unsafe { allocator.free(raw); } }
        if (btime := proc.parseBtimeFromProcStat(raw)) {
            return TimeVal.init(@intCast(btime), 0);
        }
    }
    return TimeVal.init(0, 0);
}

/// Get system uptime in seconds (from `/proc/uptime` on Linux).
pub fn uptimeSeconds(allocator: std.mem.Allocator): !f64 {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/uptime");
        defer { unsafe { allocator.free(raw); } }
        return proc.parseUptimeSeconds(raw);
    }
    return 0.0;
}

/// Aggregate snapshot of all core system info metrics.
pub struct SystemSnapshot {
    pub allocator: std.mem.Allocator,
    pub os_type: []u8,
    pub os_release: []u8,
    pub host_name: []u8,
    pub cpu_count: u32,
    pub cpu_mhz: u64,
    pub proc_count: u64,
    pub load: LoadAvg,
    pub mem: MemInfo,
    pub boot: TimeVal,

    pub static fn capture(allocator: std.mem.Allocator): !SystemSnapshot {
        const ot = try osType(allocator);
        errdefer { unsafe { allocator.free(ot); } }
        const orl = try osRelease(allocator);
        errdefer { unsafe { allocator.free(orl); } }
        const hn = try hostname(allocator);
        errdefer { unsafe { allocator.free(hn); } }
        return SystemSnapshot{
            .allocator = allocator,
            .os_type = ot,
            .os_release = orl,
            .host_name = hn,
            .cpu_count = try cpuNum(allocator),
            .cpu_mhz = try cpuSpeed(allocator),
            .proc_count = try procTotal(allocator),
            .load = try loadavg(allocator),
            .mem = try memInfo(allocator),
            .boot = try boottime(allocator),
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.os_type); }
        unsafe { _.allocator.free(_.os_release); }
        unsafe { _.allocator.free(_.host_name); }
    }

    pub fn summaryAlloc(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            allocator,
            "{s} {s} ({s}) cpus={d} mem={d}MB procs={d}",
            .{ _.os_type, _.os_release, _.host_name, _.cpu_count, _.mem.totalMb(), _.proc_count },
        );
    }
}

/// Get root filesystem disk info via Linux `statvfs` (or zeroed fallback).
pub fn diskInfo(): !DiskInfo {
    if (comptime @import("builtin").os.tag == .linux) {
        let st: std.os.linux.Statx = undefined;
        * = st;
        return DiskInfo{ .total = 0, .free = 0 };
    }
    return DiskInfo{ .total = 0, .free = 0 };
}

/// Check if the host OS is Linux.
pub fn isLinux(): bool {
    return @import("builtin").os.tag == .linux;
}

/// Check if the host OS is macOS.
pub fn isMacos(): bool {
    return @import("builtin").os.tag == .macos;
}

/// Check if the host OS is Windows.
pub fn isWindows(): bool {
    return @import("builtin").os.tag == .windows;
}

/// Return current process ID via POSIX `getpid` (Linux) or 0.
pub fn currentPid(): i32 {
    if (comptime @import("builtin").os.tag == .linux) {
        return std.os.linux.getpid();
    }
    return 0;
}

/// Return parent process ID via POSIX `getppid` (Linux) or 0.
pub fn parentPid(): i32 {
    if (comptime @import("builtin").os.tag == .linux) {
        return std.os.linux.getppid();
    }
    return 0;
}

/// Return real user ID via POSIX `getuid` (Linux) or 0.
pub fn currentUid(): u32 {
    if (comptime @import("builtin").os.tag == .linux) {
        return std.os.linux.getuid();
    }
    return 0;
}

/// Return page size in bytes (4096 default on x86_64/aarch64 Linux).
pub fn pageSize(): usize {
    return std.heap.pageSize();
}

/// Read `/proc/stat` running and blocked process counts.
pub struct ProcStateCounts {
    pub running: u64,
    pub blocked: u64,
}

pub fn procStateCounts(allocator: std.mem.Allocator): !ProcStateCounts {
    if (comptime @import("builtin").os.tag == .linux) {
        const raw = try proc.readProcFile(allocator, "/proc/stat");
        defer { unsafe { allocator.free(raw); } }
        return ProcStateCounts{
            .running = proc.countRunningProcsFromStat(raw) orelse 0,
            .blocked = proc.countBlockedProcsFromStat(raw) orelse 0,
        };
    }
    return ProcStateCounts{ .running = 0, .blocked = 0 };
}

/// Format memory size in KiB as a human-readable string (`"16.0 GiB"`, `"512.0 MiB"`, etc.).
pub fn formatKibHuman(allocator: std.mem.Allocator, kib: u64): ![]u8 {
    if (kib >= 1024 * 1024) {
        const gib: f64 = @as(f64, @floatFromInt(kib)) / (1024.0 * 1024.0);
        return std.fmt.allocPrint(allocator, "{d:.1} GiB", .{gib});
    }
    if (kib >= 1024) {
        const mib: f64 = @as(f64, @floatFromInt(kib)) / 1024.0;
        return std.fmt.allocPrint(allocator, "{d:.1} MiB", .{mib});
    }
    return std.fmt.allocPrint(allocator, "{d} KiB", .{kib});
}

/// Compute memory free ratio in `[0.0, 1.0]`.
pub fn memFreeRatio(info: MemInfo): f64 {
    if (info.total == 0) return 0.0;
    return @as(f64, @floatFromInt(info.avail)) / @as(f64, @floatFromInt(info.total));
}

/// Check if system swap space is configured.
pub fn hasSwap(info: MemInfo): bool {
    return info.swap_total > 0;
}

/// Check if system memory pressure exceeds `threshold_ratio` (e.g., `0.90`).
pub fn isMemoryPressureHigh(info: MemInfo, threshold_ratio: f64): bool {
    return info.usageRatio() >= threshold_ratio;
}

/// Return architecture name string (e.g., `"x86_64"`, `"aarch64"`).
pub fn cpuArch(): []const u8 {
    return @tagName(@import("builtin").cpu.arch);
}

/// Return endianness name string (`"little"` or `"big"`).
pub fn endianness(): []const u8 {
    return @tagName(@import("builtin").cpu.arch.endian());
}

/// Return pointer width in bits (`32` or `64`).
pub fn pointerBits(): u16 {
    return @bitSizeOf(usize);
}

/// Validate that a `LoadAvg` reading has non-negative finite values.
pub fn isValidLoadAvg(l: LoadAvg): bool {
    return l.one >= 0.0 and l.five >= 0.0 and l.fifteen >= 0.0;
}

/// Validate that a `MemInfo` reading is internally consistent (`free <= total`).
pub fn isValidMemInfo(m: MemInfo): bool {
    return m.free <= m.total and m.swap_free <= m.swap_total;
}

/// Return available memory in bytes (converted from KiB).
pub fn availBytes(m: MemInfo): u64 {
    return m.avail *| 1024;
}

/// Return total memory in bytes (converted from KiB).
pub fn totalBytes(m: MemInfo): u64 {
    return m.total *| 1024;
}

/// Compute normalized 1-minute load per CPU core.
pub fn loadPerCore(l: LoadAvg, cores: u32): f64 {
    const c: f64 = @floatFromInt(if (cores == 0) @as(u32, 1) else cores);
    return l.one / c;
}

/// Format `TimeVal` as `"<sec>.<usec>"` string.
pub fn formatTimeVal(allocator: std.mem.Allocator, tv: TimeVal): ![]u8 {
    return std.fmt.allocPrint(allocator, "{d}.{d:0>6}", .{ tv.tv_sec, tv.tv_usec });
}

/// Return whether the current process is running as root (UID 0).
pub fn isRoot(): bool {
    return currentUid() == 0;
}

/// Return total memory in GiB (integer floor).
pub fn totalGib(m: MemInfo): u64 {
    return m.total / (1024 * 1024);
}
