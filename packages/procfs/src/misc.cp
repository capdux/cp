// Top-level /proc/* parsers and live readers: loadavg, uptime, stat, cpuinfo, meminfo,
// vmstat, mounts, partitions, swaps, diskstats, modules, cmdline, locks, pressure,
// cgroups, crypto, iomem, devices, filesystems, kpagecount, kpageflags.
// Port of crates.io/procfs@0.18.0 src/{lib,cgroups,crypto,iomem,kpagecount,kpageflags}.rs.

const std = @import("std");
const builtin = @import("builtin");
import { bytesEq, findByteInBytes, startsWithBytes } from "cap:bin";
import {
    ProcError, readProcFile, openProcReadonlyFd, trimAscii, stripPrefix,
    parseDecU64, parseDecI64, parseDecU32, parseDecI32, parseHexU64,
    parseFloat64, parseFloat32, nextToken, nextLine,
} from "./error.cp";

pub struct LoadAverage {
    one: f32, five: f32, fifteen: f32, cur: u32, max: u32, latest_pid: i32,

    pub static fn current(alloc: std.mem.Allocator): !LoadAverage {
        const raw = try readProcFile(alloc, "/proc/loadavg", 4096);
        defer { unsafe { alloc.free(raw); } }
        return try LoadAverage.parse(raw);
    }
    pub static fn parse(content: []const u8): !LoadAverage {
        let c: usize = 0;
        const t1 = nextToken(content, &c) ?? return ProcError.ParseError;
        const t5 = nextToken(content, &c) ?? return ProcError.ParseError;
        const t15 = nextToken(content, &c) ?? return ProcError.ParseError;
        const cur_max = nextToken(content, &c) ?? return ProcError.ParseError;
        const pid_tok = nextToken(content, &c) ?? return ProcError.ParseError;
        const slash = findByteInBytes(cur_max, '/', 0) ?? return ProcError.ParseError;
        return LoadAverage {
            one: try parseFloat32(t1), five: try parseFloat32(t5), fifteen: try parseFloat32(t15),
            cur: try parseDecU32(cur_max[0..slash]), max: try parseDecU32(cur_max[slash + 1 .. cur_max.len]),
            latest_pid: try parseDecI32(pid_tok),
        };
    }
}

pub struct Uptime {
    uptime: f64, idle: f64,

    pub static fn current(alloc: std.mem.Allocator): !Uptime {
        const raw = try readProcFile(alloc, "/proc/uptime", 4096);
        defer { unsafe { alloc.free(raw); } }
        return try Uptime.parse(raw);
    }
    pub static fn parse(content: []const u8): !Uptime {
        let c: usize = 0;
        const t_up = nextToken(content, &c) ?? return ProcError.ParseError;
        const t_idle = nextToken(content, &c) ?? return ProcError.ParseError;
        return Uptime { uptime: try parseFloat64(t_up), idle: try parseFloat64(t_idle) };
    }
    pub fn uptimeSecs(): u64 { return if (_.uptime <= 0.0) 0 else @as(u64, @intFromFloat(_.uptime)); }
}

pub struct CpuTime {
    user: u64, nice: u64, system: u64, idle: u64,
    iowait: u64?, irq: u64?, softirq: u64?, steal: u64?, guest: u64?, guest_nice: u64?,

    pub static fn parseFields(fields: []const u8): !CpuTime {
        let c: usize = 0;
        return CpuTime {
            user: try parseDecU64(nextToken(fields, &c) ?? return ProcError.ParseError),
            nice: try parseDecU64(nextToken(fields, &c) ?? return ProcError.ParseError),
            system: try parseDecU64(nextToken(fields, &c) ?? return ProcError.ParseError),
            idle: try parseDecU64(nextToken(fields, &c) ?? return ProcError.ParseError),
            iowait: if (t := nextToken(fields, &c)) try parseDecU64(t) else null,
            irq: if (t := nextToken(fields, &c)) try parseDecU64(t) else null,
            softirq: if (t := nextToken(fields, &c)) try parseDecU64(t) else null,
            steal: if (t := nextToken(fields, &c)) try parseDecU64(t) else null,
            guest: if (t := nextToken(fields, &c)) try parseDecU64(t) else null,
            guest_nice: if (t := nextToken(fields, &c)) try parseDecU64(t) else null,
        };
    }
    pub fn totalTicks(): u64 {
        return _.user + _.nice + _.system + _.idle + (_.iowait ?? 0) + (_.irq ?? 0) + (_.softirq ?? 0) + (_.steal ?? 0);
    }
}

pub struct KernelStats {
    total: CpuTime, cpu_time: []CpuTime, ctxt: u64, btime: u64, processes: u64,
    procs_running: u32?, procs_blocked: u32?,

