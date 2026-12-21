// `VERGEN_SYSINFO_*` instruction generator (1:1 port of `src/feature/si.rs`).
const std = @import("std");
import { trim } from "cap:ascii";
import {
    SYSINFO_NAME,
    SYSINFO_OS_VERSION,
    SYSINFO_USER,
    SYSINFO_MEMORY,
    SYSINFO_CPU_VENDOR,
    SYSINFO_CPU_CORE_COUNT,
    SYSINFO_CPU_NAME,
    SYSINFO_CPU_BRAND,
    SYSINFO_CPU_FREQUENCY,
    VergenKey,
    EnvStore,
} from "./constants.cp";
import {
    DefaultConfig,
    CargoRustcEnvMap,
    CargoWarning,
    CargoRerunIfChanged,
    addMapEntry,
    addDefaultMapEntry,
    addUnavailableMapEntry,
} from "./emitter.cp";

/// Controls which CPU fields are refreshed, mirroring `sysinfo::CpuRefreshKind`.
pub struct CpuRefreshKind {
    pub cpu_usage: bool = false,
    pub frequency: bool = false,

    pub static fn nothing(): CpuRefreshKind {
        return CpuRefreshKind{};
    }

    pub static fn everything(): CpuRefreshKind {
        return CpuRefreshKind{ .cpu_usage = true, .frequency = true };
    }

    pub fn withCpuUsage(): CpuRefreshKind {
        return CpuRefreshKind{ .cpu_usage = true, .frequency = _.frequency };
    }

    pub fn withoutCpuUsage(): CpuRefreshKind {
        return CpuRefreshKind{ .cpu_usage = false, .frequency = _.frequency };
    }

    pub fn withFrequency(): CpuRefreshKind {
        return CpuRefreshKind{ .cpu_usage = _.cpu_usage, .frequency = true };
    }

    pub fn withoutFrequency(): CpuRefreshKind {
        return CpuRefreshKind{ .cpu_usage = _.cpu_usage, .frequency = false };
    }
}

/// Controls which memory fields are refreshed, mirroring `sysinfo::MemoryRefreshKind`.
pub struct MemoryRefreshKind {
    pub ram: bool = false,
    pub swap: bool = false,

    pub static fn nothing(): MemoryRefreshKind {
        return MemoryRefreshKind{};
    }

    pub static fn everything(): MemoryRefreshKind {
        return MemoryRefreshKind{ .ram = true, .swap = true };
    }

    pub fn withRam(): MemoryRefreshKind {
        return MemoryRefreshKind{ .ram = true, .swap = _.swap };
    }

    pub fn withSwap(): MemoryRefreshKind {
        return MemoryRefreshKind{ .ram = _.ram, .swap = true };
    }
}

/// Controls which process fields are refreshed, mirroring `sysinfo::ProcessRefreshKind`.
pub struct ProcessRefreshKind {
    pub user: bool = false,
    pub memory: bool = false,

    pub static fn nothing(): ProcessRefreshKind {
        return ProcessRefreshKind{};
    }

    pub static fn everything(): ProcessRefreshKind {
        return ProcessRefreshKind{ .user = true, .memory = true };
    }
}

/// Composite refresh configuration mirroring `sysinfo::RefreshKind`.
pub struct RefreshKind {
    pub cpu: CpuRefreshKind = CpuRefreshKind.nothing(),
    pub memory: MemoryRefreshKind = MemoryRefreshKind.nothing(),
    pub processes: ProcessRefreshKind = ProcessRefreshKind.nothing(),

    pub static fn nothing(): RefreshKind {
        return RefreshKind{};
    }

    pub static fn everything(): RefreshKind {
        return RefreshKind{
            .cpu = CpuRefreshKind.everything(),
            .memory = MemoryRefreshKind.everything(),
            .processes = ProcessRefreshKind.everything(),
        };
    }

    pub fn withCpu(cpu: CpuRefreshKind): RefreshKind {
        return RefreshKind{ .cpu = cpu, .memory = _.memory, .processes = _.processes };
    }

    pub fn withMemory(memory: MemoryRefreshKind): RefreshKind {
        return RefreshKind{ .cpu = _.cpu, .memory = memory, .processes = _.processes };
    }

    pub fn withProcesses(processes: ProcessRefreshKind): RefreshKind {
        return RefreshKind{ .cpu = _.cpu, .memory = _.memory, .processes = processes };
    }
}

