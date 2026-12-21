// Container resource usage statistics (`GET /containers/{id}/stats`), CPU/memory calculations,
// container/image list summary models, and `top` process table models.

const std = @import("std");
import { extractJsonStringFieldAlloc } from "./context.cp";
import { extractJsonIntField, extractJsonBoolField } from "./models.cp";

/// CPU usage counters reported in `ContainerStatsResponse`.
pub struct CpuUsageStats {
    pub total_usage: u64 = 0,
    pub usage_in_kernelmode: u64 = 0,
    pub usage_in_usermode: u64 = 0,
}

/// CPU throttling statistics.
pub struct ThrottlingStats {
    pub periods: u64 = 0,
    pub throttled_periods: u64 = 0,
    pub throttled_time: u64 = 0,
}

/// CPU statistics block (`cpu_stats` / `precpu_stats`).
pub struct CpuStats {
    pub cpu_usage: CpuUsageStats = CpuUsageStats {},
    pub system_cpu_usage: u64 = 0,
    pub online_cpus: u32 = 1,
    pub throttling_data: ThrottlingStats = ThrottlingStats {},
}

/// Memory usage & limit statistics block (`memory_stats`).
pub struct MemoryStats {
    pub usage: u64 = 0,
    pub max_usage: u64 = 0,
    pub limit: u64 = 0,
    pub cache: u64 = 0,
    pub failcnt: u64 = 0,

    /// Effective working set usage (`usage - cache`, clamped at 0) matching Docker CLI `docker stats`.
    pub fn workingSetBytes(): u64 {
        if (_.usage > _.cache) {
            return _.usage - _.cache;
        }
        return _.usage;
    }

    /// Memory utilization percentage (`0.0` .. `100.0`).
    pub fn usagePercent(): f64 {
        if (_.limit == 0) return 0.0;
        const used = _.workingSetBytes();
        return (f64(used) / f64(_.limit)) * 100.0;
    }
}

/// Per-interface network traffic counters (`networks.<iface>`).
pub struct NetworkInterfaceStats {
    pub rx_bytes: u64 = 0,
    pub rx_packets: u64 = 0,
    pub rx_errors: u64 = 0,
    pub rx_dropped: u64 = 0,
    pub tx_bytes: u64 = 0,
    pub tx_packets: u64 = 0,
    pub tx_errors: u64 = 0,
    pub tx_dropped: u64 = 0,
}

/// PID count and limit statistics (`pids_stats`).
pub struct PidsStats {
    pub current: u64 = 0,
    pub limit: u64 = 0,
}

/// Container statistics snapshot returned by `GET /containers/{id}/stats`.
pub struct ContainerStatsResponse {
    pub read: ([]u8)? = null,
    pub preread: ([]u8)? = null,
    pub id: ([]u8)? = null,
    pub name: ([]u8)? = null,
    pub num_procs: u32 = 0,
    pub cpu_stats: CpuStats = CpuStats {},
    pub precpu_stats: CpuStats = CpuStats {},
    pub memory_stats: MemoryStats = MemoryStats {},
    pub pids_stats: PidsStats = PidsStats {},

    /// Compute CPU utilization percentage matching official Docker CLI formula:
    /// `(cpu_delta / system_delta) * online_cpus * 100.0`.
    pub fn cpuPercent(): f64 {
        if (_.cpu_stats.cpu_usage.total_usage <= _.precpu_stats.cpu_usage.total_usage) {
            return 0.0;
        }
        if (_.cpu_stats.system_cpu_usage <= _.precpu_stats.system_cpu_usage) {
            return 0.0;
        }
        const cpu_delta = _.cpu_stats.cpu_usage.total_usage - _.precpu_stats.cpu_usage.total_usage;
        const sys_delta = _.cpu_stats.system_cpu_usage - _.precpu_stats.system_cpu_usage;
        if (sys_delta == 0) return 0.0;
        const cpus: u32 = if (_.cpu_stats.online_cpus == 0) 1 else _.cpu_stats.online_cpus;
        return (f64(cpu_delta) / f64(sys_delta)) * f64(cpus) * 100.0;
    }

    /// Compute memory utilization percentage (`0.0` .. `100.0`).
    pub fn memoryPercent(): f64 {
        return _.memory_stats.usagePercent();
    }

    /// Parse key fields from a `GET /containers/{id}/stats` JSON object.
    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ContainerStatsResponse {
        let resp = ContainerStatsResponse {};
        resp.read = try extractJsonStringFieldAlloc(alloc, json_text, "read");
        resp.preread = try extractJsonStringFieldAlloc(alloc, json_text, "preread");
        resp.id = try extractJsonStringFieldAlloc(alloc, json_text, "id");
        resp.name = try extractJsonStringFieldAlloc(alloc, json_text, "name");
        if (np := extractJsonIntField(json_text, "num_procs")) {
            if (np > 0) resp.num_procs = u32(np);
        }
        if (u := extractJsonIntField(json_text, "usage")) {
            if (u > 0) resp.memory_stats.usage = u64(u);
        }
        if (lim := extractJsonIntField(json_text, "limit")) {
            if (lim > 0) resp.memory_stats.limit = u64(lim);
        }
        if (cur := extractJsonIntField(json_text, "current")) {
            if (cur > 0) resp.pids_stats.current = u64(cur);
        }
        if (oc := extractJsonIntField(json_text, "online_cpus")) {
            if (oc > 0) resp.cpu_stats.online_cpus = u32(oc);
        }
        return resp;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.read) unsafe { alloc.free(v); }
        if (v := _.preread) unsafe { alloc.free(v); }
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.name) unsafe { alloc.free(v); }
        _.read = null;
        _.preread = null;
        _.id = null;
        _.name = null;
    }
}