    pub static fn current(alloc: std.mem.Allocator): !KernelStats {
        const raw = try readProcFile(alloc, "/proc/stat", 1024 * 1024);
        defer { unsafe { alloc.free(raw); } }
        return try KernelStats.parse(alloc, raw);
    }
    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): !KernelStats {
        let total_opt: CpuTime? = null;
        let cpus: std.ArrayList(CpuTime) = .empty;
        errdefer cpus.deinit(alloc);
        let ctxt: u64 = 0;
        let btime: u64 = 0;
        let processes: u64 = 0;
        let procs_running: u32? = null;
        let procs_blocked: u32? = null;
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) continue;
            let c: usize = 0;
            const label = nextToken(trimmed, &c) ?? continue;
            const rest = trimmed[c..trimmed.len];
            if (bytesEq(label, "cpu")) { total_opt = try CpuTime.parseFields(rest); }
            else if (startsWithBytes(label, "cpu") && label.len > 3) { try cpus.append(alloc, try CpuTime.parseFields(rest)); }
            else if (bytesEq(label, "ctxt")) { ctxt = try parseDecU64(rest); }
            else if (bytesEq(label, "btime")) { btime = try parseDecU64(rest); }
            else if (bytesEq(label, "processes")) { processes = try parseDecU64(rest); }
            else if (bytesEq(label, "procs_running")) { procs_running = try parseDecU32(rest); }
            else if (bytesEq(label, "procs_blocked")) { procs_blocked = try parseDecU32(rest); }
        }
        return KernelStats {
            total: total_opt ?? return ProcError.ParseError, cpu_time: try cpus.toOwnedSlice(alloc),
            ctxt: ctxt, btime: btime, processes: processes, procs_running: procs_running, procs_blocked: procs_blocked,
        };
    }
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.cpu_time); } }
}

pub struct CpuField {
    key: []u8, value: []u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.key); } unsafe { alloc.free(_.value); } }
}

pub struct CpuCoreInfo {
    fields: []CpuField,
    pub fn get(key: []const u8): ([]const u8)? {
        for (f of _.fields) { if (bytesEq(f.key, key)) return f.value; }
        return null;
    }
    pub fn deinit(alloc: std.mem.Allocator) { for (f of _.fields) f.deinit(alloc); unsafe { alloc.free(_.fields); } }
}

pub struct CpuInfo {
    cores: []CpuCoreInfo,

    pub static fn current(alloc: std.mem.Allocator): !CpuInfo {
        const raw = try readProcFile(alloc, "/proc/cpuinfo", 4 * 1024 * 1024);
        defer { unsafe { alloc.free(raw); } }
        return try CpuInfo.parse(alloc, raw);
    }
    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): !CpuInfo {
        let cores_list: std.ArrayList(CpuCoreInfo) = .empty;
        errdefer { for (core of cores_list.items) core.deinit(alloc); cores_list.deinit(alloc); }
        let cur_fields: std.ArrayList(CpuField) = .empty;
        errdefer { for (f of cur_fields.items) f.deinit(alloc); cur_fields.deinit(alloc); }
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            if (trimAscii(line).len == 0) {
                if (cur_fields.items.len > 0) { try cores_list.append(alloc, CpuCoreInfo { fields: try cur_fields.toOwnedSlice(alloc) }); }
                continue;
            }
            const colon = findByteInBytes(line, ':', 0) ?? continue;
            const k_o = try unsafe { alloc.dupe(u8, trimAscii(line[0..colon])) }; errdefer unsafe { alloc.free(k_o); }
            const v_o = try unsafe { alloc.dupe(u8, trimAscii(line[colon + 1 .. line.len])) }; errdefer unsafe { alloc.free(v_o); }
            try cur_fields.append(alloc, CpuField { key: k_o, value: v_o });
        }
        if (cur_fields.items.len > 0) { try cores_list.append(alloc, CpuCoreInfo { fields: try cur_fields.toOwnedSlice(alloc) }); }
        else { cur_fields.deinit(alloc); }
        return CpuInfo { cores: try cores_list.toOwnedSlice(alloc) };
    }
    pub fn numCores(): usize { return _.cores.len; }
    pub fn getField(core_num: usize, key: []const u8): ([]const u8)? { return if (core_num < _.cores.len) _.cores[core_num].get(key) else null; }
    pub fn modelName(core_num: usize): ([]const u8)? { return _.getField(core_num, "model name"); }
    pub fn vendorId(core_num: usize): ([]const u8)? { return _.getField(core_num, "vendor_id"); }
    pub fn physicalId(core_num: usize): u32? { const s = _.getField(core_num, "physical id") ?? return null; return parseDecU32(s) catch null; }
    pub fn flags(core_num: usize): ([]const u8)? { return _.getField(core_num, "flags"); }
    pub fn deinit(alloc: std.mem.Allocator) { for (core of _.cores) core.deinit(alloc); unsafe { alloc.free(_.cores); } }
}

pub struct Meminfo {
    mem_total: u64 = 0, mem_free: u64 = 0, mem_available: u64? = null,
    buffers: u64 = 0, cached: u64 = 0, swap_cached: u64 = 0,
    active: u64 = 0, inactive: u64 = 0, active_anon: u64? = null, inactive_anon: u64? = null,
    active_file: u64? = null, inactive_file: u64? = null, unevictable: u64? = null, mlocked: u64? = null,
    swap_total: u64 = 0, swap_free: u64 = 0, dirty: u64 = 0, writeback: u64 = 0,
    anon_pages: u64? = null, mapped: u64 = 0, shmem: u64? = null, slab: u64 = 0,
    s_reclaimable: u64? = null, s_unreclaim: u64? = null, kernel_stack: u64? = null, page_tables: u64? = null,
    nfs_unstable: u64? = null, bounce: u64? = null, writeback_tmp: u64? = null,
    commit_limit: u64? = null, committed_as: u64 = 0, vmalloc_total: u64 = 0, vmalloc_used: u64 = 0, vmalloc_chunk: u64 = 0,
    hardware_corrupted: u64? = null, anon_hugepages: u64? = null, shmem_hugepages: u64? = null, shmem_pmd_mapped: u64? = null,
    cma_total: u64? = null, cma_free: u64? = null, hugepages_total: u64? = null, hugepages_free: u64? = null,
    hugepages_rsvd: u64? = null, hugepages_surp: u64? = null, hugepagesize: u64? = null,
    direct_map_4k: u64? = null, direct_map_2m: u64? = null, direct_map_1g: u64? = null,