/// Human-readable byte-size suffix formatting matching `vergen`'s `suffix(total_memory)`.
///
/// Uses powers of 1024 (`KiB`, `MiB`, `GiB`, `TiB`, `PiB`, `EiB`) matching `vergen` 10.1.0.
pub fn formatTotalMemory(alloc: std.mem.Allocator, total_bytes: u64): ![]u8 {
    const kib: u64 = 1024;
    const mib: u64 = kib * 1024;
    const gib: u64 = mib * 1024;
    const tib: u64 = gib * 1024;
    const pib: u64 = tib * 1024;
    const eib: u64 = pib * 1024;

    if (total_bytes >= eib) {
        return std.fmt.allocPrint(alloc, "{d} EiB", .{total_bytes / eib});
    } else if (total_bytes >= pib) {
        return std.fmt.allocPrint(alloc, "{d} PiB", .{total_bytes / pib});
    } else if (total_bytes >= tib) {
        return std.fmt.allocPrint(alloc, "{d} TiB", .{total_bytes / tib});
    } else if (total_bytes >= gib) {
        return std.fmt.allocPrint(alloc, "{d} GiB", .{total_bytes / gib});
    } else if (total_bytes >= mib) {
        return std.fmt.allocPrint(alloc, "{d} MiB", .{total_bytes / mib});
    } else if (total_bytes >= kib) {
        return std.fmt.allocPrint(alloc, "{d} KiB", .{total_bytes / kib});
    }
    return std.fmt.allocPrint(alloc, "{d} B", .{total_bytes});
}

/// Snapshot of host system information (either probed from OS/procfs or injected for tests).
pub struct SystemSnapshot {
    pub os_name: ([]const u8)? = null,
    pub os_version: ([]const u8)? = null,
    pub user: ([]const u8)? = null,
    pub total_memory_bytes: u64? = null,
    pub cpu_vendor: ([]const u8)? = null,
    pub cpu_core_count: usize? = null,
    pub cpu_name: ([]const u8)? = null,
    pub cpu_brand: ([]const u8)? = null,
    pub cpu_frequency_mhz: u64? = null,

    /// Build a lightweight host snapshot using compile-time OS/arch metadata and `EnvStore`.
    pub static fn fromHostDefaults(env_store: *const EnvStore): SystemSnapshot {
        const os_name = @tagName(@import("builtin").os.tag);
        const arch_name = @tagName(@import("builtin").cpu.arch);
        const user_opt = env_store.get("USER") orelse env_store.get("LOGNAME");
        return SystemSnapshot{
            .os_name = os_name,
            .os_version = os_name ++ " " ++ arch_name,
            .user = user_opt,
            .total_memory_bytes = null,
            .cpu_vendor = arch_name,
            .cpu_core_count = std.Thread.getCpuCount() catch 1,
            .cpu_name = "cpu0",
            .cpu_brand = arch_name,
            .cpu_frequency_mhz = null,
        };
    }
}

/// Builder for `Sysinfo` configuration (`VERGEN_SYSINFO_*` instructions).
pub struct SysinfoBuilder {
    all_flag: bool = false,
    opt_refresh_kind: RefreshKind? = null,
    opt_name: bool? = null,
    opt_os_version: bool? = null,
    opt_user: bool? = null,
    opt_memory: bool? = null,
    opt_cpu_vendor: bool? = null,
    opt_cpu_core_count: bool? = null,
    opt_cpu_name: bool? = null,
    opt_cpu_brand: bool? = null,
    opt_cpu_frequency: bool? = null,
    opt_snapshot: SystemSnapshot? = null,

    pub static fn init(): SysinfoBuilder {
        return SysinfoBuilder{};
    }

    /// Enable all `VERGEN_SYSINFO_*` flags by default.
    pub fn all(*_): *SysinfoBuilder {
        _.all_flag = true;
        return _;
    }

    pub fn refreshKind(*_, rk: RefreshKind): *SysinfoBuilder {
        _.opt_refresh_kind = rk;
        return _;
    }

    pub fn name(*_, enable: bool): *SysinfoBuilder {
        _.opt_name = enable;
        return _;
    }

    pub fn osVersion(*_, enable: bool): *SysinfoBuilder {
        _.opt_os_version = enable;
        return _;
    }