/// Container summary item returned by `GET /containers/json`.
pub struct ContainerSummary {
    pub id: ([]u8)? = null,
    pub image: ([]u8)? = null,
    pub image_id: ([]u8)? = null,
    pub command: ([]u8)? = null,
    pub created: i64 = 0,
    pub state: ([]u8)? = null,
    pub status: ([]u8)? = null,
    pub size_rw: i64? = null,
    pub size_root_fs: i64? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ContainerSummary {
        return ContainerSummary {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "Id"),
            image: try extractJsonStringFieldAlloc(alloc, json_text, "Image"),
            image_id: try extractJsonStringFieldAlloc(alloc, json_text, "ImageID"),
            command: try extractJsonStringFieldAlloc(alloc, json_text, "Command"),
            created: extractJsonIntField(json_text, "Created") orelse 0,
            state: try extractJsonStringFieldAlloc(alloc, json_text, "State"),
            status: try extractJsonStringFieldAlloc(alloc, json_text, "Status"),
            size_rw: extractJsonIntField(json_text, "SizeRw"),
            size_root_fs: extractJsonIntField(json_text, "SizeRootFs"),
        };
    }

    pub fn shortId(): []const u8 {
        if (id := _.id) {
            return if (id.len > 12) id[0..12] else id;
        }
        return "";
    }

    pub fn isRunning(): bool {
        if (st := _.state) {
            return std.ascii.eqlIgnoreCase(st, "running");
        }
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.image) unsafe { alloc.free(v); }
        if (v := _.image_id) unsafe { alloc.free(v); }
        if (v := _.command) unsafe { alloc.free(v); }
        if (v := _.state) unsafe { alloc.free(v); }
        if (v := _.status) unsafe { alloc.free(v); }
    }
}

/// Image summary item returned by `GET /images/json`.
pub struct ImageSummary {
    pub id: ([]u8)? = null,
    pub parent_id: ([]u8)? = null,
    pub created: i64 = 0,
    pub size: i64 = 0,
    pub shared_size: i64 = -1,
    pub containers: i64 = -1,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !ImageSummary {
        return ImageSummary {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "Id"),
            parent_id: try extractJsonStringFieldAlloc(alloc, json_text, "ParentId"),
            created: extractJsonIntField(json_text, "Created") orelse 0,
            size: extractJsonIntField(json_text, "Size") orelse 0,
            shared_size: extractJsonIntField(json_text, "SharedSize") orelse -1,
            containers: extractJsonIntField(json_text, "Containers") orelse -1,
        };
    }

    pub fn shortDigest(): []const u8 {
        if (id := _.id) {
            const stripped = if (std.mem.startsWith(u8, id, "sha256:")) id[7..] else id;
            return if (stripped.len > 12) stripped[0..12] else stripped;
        }
        return "";
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.parent_id) unsafe { alloc.free(v); }
    }
}

/// Image layer history entry returned by `GET /images/{name}/history`.
pub struct HistoryResponseItem {
    pub id: ([]u8)? = null,
    pub created: i64 = 0,
    pub created_by: ([]u8)? = null,
    pub size: i64 = 0,
    pub comment: ([]u8)? = null,

    pub static fn parseJson(alloc: std.mem.Allocator, json_text: []const u8): !HistoryResponseItem {
        return HistoryResponseItem {
            id: try extractJsonStringFieldAlloc(alloc, json_text, "Id"),
            created: extractJsonIntField(json_text, "Created") orelse 0,
            created_by: try extractJsonStringFieldAlloc(alloc, json_text, "CreatedBy"),
            size: extractJsonIntField(json_text, "Size") orelse 0,
            comment: try extractJsonStringFieldAlloc(alloc, json_text, "Comment"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.id) unsafe { alloc.free(v); }
        if (v := _.created_by) unsafe { alloc.free(v); }
        if (v := _.comment) unsafe { alloc.free(v); }
    }
}

/// Format a byte count into a human-readable IEC string (`B`, `KiB`, `MiB`, `GiB`).
pub fn formatByteSizeAlloc(alloc: std.mem.Allocator, bytes: u64): ![]u8 {
    if (bytes < 1024) {
        return std.fmt.allocPrint(alloc, "{d}B", .{ bytes });
    }
    if (bytes < 1024 * 1024) {
        return std.fmt.allocPrint(alloc, "{d}.{d}KiB", .{ bytes / 1024, ((bytes % 1024) * 10) / 1024 });
    }
    if (bytes < 1024 * 1024 * 1024) {
        const mib = bytes / (1024 * 1024);
        const rem = ((bytes % (1024 * 1024)) * 10) / (1024 * 1024);
        return std.fmt.allocPrint(alloc, "{d}.{d}MiB", .{ mib, rem });
    }
    const gib = bytes / (1024 * 1024 * 1024);
    const rem = ((bytes % (1024 * 1024 * 1024)) * 10) / (1024 * 1024 * 1024);
    return std.fmt.allocPrint(alloc, "{d}.{d}GiB", .{ gib, rem });
}