    pub static fn current(alloc: std.mem.Allocator): !Meminfo {
        const raw = try readProcFile(alloc, "/proc/meminfo", 256 * 1024);
        defer { unsafe { alloc.free(raw); } }
        return try Meminfo.parse(raw);
    }
    pub static fn parse(content: []const u8): !Meminfo {
        let m = Meminfo {};
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            const colon = findByteInBytes(line, ':', 0) ?? continue;
            const key = trimAscii(line[0..colon]);
            const rest = line[colon + 1 .. line.len];
            let c: usize = 0;
            const val_tok = nextToken(rest, &c) ?? continue;
            const unit_tok = nextToken(rest, &c);
            const raw_val = parseDecU64(val_tok) catch continue;
            const val = if (u := unit_tok) (if (bytesEq(u, "kB")) raw_val * 1024 else raw_val) else raw_val;

            if (bytesEq(key, "MemTotal")) { m.mem_total = val; }
            else if (bytesEq(key, "MemFree")) { m.mem_free = val; }
            else if (bytesEq(key, "MemAvailable")) { m.mem_available = val; }
            else if (bytesEq(key, "Buffers")) { m.buffers = val; }
            else if (bytesEq(key, "Cached")) { m.cached = val; }
            else if (bytesEq(key, "SwapCached")) { m.swap_cached = val; }
            else if (bytesEq(key, "Active")) { m.active = val; }
            else if (bytesEq(key, "Inactive")) { m.inactive = val; }
            else if (bytesEq(key, "Active(anon)")) { m.active_anon = val; }
            else if (bytesEq(key, "Inactive(anon)")) { m.inactive_anon = val; }
            else if (bytesEq(key, "Active(file)")) { m.active_file = val; }
            else if (bytesEq(key, "Inactive(file)")) { m.inactive_file = val; }
            else if (bytesEq(key, "Unevictable")) { m.unevictable = val; }
            else if (bytesEq(key, "Mlocked")) { m.mlocked = val; }
            else if (bytesEq(key, "SwapTotal")) { m.swap_total = val; }
            else if (bytesEq(key, "SwapFree")) { m.swap_free = val; }
            else if (bytesEq(key, "Dirty")) { m.dirty = val; }
            else if (bytesEq(key, "Writeback")) { m.writeback = val; }
            else if (bytesEq(key, "AnonPages")) { m.anon_pages = val; }
            else if (bytesEq(key, "Mapped")) { m.mapped = val; }
            else if (bytesEq(key, "Shmem")) { m.shmem = val; }
            else if (bytesEq(key, "Slab")) { m.slab = val; }
            else if (bytesEq(key, "SReclaimable")) { m.s_reclaimable = val; }
            else if (bytesEq(key, "SUnreclaim")) { m.s_unreclaim = val; }
            else if (bytesEq(key, "KernelStack")) { m.kernel_stack = val; }
            else if (bytesEq(key, "PageTables")) { m.page_tables = val; }
            else if (bytesEq(key, "NFS_Unstable")) { m.nfs_unstable = val; }
            else if (bytesEq(key, "Bounce")) { m.bounce = val; }
            else if (bytesEq(key, "WritebackTmp")) { m.writeback_tmp = val; }
            else if (bytesEq(key, "CommitLimit")) { m.commit_limit = val; }
            else if (bytesEq(key, "Committed_AS")) { m.committed_as = val; }
            else if (bytesEq(key, "VmallocTotal")) { m.vmalloc_total = val; }
            else if (bytesEq(key, "VmallocUsed")) { m.vmalloc_used = val; }
            else if (bytesEq(key, "VmallocChunk")) { m.vmalloc_chunk = val; }
            else if (bytesEq(key, "HardwareCorrupted")) { m.hardware_corrupted = val; }
            else if (bytesEq(key, "AnonHugePages")) { m.anon_hugepages = val; }
            else if (bytesEq(key, "ShmemHugePages")) { m.shmem_hugepages = val; }
            else if (bytesEq(key, "ShmemPmdMapped")) { m.shmem_pmd_mapped = val; }
            else if (bytesEq(key, "CmaTotal")) { m.cma_total = val; }
            else if (bytesEq(key, "CmaFree")) { m.cma_free = val; }
            else if (bytesEq(key, "HugePages_Total")) { m.hugepages_total = val; }
            else if (bytesEq(key, "HugePages_Free")) { m.hugepages_free = val; }
            else if (bytesEq(key, "HugePages_Rsvd")) { m.hugepages_rsvd = val; }
            else if (bytesEq(key, "HugePages_Surp")) { m.hugepages_surp = val; }
            else if (bytesEq(key, "Hugepagesize")) { m.hugepagesize = val; }
            else if (bytesEq(key, "DirectMap4k")) { m.direct_map_4k = val; }
            else if (bytesEq(key, "DirectMap2M")) { m.direct_map_2m = val; }
            else if (bytesEq(key, "DirectMap1G")) { m.direct_map_1g = val; }
        }
        return m;
    }
}

pub struct VmStatEntry { key: []u8, value: i64, pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.key); } } }

