// /proc/meminfo, /proc/kpageflags, and /proc/iomem parsers.
// Mirrors crates.io/procfs-core/src/meminfo.rs, kpageflags.rs, and iomem.rs.

const std = @import("std");
import {
    LineIter,
    trimAscii,
    splitOnce,
    parseKiBToBytes,
    parseU64,
    parseHexU64,
} from "./error.cp";

// ============================================================================
// Meminfo (/proc/meminfo)
// ============================================================================

/// Complete Linux `/proc/meminfo` statistics (values stored in bytes, except page counts).
pub struct Meminfo {
    mem_total: u64,
    mem_free: u64,
    mem_available: u64?,
    buffers: u64,
    cached: u64,
    swap_cached: u64,
    active: u64,
    inactive: u64,
    active_anon: u64?,
    inactive_anon: u64?,
    active_file: u64?,
    inactive_file: u64?,
    unevictable: u64?,
    mlocked: u64?,
    high_total: u64?,
    high_free: u64?,
    low_total: u64?,
    low_free: u64?,
    mmap_copy: u64?,
    swap_total: u64,
    swap_free: u64,
    dirty: u64,
    writeback: u64,
    anon_pages: u64?,
    mapped: u64,
    shmem: u64?,
    k_reclaimable: u64?,
    slab: u64,
    s_reclaimable: u64?,
    s_unreclaim: u64?,
    kernel_stack: u64?,
    page_tables: u64?,
    sec_page_tables: u64?,
    nfs_unstable: u64?,
    bounce: u64?,
    writeback_tmp: u64?,
    commit_limit: u64?,
    committed_as: u64,
    vmalloc_total: u64,
    vmalloc_used: u64,
    vmalloc_chunk: u64,
    percpu: u64?,
    hardware_corrupted: u64?,
    anon_hugepages: u64?,
    shmem_hugepages: u64?,
    shmem_pmd_mapped: u64?,
    file_hugepages: u64?,
    file_pmd_mapped: u64?,
    cma_total: u64?,
    cma_free: u64?,
    hugepages_total: u64?,
    hugepages_free: u64?,
    hugepages_rsvd: u64?,
    hugepages_surp: u64?,
    hugepagesize: u64?,
    hugetlb: u64?,
    direct_map_4k: u64?,
    direct_map_4m: u64?,
    direct_map_2m: u64?,
    direct_map_1g: u64?,

    pub static fn zeroed(): Meminfo {
        return Meminfo {
            mem_total: 0,
            mem_free: 0,
            mem_available: null,
            buffers: 0,
            cached: 0,
            swap_cached: 0,
            active: 0,
            inactive: 0,
            active_anon: null,
            inactive_anon: null,
            active_file: null,
            inactive_file: null,
            unevictable: null,
            mlocked: null,
            high_total: null,
            high_free: null,
            low_total: null,
            low_free: null,
            mmap_copy: null,
            swap_total: 0,
            swap_free: 0,
            dirty: 0,
            writeback: 0,
            anon_pages: null,
            mapped: 0,
            shmem: null,
            k_reclaimable: null,
            slab: 0,
            s_reclaimable: null,
            s_unreclaim: null,
            kernel_stack: null,
            page_tables: null,
            sec_page_tables: null,
            nfs_unstable: null,
            bounce: null,
            writeback_tmp: null,
            commit_limit: null,
            committed_as: 0,
            vmalloc_total: 0,
            vmalloc_used: 0,
            vmalloc_chunk: 0,
            percpu: null,
            hardware_corrupted: null,
            anon_hugepages: null,
            shmem_hugepages: null,
            shmem_pmd_mapped: null,
            file_hugepages: null,
            file_pmd_mapped: null,
            cma_total: null,
            cma_free: null,
            hugepages_total: null,
            hugepages_free: null,
            hugepages_rsvd: null,
            hugepages_surp: null,
            hugepagesize: null,
            hugetlb: null,
            direct_map_4k: null,
            direct_map_4m: null,
            direct_map_2m: null,
            direct_map_1g: null,
        };
    }

