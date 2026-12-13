// cpu-features::topology — CPU core topology, SMT, and hybrid P-core / E-core classification
const std = @import("std");
import { CpuidLeaf } from "./x86_features.cp";

/// Core type classification (Intel Hybrid CPUID leaf 0x1A / ARM big.LITTLE).
pub enum CoreKind {
    standard,
    performance,
    efficiency,
}

/// Decoded CPU topology summary.
pub struct TopologyInfo {
    pub logical_cpus: u32,
    pub physical_cores: u32,
    pub sockets: u32,
    pub threads_per_core: u32,
    pub core_kind: CoreKind,
    pub is_hybrid: bool,

    pub static fn singleCore(): TopologyInfo {
        return TopologyInfo{
            logical_cpus: 1,
            physical_cores: 1,
            sockets: 1,
            threads_per_core: 1,
            core_kind: .standard,
            is_hybrid: false,
        };
    }

    pub fn hasSmt(): bool {
        return _.threads_per_core > 1;
    }

    pub fn coresPerSocket(): u32 {
        if (_.sockets == 0) return _.physical_cores;
        return _.physical_cores / _.sockets;
    }
}

/// Decode Intel CPUID leaf `0x1A` (Hybrid Information Enumeration Leaf).
pub fn decodeIntelHybridCoreKind(leaf_1a: CpuidLeaf): CoreKind {
    let raw_type = (leaf_1a.eax >> 24) & 0xFF;
    return switch (raw_type) {
        0x20 => .efficiency,
        0x40 => .performance,
        else => .standard,
    };
}

/// Decode Intel CPUID leaf `0x0B` (Extended Topology Enumeration) SMT + core subleaves.
pub fn decodeIntelLeafBTopology(subleaf0: CpuidLeaf, subleaf1: CpuidLeaf, sockets: u32, is_hybrid: bool): TopologyInfo {
    let tpc = subleaf0.ebx & 0xFFFF;
    let logical_per_pkg = subleaf1.ebx & 0xFFFF;
    let safe_tpc: u32 = if (tpc == 0) 1 else tpc;
    let safe_sock: u32 = if (sockets == 0) 1 else sockets;
    let safe_log_pkg: u32 = if (logical_per_pkg == 0) safe_tpc else logical_per_pkg;
    let cores_per_pkg = safe_log_pkg / safe_tpc;
    return TopologyInfo{
        logical_cpus: safe_log_pkg * safe_sock,
        physical_cores: (if (cores_per_pkg == 0) @as(u32, 1) else cores_per_pkg) * safe_sock,
        sockets: safe_sock,
        threads_per_core: safe_tpc,
        core_kind: .standard,
        is_hybrid: is_hybrid,
    };
}

/// Decode AMD CPUID extended leaf `0x8000001E` (Core ID / Threads Per Core).
pub fn decodeAmdLeaf1ETopology(leaf_1e: CpuidLeaf, total_logical: u32, sockets: u32): TopologyInfo {
    let tpc = ((leaf_1e.ebx >> 8) & 0xFF) + 1;
    let safe_sock: u32 = if (sockets == 0) 1 else sockets;
    let safe_log: u32 = if (total_logical == 0) tpc else total_logical;
    let phys = safe_log / tpc;
    return TopologyInfo{
        logical_cpus: safe_log,
        physical_cores: if (phys == 0) 1 else phys,
        sockets: safe_sock,
        threads_per_core: tpc,
        core_kind: .standard,
        is_hybrid: false,
    };
}

/// Return display label for `CoreKind`.
pub fn coreKindName(kind: CoreKind): []const u8 {
    return switch (kind) {
        .standard => "standard",
        .performance => "P-core",
        .efficiency => "E-core",
    };
}