pub fn parseVmstat(alloc: std.mem.Allocator, content: []const u8): ![]VmStatEntry {
    let list: std.ArrayList(VmStatEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const k = nextToken(line, &c) ?? continue;
        const v = parseDecI64(nextToken(line, &c) ?? continue) catch continue;
        try list.append(alloc, VmStatEntry { key: try unsafe { alloc.dupe(u8, k) }, value: v });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn vmstat(alloc: std.mem.Allocator): ![]VmStatEntry {
    const raw = try readProcFile(alloc, "/proc/vmstat", 1024 * 1024); defer unsafe { alloc.free(raw); }
    return try parseVmstat(alloc, raw);
}

pub fn parseKernelCmdline(alloc: std.mem.Allocator, content: []const u8): ![][]u8 {
    let list: std.ArrayList([]u8) = .empty;
    errdefer { for (s of list.items) unsafe { alloc.free(s); } list.deinit(alloc); }
    let c: usize = 0;
    while (tok := nextToken(content, &c)) { try list.append(alloc, try unsafe { alloc.dupe(u8, tok) }); }
    return try list.toOwnedSlice(alloc);
}
pub fn cmdline(alloc: std.mem.Allocator): ![][]u8 {
    const raw = try readProcFile(alloc, "/proc/cmdline", 65536); defer unsafe { alloc.free(raw); }
    return try parseKernelCmdline(alloc, raw);
}

pub struct KernelModule {
    name: []u8, size: u64, refcount: i64, used_by: []u8, state: []u8, address: u64,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } unsafe { alloc.free(_.used_by); } unsafe { alloc.free(_.state); } }
}
pub fn parseModules(alloc: std.mem.Allocator, content: []const u8): ![]KernelModule {
    let list: std.ArrayList(KernelModule) = .empty;
    errdefer { for (m of list.items) m.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const name = nextToken(line, &c) ?? continue;
        const sz_t = nextToken(line, &c) ?? continue;
        const rc_t = nextToken(line, &c) ?? continue;
        const used_t = nextToken(line, &c) ?? "-";
        const state_t = nextToken(line, &c) ?? "Live";
        const addr_t = nextToken(line, &c) ?? "0x0";
        const n_o = try unsafe { alloc.dupe(u8, name) }; errdefer unsafe { alloc.free(n_o); }
        const u_o = try unsafe { alloc.dupe(u8, used_t) }; errdefer unsafe { alloc.free(u_o); }
        const s_o = try unsafe { alloc.dupe(u8, state_t) }; errdefer unsafe { alloc.free(s_o); }
        try list.append(alloc, KernelModule {
            name: n_o, size: try parseDecU64(sz_t), refcount: try parseDecI64(rc_t),
            used_by: u_o, state: s_o, address: parseHexU64(addr_t) catch 0,
        });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn modules(alloc: std.mem.Allocator): ![]KernelModule {
    const raw = try readProcFile(alloc, "/proc/modules", 2 * 1024 * 1024); defer unsafe { alloc.free(raw); }
    return try parseModules(alloc, raw);
}

pub struct MountEntry {
    fs_spec: []u8, fs_file: []u8, fs_vfstype: []u8, fs_mntops: []u8, fs_freq: u32, fs_passno: u32,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.fs_spec); } unsafe { alloc.free(_.fs_file); } unsafe { alloc.free(_.fs_vfstype); } unsafe { alloc.free(_.fs_mntops); } }
}
pub fn parseMounts(alloc: std.mem.Allocator, content: []const u8): ![]MountEntry {
    let list: std.ArrayList(MountEntry) = .empty;
    errdefer { for (m of list.items) m.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const spec = nextToken(line, &c) ?? continue;
        const file = nextToken(line, &c) ?? continue;
        const vfstype = nextToken(line, &c) ?? continue;
        const mntops = nextToken(line, &c) ?? continue;
        const freq = nextToken(line, &c) ?? "0";
        const passno = nextToken(line, &c) ?? "0";
        const s_o = try unsafe { alloc.dupe(u8, spec) }; errdefer unsafe { alloc.free(s_o); }
        const f_o = try unsafe { alloc.dupe(u8, file) }; errdefer unsafe { alloc.free(f_o); }
        const t_o = try unsafe { alloc.dupe(u8, vfstype) }; errdefer unsafe { alloc.free(t_o); }
        const o_o = try unsafe { alloc.dupe(u8, mntops) }; errdefer unsafe { alloc.free(o_o); }
        try list.append(alloc, MountEntry { fs_spec: s_o, fs_file: f_o, fs_vfstype: t_o, fs_mntops: o_o, fs_freq: parseDecU32(freq) catch 0, fs_passno: parseDecU32(passno) catch 0 });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn mounts(alloc: std.mem.Allocator): ![]MountEntry {
    const raw = try readProcFile(alloc, "/proc/mounts", 2 * 1024 * 1024); defer unsafe { alloc.free(raw); }
    return try parseMounts(alloc, raw);
}

pub struct PartitionEntry {
    major: u32, minor: u32, blocks: u64, name: []u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } }
}
pub fn parsePartitions(alloc: std.mem.Allocator, content: []const u8): ![]PartitionEntry {
    let list: std.ArrayList(PartitionEntry) = .empty;
    errdefer { for (p of list.items) p.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const maj = nextToken(line, &c) ?? continue;
        const min = nextToken(line, &c) ?? continue;
        const blk = nextToken(line, &c) ?? continue;
        const name = nextToken(line, &c) ?? continue;
        try list.append(alloc, PartitionEntry { major: try parseDecU32(maj), minor: try parseDecU32(min), blocks: try parseDecU64(blk), name: try unsafe { alloc.dupe(u8, name) } });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn partitions(alloc: std.mem.Allocator): ![]PartitionEntry {
    const raw = try readProcFile(alloc, "/proc/partitions", 512 * 1024); defer unsafe { alloc.free(raw); }
    return try parsePartitions(alloc, raw);
}

pub struct SwapEntry {
    filename: []u8, swap_type: []u8, size: u64, used: u64, priority: i32,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.filename); } unsafe { alloc.free(_.swap_type); } }
}
pub fn parseSwaps(alloc: std.mem.Allocator, content: []const u8): ![]SwapEntry {
    let list: std.ArrayList(SwapEntry) = .empty;
    errdefer { for (s of list.items) s.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    * = nextLine(content, &lc);
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const fname = nextToken(line, &c) ?? continue;
        const stype = nextToken(line, &c) ?? continue;
        const sz = nextToken(line, &c) ?? continue;
        const used = nextToken(line, &c) ?? continue;
        const prio = nextToken(line, &c) ?? continue;
        const fn_o = try unsafe { alloc.dupe(u8, fname) }; errdefer unsafe { alloc.free(fn_o); }
        const st_o = try unsafe { alloc.dupe(u8, stype) }; errdefer unsafe { alloc.free(st_o); }
        try list.append(alloc, SwapEntry { filename: fn_o, swap_type: st_o, size: try parseDecU64(sz), used: try parseDecU64(used), priority: try parseDecI32(prio) });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn swaps(alloc: std.mem.Allocator): ![]SwapEntry {
    const raw = try readProcFile(alloc, "/proc/swaps", 256 * 1024); defer unsafe { alloc.free(raw); }
    return try parseSwaps(alloc, raw);
}

pub struct DiskStat {
    major: i32, minor: i32, name: []u8,
    reads: u64, merged: u64, sectors_read: u64, time_reading: u64,
    writes: u64, writes_merged: u64, sectors_written: u64, time_writing: u64,
    in_progress: u64, time_in_progress: u64, weighted_time_in_progress: u64,
    discards: u64?, discards_merged: u64?, sectors_discarded: u64?, time_discarding: u64?,
    flushes: u64?, time_flushing: u64?,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } }
}
pub fn parseDiskstats(alloc: std.mem.Allocator, content: []const u8): ![]DiskStat {
    let list: std.ArrayList(DiskStat) = .empty;
    errdefer { for (d of list.items) d.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const maj = nextToken(line, &c) ?? continue;
        const min = nextToken(line, &c) ?? continue;
        const name = nextToken(line, &c) ?? continue;
        let v: [11]u64 = undefined;
        let i: usize = 0;
        while (i < 11) : (i += 1) { v[i] = try parseDecU64(nextToken(line, &c) ?? return ProcError.ParseError); }
        try list.append(alloc, DiskStat {
            major: try parseDecI32(maj), minor: try parseDecI32(min), name: try unsafe { alloc.dupe(u8, name) },
            reads: v[0], merged: v[1], sectors_read: v[2], time_reading: v[3],
            writes: v[4], writes_merged: v[5], sectors_written: v[6], time_writing: v[7],
            in_progress: v[8], time_in_progress: v[9], weighted_time_in_progress: v[10],
            discards: if (t := nextToken(line, &c)) try parseDecU64(t) else null,
            discards_merged: if (t := nextToken(line, &c)) try parseDecU64(t) else null,
            sectors_discarded: if (t := nextToken(line, &c)) try parseDecU64(t) else null,
            time_discarding: if (t := nextToken(line, &c)) try parseDecU64(t) else null,
            flushes: if (t := nextToken(line, &c)) try parseDecU64(t) else null,
            time_flushing: if (t := nextToken(line, &c)) try parseDecU64(t) else null,
        });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn diskstats(alloc: std.mem.Allocator): ![]DiskStat {
    const raw = try readProcFile(alloc, "/proc/diskstats", 1024 * 1024); defer unsafe { alloc.free(raw); }
    return try parseDiskstats(alloc, raw);
}

pub struct Lock {
    lock_type: []u8, kind: []u8, mode: []u8, pid: i32?, devmaj: u32, devmin: u32, inode: u64,
    offset_first: u64, offset_last: u64?,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.lock_type); } unsafe { alloc.free(_.kind); } unsafe { alloc.free(_.mode); } }
}
pub fn parseLocks(alloc: std.mem.Allocator, content: []const u8): ![]Lock {
    let list: std.ArrayList(Lock) = .empty;
    errdefer { for (l of list.items) l.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const first = nextToken(line, &c) ?? continue;
        let lt = nextToken(line, &c) ?? continue;
        if (bytesEq(first, "->")) { lt = nextToken(line, &c) ?? continue; }
        const kind = nextToken(line, &c) ?? continue;
        const mode = nextToken(line, &c) ?? continue;
        const pid_t = nextToken(line, &c) ?? continue;
        const dev_ino = nextToken(line, &c) ?? continue;
        const off1_t = nextToken(line, &c) ?? "0";
        const off2_t = nextToken(line, &c) ?? "EOF";
        const c1 = findByteInBytes(dev_ino, ':', 0) ?? continue;
        const c2 = findByteInBytes(dev_ino, ':', c1 + 1) ?? continue;
        const lt_o = try unsafe { alloc.dupe(u8, lt) }; errdefer unsafe { alloc.free(lt_o); }
        const k_o = try unsafe { alloc.dupe(u8, kind) }; errdefer unsafe { alloc.free(k_o); }
        const m_o = try unsafe { alloc.dupe(u8, mode) }; errdefer unsafe { alloc.free(m_o); }
        const devmaj_v = parseHexU64(dev_ino[0..c1]) catch 0;
        const devmin_v = parseHexU64(dev_ino[c1 + 1 .. c2]) catch 0;
        try list.append(alloc, Lock {
            lock_type: lt_o, kind: k_o, mode: m_o,
            pid: if (bytesEq(pid_t, "-1")) null else (parseDecI32(pid_t) catch null),
            devmaj: @as(u32, @intCast(devmaj_v & 0xFFFF_FFFF)), devmin: @as(u32, @intCast(devmin_v & 0xFFFF_FFFF)),
            inode: parseDecU64(dev_ino[c2 + 1 .. dev_ino.len]) catch 0,
            offset_first: parseDecU64(off1_t) catch 0,
            offset_last: if (bytesEq(off2_t, "EOF")) null else (parseDecU64(off2_t) catch null),
        });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn locks(alloc: std.mem.Allocator): ![]Lock {
    const raw = try readProcFile(alloc, "/proc/locks", 1024 * 1024); defer unsafe { alloc.free(raw); }
    return try parseLocks(alloc, raw);
}

pub struct PressureRecord {
    avg10: f32, avg60: f32, avg300: f32, total: u64,
    pub static fn parse(line: []const u8): !PressureRecord {
        let r = PressureRecord { avg10: 0.0, avg60: 0.0, avg300: 0.0, total: 0 };
        let c: usize = 0;
        * = nextToken(line, &c) ?? return ProcError.ParseError;
        while (tok := nextToken(line, &c)) {
            if (v := stripPrefix(tok, "avg10=")) { r.avg10 = try parseFloat32(v); }
            else if (v := stripPrefix(tok, "avg60=")) { r.avg60 = try parseFloat32(v); }
            else if (v := stripPrefix(tok, "avg300=")) { r.avg300 = try parseFloat32(v); }
            else if (v := stripPrefix(tok, "total=")) { r.total = try parseDecU64(v); }
        }
        return r;
    }
}

pub struct CpuPressure {
    some: PressureRecord, full: PressureRecord?,
    pub static fn parse(content: []const u8): !CpuPressure {
        let some_opt: PressureRecord? = null;
        let full_opt: PressureRecord? = null;
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            if (startsWithBytes(line, "some ")) { some_opt = try PressureRecord.parse(line); }
            else if (startsWithBytes(line, "full ")) { full_opt = try PressureRecord.parse(line); }
        }
        return CpuPressure { some: some_opt ?? return ProcError.ParseError, full: full_opt };
    }
    pub static fn current(alloc: std.mem.Allocator): !CpuPressure {
        const raw = try readProcFile(alloc, "/proc/pressure/cpu", 4096); defer unsafe { alloc.free(raw); }
        return try CpuPressure.parse(raw);
    }
}

pub struct DualPressure {
    some: PressureRecord, full: PressureRecord,
    pub static fn parse(content: []const u8): !DualPressure {
        let some_opt: PressureRecord? = null;
        let full_opt: PressureRecord? = null;
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            if (startsWithBytes(line, "some ")) { some_opt = try PressureRecord.parse(line); }
            else if (startsWithBytes(line, "full ")) { full_opt = try PressureRecord.parse(line); }
        }
        return DualPressure { some: some_opt ?? return ProcError.ParseError, full: full_opt ?? return ProcError.ParseError };
    }
    pub static fn currentMemory(alloc: std.mem.Allocator): !DualPressure {
        const raw = try readProcFile(alloc, "/proc/pressure/memory", 4096); defer unsafe { alloc.free(raw); }
        return try DualPressure.parse(raw);
    }
    pub static fn currentIo(alloc: std.mem.Allocator): !DualPressure {
        const raw = try readProcFile(alloc, "/proc/pressure/io", 4096); defer unsafe { alloc.free(raw); }
        return try DualPressure.parse(raw);
    }
}

