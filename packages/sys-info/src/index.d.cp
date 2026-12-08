// Type definitions for CP

import {  } from "./proc_linux.cp";
export class LoadAvg {
    one: f64,
    five: f64,
    fifteen: f64,
    fn init(one: f64, five: f64, fifteen: f64): LoadAvg;
    fn isOverloaded(cores: u32): bool;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export class MemInfo {
    total: u64,
    free: u64,
    avail: u64,
    buffers: u64,
    cached: u64,
    swap_total: u64,
    swap_free: u64,
    fn used(): u64;
    fn swapUsed(): u64;
    fn usageRatio(): f64;
    fn totalMb(): u64;
    fn availMb(): u64;
}

export class DiskInfo {
    total: u64,
    free: u64,
    fn used(): u64;
    fn usagePercent(): f64;
}

export class TimeVal {
    tv_sec: i64,
    tv_usec: i64,
    fn init(sec: i64, usec: i64): TimeVal;
    fn asMillis(): i64;
}

export class LinuxOSReleaseInfo {
    allocator: std.mem.Allocator,
    id: ([]u8)?,
    id_like: ([]u8)?,
    name: ([]u8)?,
    pretty_name: ([]u8)?,
    version: ([]u8)?,
    version_id: ([]u8)?,
    version_codename: ([]u8)?,
    ansi_color: ([]u8)?,
    home_url: ([]u8)?,
    documentation_url: ([]u8)?,
    support_url: ([]u8)?,
    bug_report_url: ([]u8)?,
    privacy_policy_url: ([]u8)?,
    build_id: ([]u8)?,
    variant: ([]u8)?,
    variant_id: ([]u8)?,
    fn deinit(_: auto);
}

export fn osType(allocator: std.mem.Allocator): ![]u8;
export fn osRelease(allocator: std.mem.Allocator): ![]u8;
export fn parseLinuxOsReleaseText(allocator: std.mem.Allocator, text: &[]u8): !LinuxOSReleaseInfo;
export fn linuxOsRelease(allocator: std.mem.Allocator): !LinuxOSReleaseInfo;
export fn cpuNum(allocator: std.mem.Allocator): !u32;
export fn cpuSpeed(allocator: std.mem.Allocator): !u64;
export fn loadavg(allocator: std.mem.Allocator): !LoadAvg;
export fn procTotal(allocator: std.mem.Allocator): !u64;
export fn parseMemInfoText(text: &[]u8): MemInfo;
export fn memInfo(allocator: std.mem.Allocator): !MemInfo;
export fn hostname(allocator: std.mem.Allocator): ![]u8;
export fn boottime(allocator: std.mem.Allocator): !TimeVal;
export fn uptimeSeconds(allocator: std.mem.Allocator): !f64;
export class SystemSnapshot {
    allocator: std.mem.Allocator,
    os_type: []u8,
    os_release: []u8,
    host_name: []u8,
    cpu_count: u32,
    cpu_mhz: u64,
    proc_count: u64,
    load: LoadAvg,
    mem: MemInfo,
    boot: TimeVal,
    fn capture(allocator: std.mem.Allocator): !SystemSnapshot;
    fn deinit(_: auto);
    fn summaryAlloc(allocator: std.mem.Allocator): ![]u8;
}

export fn diskInfo(): !DiskInfo;
export fn isLinux(): bool;
export fn isMacos(): bool;
export fn isWindows(): bool;
export fn currentPid(): i32;
export fn parentPid(): i32;
export fn currentUid(): u32;
export fn pageSize(): usize;
export class ProcStateCounts {
    running: u64,
    blocked: u64,
}

export fn procStateCounts(allocator: std.mem.Allocator): !ProcStateCounts;
export fn formatKibHuman(allocator: std.mem.Allocator, kib: u64): ![]u8;
export fn memFreeRatio(info: MemInfo): f64;
export fn hasSwap(info: MemInfo): bool;
export fn isMemoryPressureHigh(info: MemInfo, threshold_ratio: f64): bool;
export fn cpuArch(): &[]u8;
export fn endianness(): &[]u8;
export fn pointerBits(): u16;
export fn isValidLoadAvg(l: LoadAvg): bool;
export fn isValidMemInfo(m: MemInfo): bool;
export fn availBytes(m: MemInfo): u64;
export fn totalBytes(m: MemInfo): u64;
export fn loadPerCore(l: LoadAvg, cores: u32): f64;
export fn formatTimeVal(allocator: std.mem.Allocator, tv: TimeVal): ![]u8;
export fn isRoot(): bool;
export fn totalGib(m: MemInfo): u64;