    pub static fn parse(data: []const u8): !Meminfo {
        let m = Meminfo.zeroed();
        let seen_total = false;
        let lines = LineIter.init(data);
        while (line := lines.next()) {
            const trimmed = trimAscii(line);
            if (trimmed.len == 0) { continue; }
            const pair = splitOnce(trimmed, ':') orelse continue;
            const key = trimAscii(pair.left);
            const raw_val = trimAscii(pair.right);

            if (std.mem.eql(u8, key, "MemTotal")) {
                m.mem_total = try parseKiBToBytes(raw_val);
                seen_total = true;
            }
            if (std.mem.eql(u8, key, "MemFree")) {
                m.mem_free = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "MemAvailable")) {
                m.mem_available = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Buffers")) {
                m.buffers = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Cached")) {
                m.cached = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "SwapCached")) {
                m.swap_cached = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Active")) {
                m.active = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Inactive")) {
                m.inactive = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Active(anon)")) {
                m.active_anon = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Inactive(anon)")) {
                m.inactive_anon = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Active(file)")) {
                m.active_file = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Inactive(file)")) {
                m.inactive_file = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Unevictable")) {
                m.unevictable = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Mlocked")) {
                m.mlocked = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "HighTotal")) {
                m.high_total = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "HighFree")) {
                m.high_free = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "LowTotal")) {
                m.low_total = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "LowFree")) {
                m.low_free = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "MmapCopy")) {
                m.mmap_copy = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "SwapTotal")) {
                m.swap_total = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "SwapFree")) {
                m.swap_free = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Dirty")) {
                m.dirty = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Writeback")) {
                m.writeback = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "AnonPages")) {
                m.anon_pages = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Mapped")) {
                m.mapped = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Shmem")) {
                m.shmem = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "KReclaimable")) {
                m.k_reclaimable = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Slab")) {
                m.slab = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "SReclaimable")) {
                m.s_reclaimable = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "SUnreclaim")) {
                m.s_unreclaim = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "KernelStack")) {
                m.kernel_stack = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "PageTables")) {
                m.page_tables = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "SecPageTables")) {
                m.sec_page_tables = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "NFS_Unstable")) {
                m.nfs_unstable = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Bounce")) {
                m.bounce = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "WritebackTmp")) {
                m.writeback_tmp = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "CommitLimit")) {
                m.commit_limit = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Committed_AS")) {
                m.committed_as = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "VmallocTotal")) {
                m.vmalloc_total = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "VmallocUsed")) {
                m.vmalloc_used = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "VmallocChunk")) {
                m.vmalloc_chunk = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Percpu")) {
                m.percpu = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "HardwareCorrupted")) {
                m.hardware_corrupted = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "AnonHugePages")) {
                m.anon_hugepages = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "ShmemHugePages")) {
                m.shmem_hugepages = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "ShmemPmdMapped")) {
                m.shmem_pmd_mapped = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "FileHugePages")) {
                m.file_hugepages = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "FilePmdMapped")) {
                m.file_pmd_mapped = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "CmaTotal")) {
                m.cma_total = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "CmaFree")) {
                m.cma_free = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "HugePages_Total")) {
                m.hugepages_total = try parseU64(raw_val);
            }
            if (std.mem.eql(u8, key, "HugePages_Free")) {
                m.hugepages_free = try parseU64(raw_val);
            }
            if (std.mem.eql(u8, key, "HugePages_Rsvd")) {
                m.hugepages_rsvd = try parseU64(raw_val);
            }
            if (std.mem.eql(u8, key, "HugePages_Surp")) {
                m.hugepages_surp = try parseU64(raw_val);
            }
            if (std.mem.eql(u8, key, "Hugepagesize")) {
                m.hugepagesize = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "Hugetlb")) {
                m.hugetlb = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "DirectMap4k")) {
                m.direct_map_4k = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "DirectMap4M")) {
                m.direct_map_4m = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "DirectMap2M")) {
                m.direct_map_2m = try parseKiBToBytes(raw_val);
            }
            if (std.mem.eql(u8, key, "DirectMap1G")) {
                m.direct_map_1g = try parseKiBToBytes(raw_val);
            }
        }
        if (!seen_total) {
            return error.Incomplete;
        }
        return m;
    }

    pub fn swapUsed(): u64 {
        if (_.swap_total >= _.swap_free) {
            return _.swap_total - _.swap_free;
        }
        return 0;
    }

    pub fn usedMemory(): u64 {
        const avail = _.mem_available orelse (_.mem_free + _.buffers + _.cached);
        if (_.mem_total >= avail) {
            return _.mem_total - avail;
        }
        return 0;
    }
}