pub struct CGroupController {
    name: []u8, hierarchy: u32, num_cgroups: u32, enabled: bool,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } }
}
pub fn parseCgroups(alloc: std.mem.Allocator, content: []const u8): ![]CGroupController {
    let list: std.ArrayList(CGroupController) = .empty;
    errdefer { for (g of list.items) g.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0 || trimmed[0] == '#') continue;
        let c: usize = 0;
        const name = nextToken(trimmed, &c) ?? continue;
        const hier = nextToken(trimmed, &c) ?? continue;
        const num = nextToken(trimmed, &c) ?? continue;
        const en = nextToken(trimmed, &c) ?? continue;
        try list.append(alloc, CGroupController { name: try unsafe { alloc.dupe(u8, name) }, hierarchy: try parseDecU32(hier), num_cgroups: try parseDecU32(num), enabled: (try parseDecU32(en)) != 0 });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn cgroups(alloc: std.mem.Allocator): ![]CGroupController {
    const raw = try readProcFile(alloc, "/proc/cgroups", 256 * 1024); defer unsafe { alloc.free(raw); }
    return try parseCgroups(alloc, raw);
}

pub struct CryptoBlock {
    name: []u8, driver: []u8, module: []u8, priority: i32, refcnt: i32, selftest: []u8, internal: bool, crypto_type: []u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } unsafe { alloc.free(_.driver); } unsafe { alloc.free(_.module); } unsafe { alloc.free(_.selftest); } unsafe { alloc.free(_.crypto_type); } }
}
fn flushCryptoBlock(alloc: std.mem.Allocator, list: *std.ArrayList(CryptoBlock), name: []const u8, driver: []const u8, module: []const u8, priority: i32, refcnt: i32, selftest: []const u8, internal: bool, ctype: []const u8): !void {
    const n_o = try unsafe { alloc.dupe(u8, name) }; errdefer unsafe { alloc.free(n_o); }
    const d_o = try unsafe { alloc.dupe(u8, driver) }; errdefer unsafe { alloc.free(d_o); }
    const m_o = try unsafe { alloc.dupe(u8, module) }; errdefer unsafe { alloc.free(m_o); }
    const s_o = try unsafe { alloc.dupe(u8, selftest) }; errdefer unsafe { alloc.free(s_o); }
    const t_o = try unsafe { alloc.dupe(u8, ctype) }; errdefer unsafe { alloc.free(t_o); }
    try list.append(alloc, CryptoBlock { name: n_o, driver: d_o, module: m_o, priority: priority, refcnt: refcnt, selftest: s_o, internal: internal, crypto_type: t_o });
}
pub fn parseCrypto(alloc: std.mem.Allocator, content: []const u8): ![]CryptoBlock {
    let list: std.ArrayList(CryptoBlock) = .empty;
    errdefer { for (b of list.items) b.deinit(alloc); list.deinit(alloc); }
    let has_block = false;
    let name: []const u8 = ""; let driver: []const u8 = ""; let module: []const u8 = "";
    let priority: i32 = 0; let refcnt: i32 = 0; let selftest: []const u8 = ""; let internal = false; let ctype: []const u8 = "";
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        if (trimAscii(line).len == 0) {
            if (has_block) {
                try flushCryptoBlock(alloc, &list, name, driver, module, priority, refcnt, selftest, internal, ctype);
                has_block = false; name = ""; driver = ""; module = ""; priority = 0; refcnt = 0; selftest = ""; internal = false; ctype = "";
            }
            continue;
        }
        const colon = findByteInBytes(line, ':', 0) ?? continue;
        const k = trimAscii(line[0..colon]);
        const v = trimAscii(line[colon + 1 .. line.len]);
        has_block = true;
        if (bytesEq(k, "name")) { name = v; } else if (bytesEq(k, "driver")) { driver = v; }
        else if (bytesEq(k, "module")) { module = v; } else if (bytesEq(k, "priority")) { priority = parseDecI32(v) catch 0; }
        else if (bytesEq(k, "refcnt")) { refcnt = parseDecI32(v) catch 0; } else if (bytesEq(k, "selftest")) { selftest = v; }
        else if (bytesEq(k, "internal")) { internal = bytesEq(v, "yes"); } else if (bytesEq(k, "type")) { ctype = v; }
    }
    if (has_block) { try flushCryptoBlock(alloc, &list, name, driver, module, priority, refcnt, selftest, internal, ctype); }
    return try list.toOwnedSlice(alloc);
}
pub fn crypto(alloc: std.mem.Allocator): ![]CryptoBlock {
    const raw = try readProcFile(alloc, "/proc/crypto", 2 * 1024 * 1024); defer unsafe { alloc.free(raw); }
    return try parseCrypto(alloc, raw);
}

