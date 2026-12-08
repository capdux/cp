// Source: crates.io/procfs-core@0.18.0 (https://github.com/eminence/procfs, MIT OR Apache-2.0) | Upstream LOC: 8451 -> CP LOC: 6855 (81.1%)
// Core data structures and parsers for the Linux /proc filesystem.
// Pure CP port of crates.io/procfs-core@0.18.0.

const std = @import("std");
import { readFileSync, exists } from "cap:fs";

export {
    ProcErrorKind,
    InternalError,
    ProcError,
    ExplicitSystemInfo,
    LineIter,
    SplitWhitespace,
    SplitPair,
    trimAscii,
    splitOnce,
    parseU64,
    parseI64,
    parseU32,
    parseI32,
    parseU16,
    parseU8,
    parseHexU64,
    parseHexU32,
    parseHexU16,
    parseHexU8,
    parseF64,
    parseF32,
    parseKiBToBytes,
    unescapeOctalPath,
    isAllDigits,
    parseHexByte,
} from "./error.cp";

export {
    LoadAverage,
    Uptime,
    ConfigSettingKind,
    ConfigSetting,
    ConfigEntry,
    KernelConfig,
    CpuTime,
    KernelStats,
    VmStatEntry,
    VmStat,
    KernelModule,
    KernelModules,
    KernelCmdline,
    CpuField,
    CpuRecord,
    CpuInfo,
    THREADS_MIN,
    THREADS_MAX,
    KernelVersion,
    BuildInfo,
    SemaphoreLimits,
    SysRq,
} from "./kernel.cp";

export {
    Meminfo,
    PhysicalPageFlags,
    PhysicalMemoryMap,
    IomemEntry,
    Iomem,
} from "./meminfo.cp";

export {
    MountEntry,
    Mounts,
    PartitionEntry,
    Partitions,
    DiskStat,
    DiskStats,
    DeviceEntry,
    Devices,
    LockType,
    LockMode,
    LockKind,
    Lock,
    Locks,
    Shm,
    SharedMemorySegments,
} from "./storage.cp";

export {
    CGroupController,
    CGroupControllers,
    ProcessCGroup,
    ProcessCGroups,
    PressureRecord,
    CpuPressure,
    MemoryPressure,
    IoPressure,
    SelfTest,
    CryptoAlgType,
    CryptoBlock,
    CryptoTable,
} from "./cgroups_pressure.cp";

export {
    Permission,
    KeyPermissions,
    KeyTimeoutKind,
    KeyTimeout,
    KeyType,
    KeyFlags,
    Key,
    Keys,
    KeyUser,
    KeyUsers,
} from "./keyring.cp";

export {
    TcpState,
    UdpState,
    UnixState,
    SocketAddr,
    TcpNetEntry,
    TcpNetEntries,
    UdpNetEntry,
    UdpNetEntries,
    UnixNetEntry,
    UnixNetEntries,
    ARPEntry,
    ArpEntries,
    DeviceStatus,
    InterfaceDeviceStatus,
    RouteEntry,
    RouteEntries,
    IpForwarding,
    SnmpCounter,
    Snmp,
    Snmp6,
    parseIpv4Dotted,
    parseMacAddr,
} from "./net.cp";

export {
    ProcState,
    StatFlags,
    Stat,
    Status,
    Statm,
    ProcessIo,
    Schedstat,
    SyscallKind,
    Syscall,
} from "./process_stat.cp";

export {
    MMPermissions,
    MMapPathKind,
    MMapPath,
    SmapsStats,
    MemoryMap,
    MemoryMaps,
    SmapsRollup,
    PageInfo,
    LimitValueKind,
    LimitValue,
    Limit,
    Limits,
    ClearRefs,
    Namespace,
    FDTargetKind,
    FDTarget,
    Autogroup,
} from "./process_maps.cp";

export {
    MountOptFieldKind,
    MountOptField,
    MountInfo,
    MountInfos,
    MountStat,
    MountStats,
    Sockstat,
    SoftnetEntry,
    SoftnetStats,
} from "./process_mount.cp";

export {
    TcpRtoAlgorithm,
    ArpFlags,
    RouteFlags,
    UnixSocketType,
    SnmpMib,
    Snmp6Mib,
} from "./net_mib.cp";

export {
    NfsEventCounters,
    NfsByteCounters,
    NfsPerOpStats,
    FDInfo,
    IdMapEntry,
    IdMaps,
    ProcessCmdline,
    EnvVar,
    ProcessEnviron,
} from "./process_nfs.cp";

export {
    SwapEntry,
    Swaps,
    FilesystemEntry,
    Filesystems,
    SlabEntry,
    SlabInfo,
    BuddyZone,
    BuddyInfo,
    NetstatExt,
    FileNr,
    InodeNr,
    DentryState,
    OvercommitMemory,
    LocalPortRange,
    IrqRow,
    Softirqs,
} from "./sys_fs_vm.cp";

/// Read a live `/proc/*` file using `cap:fs`, returning null if it does not exist or is empty.
pub fn readProcFile(path: []const u8): ([]const u8)? {
    if (!exists(path)) {
        return null;
    }
    const content = readFileSync(path);
    if (content.len == 0) {
        return null;
    }
    return content;
}