// ============================================================================
// KPageFlags (/proc/kpageflags)
// ============================================================================

/// Bitflags for physical memory page frames from `/proc/kpageflags`.
pub struct PhysicalPageFlags {
    bits: u64,

    pub const LOCKED: u64 = 1 << 0;
    pub const ERROR: u64 = 1 << 1;
    pub const REFERENCED: u64 = 1 << 2;
    pub const UPTODATE: u64 = 1 << 3;
    pub const DIRTY: u64 = 1 << 4;
    pub const LRU: u64 = 1 << 5;
    pub const ACTIVE: u64 = 1 << 6;
    pub const SLAB: u64 = 1 << 7;
    pub const WRITEBACK: u64 = 1 << 8;
    pub const RECLAIM: u64 = 1 << 9;
    pub const BUDDY: u64 = 1 << 10;
    pub const MMAP: u64 = 1 << 11;
    pub const ANON: u64 = 1 << 12;
    pub const SWAPCACHE: u64 = 1 << 13;
    pub const SWAPBACKED: u64 = 1 << 14;
    pub const COMPOUND_HEAD: u64 = 1 << 15;
    pub const COMPOUND_TAIL: u64 = 1 << 16;
    pub const HUGE: u64 = 1 << 17;
    pub const UNEVICTABLE: u64 = 1 << 18;
    pub const HWPOISON: u64 = 1 << 19;
    pub const NOPAGE: u64 = 1 << 20;
    pub const KSM: u64 = 1 << 21;
    pub const THP: u64 = 1 << 22;
    pub const BALLOON: u64 = 1 << 23;
    pub const ZERO_PAGE: u64 = 1 << 24;
    pub const IDLE: u64 = 1 << 25;
    pub const PGTABLE: u64 = 1 << 26;

    pub static fn fromBits(raw: u64): PhysicalPageFlags {
        return PhysicalPageFlags { bits: raw };
    }

    pub static fn fromLeBytes(bytes: [8]u8): PhysicalPageFlags {
        return PhysicalPageFlags { bits: std.mem.readInt(u64, &bytes, .little) };
    }

    pub fn contains(mask: u64): bool {
        return (_.bits & mask) == mask;
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }
}

// ============================================================================
// Iomem (/proc/iomem)
// ============================================================================

/// A single physical address range entry from `/proc/iomem`.
pub struct PhysicalMemoryMap {
    start_addr: u64,
    end_addr: u64,
    name: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
            _.name = &.{};
        }
    }

    pub fn sizeBytes(): u64 {
        if (_.end_addr >= _.start_addr) {
            return (_.end_addr - _.start_addr) + 1;
        }
        return 0;
    }
}

pub struct IomemEntry {
    indent: usize,
    map: PhysicalMemoryMap,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.map.deinit(alloc);
    }
}

/// Tree/list of physical memory regions from `/proc/iomem`.
pub struct Iomem {
    entries: std.ArrayListUnmanaged(IomemEntry),

    pub static fn parse(alloc: std.mem.Allocator, data: []const u8): !Iomem {
        let out = Iomem { entries: std.ArrayListUnmanaged(IomemEntry).empty };
        errdefer out.deinit(alloc);

        let lines = LineIter.init(data);
        while (line := lines.next()) {
            if (line.len == 0) { continue; }
            let spaces: usize = 0;
            while (spaces < line.len and line[spaces] == ' ') {
                spaces += 1;
            }
            const rest = trimAscii(line[spaces..]);
            if (rest.len == 0) { continue; }
            const colon = splitOnce(rest, ':') orelse continue;
            const dash = splitOnce(trimAscii(colon.left), '-') orelse continue;
            const start_a = try parseHexU64(dash.left);
            const end_a = try parseHexU64(dash.right);
            const name_c = try unsafe { alloc.dupe(u8, trimAscii(colon.right)) };
            try out.entries.append(alloc, IomemEntry {
                indent: spaces / 2,
                map: PhysicalMemoryMap {
                    start_addr: start_a,
                    end_addr: end_a,
                    name: name_c,
                },
            });
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(alloc); }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}