pub struct PhysicalMemoryMap {
    depth: usize, start: u64, end: u64, name: []u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } }
}
pub fn parseIomem(alloc: std.mem.Allocator, content: []const u8): ![]PhysicalMemoryMap {
    let list: std.ArrayList(PhysicalMemoryMap) = .empty;
    errdefer { for (m of list.items) m.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        if (line.len == 0) continue;
        let spaces: usize = 0;
        while (spaces < line.len && line[spaces] == ' ') : (spaces += 1) {}
        const rest = line[spaces..line.len];
        const colon = findByteInBytes(rest, ':', 0) ?? continue;
        const range_s = trimAscii(rest[0..colon]);
        const dash = findByteInBytes(range_s, '-', 0) ?? continue;
        try list.append(alloc, PhysicalMemoryMap {
            depth: spaces / 2, start: try parseHexU64(range_s[0..dash]),
            end: try parseHexU64(range_s[dash + 1 .. range_s.len]), name: try unsafe { alloc.dupe(u8, trimAscii(rest[colon + 1 .. rest.len])) },
        });
    }
    return try list.toOwnedSlice(alloc);
}
pub fn iomem(alloc: std.mem.Allocator): ![]PhysicalMemoryMap {
    const raw = try readProcFile(alloc, "/proc/iomem", 1024 * 1024); defer unsafe { alloc.free(raw); }
    return try parseIomem(alloc, raw);
}