    pub fn user(*_, enable: bool): *SysinfoBuilder {
        _.opt_user = enable;
        return _;
    }

    pub fn memory(*_, enable: bool): *SysinfoBuilder {
        _.opt_memory = enable;
        return _;
    }

    pub fn cpuVendor(*_, enable: bool): *SysinfoBuilder {
        _.opt_cpu_vendor = enable;
        return _;
    }

    pub fn cpuCoreCount(*_, enable: bool): *SysinfoBuilder {
        _.opt_cpu_core_count = enable;
        return _;
    }

    pub fn cpuName(*_, enable: bool): *SysinfoBuilder {
        _.opt_cpu_name = enable;
        return _;
    }

    pub fn cpuBrand(*_, enable: bool): *SysinfoBuilder {
        _.opt_cpu_brand = enable;
        return _;
    }

    pub fn cpuFrequency(*_, enable: bool): *SysinfoBuilder {
        _.opt_cpu_frequency = enable;
        return _;
    }

    /// Inject a `SystemSnapshot` directly (useful for deterministic testing or custom probes).
    pub fn withSnapshot(*_, snap: SystemSnapshot): *SysinfoBuilder {
        _.opt_snapshot = snap;
        return _;
    }

    pub fn build(): Sysinfo {
        return Sysinfo{
            .all = _.all_flag,
            .refresh_kind = _.opt_refresh_kind,
            .name = _.opt_name orelse _.all_flag,
            .os_version = _.opt_os_version orelse _.all_flag,
            .user = _.opt_user orelse _.all_flag,
            .memory = _.opt_memory orelse _.all_flag,
            .cpu_vendor = _.opt_cpu_vendor orelse _.all_flag,
            .cpu_core_count = _.opt_cpu_core_count orelse _.all_flag,
            .cpu_name = _.opt_cpu_name orelse _.all_flag,
            .cpu_brand = _.opt_cpu_brand orelse _.all_flag,
            .cpu_frequency = _.opt_cpu_frequency orelse _.all_flag,
            .snapshot = _.opt_snapshot,
        };
    }
}

/// Configuration for `VERGEN_SYSINFO_*` build-time instructions.
pub struct Sysinfo {
    pub all: bool = false,
    pub refresh_kind: RefreshKind? = null,
    pub name: bool = false,
    pub os_version: bool = false,
    pub user: bool = false,
    pub memory: bool = false,
    pub cpu_vendor: bool = false,
    pub cpu_core_count: bool = false,
    pub cpu_name: bool = false,
    pub cpu_brand: bool = false,
    pub cpu_frequency: bool = false,
    pub snapshot: SystemSnapshot? = null,

    pub static fn builder(): SysinfoBuilder {
        return SysinfoBuilder.init();
    }

    pub static fn allSysinfo(): Sysinfo {
        let b = SysinfoBuilder.init();
        return b.all().build();
    }

    pub static fn allBuilder(): SysinfoBuilder {
        let b = SysinfoBuilder.init();
        * = b.all();
        return b;
    }

    pub fn any(): bool {
        return _.name || _.os_version || _.user || _.memory ||
            _.cpu_vendor || _.cpu_core_count || _.cpu_name ||
            _.cpu_brand || _.cpu_frequency;
    }