pub struct DeviceEntry { major: u32, name: []u8, pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } } }
pub struct Devices {
    char_devices: []DeviceEntry, block_devices: []DeviceEntry,
    pub static fn parse(alloc: std.mem.Allocator, content: []const u8): !Devices {
        let chars: std.ArrayList(DeviceEntry) = .empty;
        errdefer { for (d of chars.items) d.deinit(alloc); chars.deinit(alloc); }
        let blocks: std.ArrayList(DeviceEntry) = .empty;
        errdefer { for (d of blocks.items) d.deinit(alloc); blocks.deinit(alloc); }
        let in_block = false;
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) continue;
            if (startsWithBytes(trimmed, "Character devices:")) { in_block = false; continue; }
            if (startsWithBytes(trimmed, "Block devices:")) { in_block = true; continue; }
            let c: usize = 0;
            const maj = parseDecU32(nextToken(trimmed, &c) ?? continue) catch continue;
            const name = nextToken(trimmed, &c) ?? continue;
            const entry = DeviceEntry { major: maj, name: try unsafe { alloc.dupe(u8, name) } };
            if (in_block) { try blocks.append(alloc, entry); } else { try chars.append(alloc, entry); }
        }
        return Devices { char_devices: try chars.toOwnedSlice(alloc), block_devices: try blocks.toOwnedSlice(alloc) };
    }
    pub static fn current(alloc: std.mem.Allocator): !Devices {
        const raw = try readProcFile(alloc, "/proc/devices", 256 * 1024); defer unsafe { alloc.free(raw); }
        return try Devices.parse(alloc, raw);
    }
    pub fn deinit(alloc: std.mem.Allocator) {
        for (d of _.char_devices) d.deinit(alloc); unsafe { alloc.free(_.char_devices); }
        for (d of _.block_devices) d.deinit(alloc); unsafe { alloc.free(_.block_devices); }
    }
}

pub struct FilesystemEntry { nodev: bool, name: []u8, pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.name); } } }
pub fn parseFilesystems(alloc: std.mem.Allocator, content: []const u8): ![]FilesystemEntry {
    let list: std.ArrayList(FilesystemEntry) = .empty;
    errdefer { for (f of list.items) f.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        let c: usize = 0;
        const first = nextToken(line, &c) ?? continue;
        if (bytesEq(first, "nodev")) {
            const name = nextToken(line, &c) ?? continue;
            try list.append(alloc, FilesystemEntry { nodev: true, name: try unsafe { alloc.dupe(u8, name) } });
        } else {
            try list.append(alloc, FilesystemEntry { nodev: false, name: try unsafe { alloc.dupe(u8, first) } });
        }
    }
    return try list.toOwnedSlice(alloc);
}
pub fn filesystems(alloc: std.mem.Allocator): ![]FilesystemEntry {
    const raw = try readProcFile(alloc, "/proc/filesystems", 256 * 1024); defer unsafe { alloc.free(raw); }
    return try parseFilesystems(alloc, raw);
}

pub struct Pfn { value: u64, pub static fn init(val: u64): Pfn { return Pfn { value: val }; } }

pub const KPF_LOCKED: u64 = 1 << 0;
pub const KPF_ERROR: u64 = 1 << 1;
pub const KPF_REFERENCED: u64 = 1 << 2;
pub const KPF_UPTODATE: u64 = 1 << 3;
pub const KPF_DIRTY: u64 = 1 << 4;
pub const KPF_LRU: u64 = 1 << 5;
pub const KPF_ACTIVE: u64 = 1 << 6;
pub const KPF_SLAB: u64 = 1 << 7;
pub const KPF_WRITEBACK: u64 = 1 << 8;
pub const KPF_RECLAIM: u64 = 1 << 9;
pub const KPF_BUDDY: u64 = 1 << 10;
pub const KPF_MMAP: u64 = 1 << 11;
pub const KPF_ANON: u64 = 1 << 12;
pub const KPF_SWAPCACHE: u64 = 1 << 13;
pub const KPF_SWAPBACKED: u64 = 1 << 14;
pub const KPF_COMPOUND_HEAD: u64 = 1 << 15;
pub const KPF_COMPOUND_TAIL: u64 = 1 << 16;
pub const KPF_HUGE: u64 = 1 << 17;
pub const KPF_UNEVICTABLE: u64 = 1 << 18;
pub const KPF_HWPOISON: u64 = 1 << 19;
pub const KPF_NOPAGE: u64 = 1 << 20;
pub const KPF_KSM: u64 = 1 << 21;
pub const KPF_THP: u64 = 1 << 22;

pub struct PhysicalPageFlags {
    bits: u64,
    pub static fn parseInfo(raw_bits: u64): PhysicalPageFlags { return PhysicalPageFlags { bits: raw_bits }; }
    pub fn hasFlag(flag: u64): bool { return (_.bits & flag) == flag; }
}

pub struct KPageCount {
    fd: c_int,
    pub static fn open(path: []const u8): !KPageCount { return KPageCount { fd: try openProcReadonlyFd(path) }; }
    pub fn getCountAtPfn(pfn: Pfn): !u64 {
        if (std.c.lseek(_.fd, @as(std.c.off_t, @intCast(pfn.value * 8)), std.c.SEEK.SET) < 0) return ProcError.IoError;
        let buf: [8]u8 = undefined;
        if (std.c.read(_.fd, &buf, 8) != 8) return ProcError.Incomplete;
        return std.mem.readInt(u64, &buf, .little);
    }
    pub fn deinit() { * = std.c.close(_.fd); }
}

pub struct KPageFlags {
    fd: c_int,
    pub static fn open(path: []const u8): !KPageFlags { return KPageFlags { fd: try openProcReadonlyFd(path) }; }
    pub fn getInfo(pfn: Pfn): !PhysicalPageFlags {
        if (std.c.lseek(_.fd, @as(std.c.off_t, @intCast(pfn.value * 8)), std.c.SEEK.SET) < 0) return ProcError.IoError;
        let buf: [8]u8 = undefined;
        if (std.c.read(_.fd, &buf, 8) != 8) return ProcError.Incomplete;
        return PhysicalPageFlags.parseInfo(std.mem.readInt(u64, &buf, builtin.cpu.arch.endian()));
    }
    pub fn deinit() { * = std.c.close(_.fd); }
}