    /// Populate `VERGEN_SYSINFO_*` entries into `env_map` and `warnings`.
    ///
    /// When `config.idempotent` is true, all enabled sysinfo fields emit
    /// `VERGEN_IDEMPOTENT_OUTPUT` (unless explicitly overridden via `VERGEN_SYSINFO_*` env vars).
    pub fn addEntries(
        alloc: std.mem.Allocator,
        config: DefaultConfig,
        env_store: *const EnvStore,
        env_map: *CargoRustcEnvMap,
        warnings: *CargoWarning,
        rerun: *CargoRerunIfChanged,
    ): !void {
        * = rerun;
        if (!_.any()) return;

        const snap = _.snapshot orelse SystemSnapshot.fromHostDefaults(env_store);

        if (_.name) {
            emitOptionalStr(alloc, VergenKey.SysinfoName, SYSINFO_NAME, snap.os_name, config, env_store, env_map, warnings)?;
        }
        if (_.os_version) {
            emitOptionalStr(alloc, VergenKey.SysinfoOsVersion, SYSINFO_OS_VERSION, snap.os_version, config, env_store, env_map, warnings)?;
        }
        if (_.user) {
            emitOptionalStr(alloc, VergenKey.SysinfoUser, SYSINFO_USER, snap.user, config, env_store, env_map, warnings)?;
        }
        if (_.memory) {
            if (ov := env_store.get(SYSINFO_MEMORY)) {
                addMapEntry(alloc, VergenKey.SysinfoTotalMemory, ov, env_map)?;
            } else if (config.idempotent) {
                addDefaultMapEntry(alloc, VergenKey.SysinfoTotalMemory, env_map, warnings)?;
            } else if (bytes := snap.total_memory_bytes) {
                const s = formatTotalMemory(alloc, bytes)?;
                defer { unsafe { alloc.free(s); } }
                addMapEntry(alloc, VergenKey.SysinfoTotalMemory, s, env_map)?;
            } else {
                addUnavailableMapEntry(alloc, VergenKey.SysinfoTotalMemory, env_map, warnings)?;
            }
        }
        if (_.cpu_vendor) {
            emitOptionalStr(alloc, VergenKey.SysinfoCpuVendor, SYSINFO_CPU_VENDOR, snap.cpu_vendor, config, env_store, env_map, warnings)?;
        }
        if (_.cpu_core_count) {
            if (ov := env_store.get(SYSINFO_CPU_CORE_COUNT)) {
                addMapEntry(alloc, VergenKey.SysinfoCpuCoreCount, ov, env_map)?;
            } else if (config.idempotent) {
                addDefaultMapEntry(alloc, VergenKey.SysinfoCpuCoreCount, env_map, warnings)?;
            } else if (cores := snap.cpu_core_count) {
                const s = std.fmt.allocPrint(alloc, "{d}", .{cores})?;
                defer { unsafe { alloc.free(s); } }
                addMapEntry(alloc, VergenKey.SysinfoCpuCoreCount, s, env_map)?;
            } else {
                addUnavailableMapEntry(alloc, VergenKey.SysinfoCpuCoreCount, env_map, warnings)?;
            }
        }
        if (_.cpu_name) {
            emitOptionalStr(alloc, VergenKey.SysinfoCpuName, SYSINFO_CPU_NAME, snap.cpu_name, config, env_store, env_map, warnings)?;
        }
        if (_.cpu_brand) {
            emitOptionalStr(alloc, VergenKey.SysinfoCpuBrand, SYSINFO_CPU_BRAND, snap.cpu_brand, config, env_store, env_map, warnings)?;
        }
        if (_.cpu_frequency) {
            if (ov := env_store.get(SYSINFO_CPU_FREQUENCY)) {
                addMapEntry(alloc, VergenKey.SysinfoCpuFrequency, ov, env_map)?;
            } else if (config.idempotent) {
                addDefaultMapEntry(alloc, VergenKey.SysinfoCpuFrequency, env_map, warnings)?;
            } else if (freq := snap.cpu_frequency_mhz) {
                const s = std.fmt.allocPrint(alloc, "{d}", .{freq})?;
                defer { unsafe { alloc.free(s); } }
                addMapEntry(alloc, VergenKey.SysinfoCpuFrequency, s, env_map)?;
            } else {
                addUnavailableMapEntry(alloc, VergenKey.SysinfoCpuFrequency, env_map, warnings)?;
            }
        }
    }
}

fn emitOptionalStr(
    alloc: std.mem.Allocator,
    key: VergenKey,
    env_name: []const u8,
    val_opt: ([]const u8)?,
    config: DefaultConfig,
    env_store: *const EnvStore,
    env_map: *CargoRustcEnvMap,
    warnings: *CargoWarning,
): !void {
    if (ov := env_store.get(env_name)) {
        addMapEntry(alloc, key, ov, env_map)?;
    } else if (config.idempotent) {
        addDefaultMapEntry(alloc, key, env_map, warnings)?;
    } else if (val := val_opt) {
        const cleaned = trim(val);
        if (cleaned.len > 0) {
            addMapEntry(alloc, key, cleaned, env_map)?;
        } else {
            addUnavailableMapEntry(alloc, key, env_map, warnings)?;
        }
    } else {
        addUnavailableMapEntry(alloc, key, env_map, warnings)?;
    }
}
