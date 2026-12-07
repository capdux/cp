// Source: crates.io/page_size@0.6.0 (https://github.com/Elzair/page_size_rs, MIT/Apache-2.0) | Upstream LOC: 196 -> CP LOC: 202 (103.1%)
//
// Cross-platform retrieval of the current system's memory page size and
// memory allocation granularity, with lock-free atomic caching after the
// first query.
//
// Modern hardware and operating systems load data into RAM and transfer data
// between RAM and disk in discrete chunks called pages. Because the system
// page size does not change during process execution, `get()` and
// `get_granularity()` cache their results atomically on first invocation.

const std = @import("std");
const builtin = @import("builtin");

/// Default fallback page size (4 KiB) used on platforms without a dedicated
/// OS page-size query.
export const DEFAULT_PAGE_SIZE: usize = 4096;

/// WebAssembly linear memory page size (64 KiB) per the WebAssembly core
/// specification: https://webassembly.github.io/spec/core/exec/runtime.html#page-size
export const WASM_PAGE_SIZE: usize = 65536;

/// Global atomic cache for the system memory page size (0 = uninitialized).
let g_page_size = std.atomic.Value(usize).init(0);

/// Global atomic cache for the system allocation granularity (0 = uninitialized).
let g_granularity = std.atomic.Value(usize).init(0);

/// Retrieves the system's memory page size in bytes.
///
/// The result is cached atomically after the first call so subsequent calls
/// perform only a single relaxed atomic load.
export fn get() -> usize {
    return get_helper();
}

/// Retrieves the system's memory allocation granularity in bytes.
///
/// On Unix and WebAssembly targets, this matches the system page size.
/// On Windows, this reflects `SYSTEM_INFO.dwAllocationGranularity` (typically
/// 64 KiB). The result is cached atomically after the first call.
export fn get_granularity() -> usize {
    return get_granularity_helper();
}

/// CamelCase alias for `get_granularity()`.
export fn getGranularity() -> usize {
    return get_granularity_helper();
}

/// Resets the internal atomic caches (useful for deterministic testing).
export fn resetCache() {
    g_page_size.store(0, .release);
    g_granularity.store(0, .release);
}

/// Returns whether `addr` is aligned to the system memory page size.
export fn isPageAligned(addr: usize) -> bool {
    const ps = get();
    if (ps == 0) return false;
    return (addr % ps) == 0;
}

/// Rounds `size` up to the nearest multiple of the system page size.
export fn alignUp(size: usize) -> usize {
    const ps = get();
    if (ps <= 1) return size;
    const rem = size % ps;
    if (rem == 0) return size;
    return size + (ps - rem);
}

/// Rounds `size` down to the nearest multiple of the system page size.
export fn alignDown(size: usize) -> usize {
    const ps = get();
    if (ps <= 1) return size;
    return size - (size % ps);
}

/// Returns the minimum number of memory pages required to hold `size` bytes.
export fn pageCount(size: usize) -> usize {
    if (size == 0) return 0;
    const ps = get();
    if (ps == 0) return 0;
    return (size + ps - 1) / ps;
}

// ============================================================================
// Internal Cached Dispatch Helpers
// ============================================================================

fn get_helper() -> usize {
    const cached = g_page_size.load(.acquire);
    if (cached != 0) {
        return cached;
    }
    const detected = detect_page_size();
    const value = if (detected > 0) detected else DEFAULT_PAGE_SIZE;
    * = g_page_size.cmpxchgStrong(0, value, .acq_rel, .acquire);
    return g_page_size.load(.acquire);
}

fn get_granularity_helper() -> usize {
    const cached = g_granularity.load(.acquire);
    if (cached != 0) {
        return cached;
    }
    const detected = detect_granularity();
    const value = if (detected > 0) detected else DEFAULT_PAGE_SIZE;
    * = g_granularity.cmpxchgStrong(0, value, .acq_rel, .acquire);
    return g_granularity.load(.acquire);
}

// ============================================================================
// Platform-Specific Detection Backends
// ============================================================================

/// Detects the current platform's raw page size without consulting the cache.
export fn detect_page_size() -> usize {
    if (comptime is_unix()) {
        return unix_get();
    } else if (comptime is_wasm()) {
        return wasm_get();
    } else if (comptime is_windows()) {
        return windows_get();
    } else {
        return stub_get();
    }
}

/// Detects the current platform's raw allocation granularity without consulting
/// the cache.
export fn detect_granularity() -> usize {
    if (comptime is_unix()) {
        // Unix does not have a distinct allocation granularity; page size is used.
        return unix_get();
    } else if (comptime is_wasm()) {
        // WebAssembly uses a fixed 64 KiB page size and granularity.
        return wasm_get_granularity();
    } else if (comptime is_windows()) {
        return windows_get_granularity();
    } else {
        return stub_get();
    }
}

fn is_unix() -> bool {
    return switch (builtin.os.tag) {
        .linux, .macos, .freebsd, .netbsd, .openbsd, .dragonfly, .haiku, .illumos, .aix => true,
        else => false,
    };
}

fn is_wasm() -> bool {
    return (builtin.cpu.arch == .wasm32 or builtin.cpu.arch == .wasm64) and
        builtin.os.tag != .emscripten;
}

fn is_windows() -> bool {
    return builtin.os.tag == .windows;
}

// Unix Section: queries the OS runtime page size via std.heap.pageSize()
// (which uses auxiliary vector AT_PAGESZ on Linux and sysconf/_SC_PAGESIZE
// or vm_page_size on BSD/macOS).
export fn unix_get() -> usize {
    const ps = std.heap.pageSize();
    return if (ps > 0) ps else DEFAULT_PAGE_SIZE;
}

// WebAssembly Section: 64 KiB fixed page size per WebAssembly Core Spec.
export fn wasm_get() -> usize {
    return WASM_PAGE_SIZE;
}

export fn wasm_get_granularity() -> usize {
    return WASM_PAGE_SIZE;
}

// Windows Section: queries SYSTEM_INFO.dwPageSize / dwAllocationGranularity.
export fn windows_get() -> usize {
    if (comptime builtin.os.tag == .windows) {
        let info: std.os.windows.SYSTEM_INFO = undefined;
        std.os.windows.kernel32.GetSystemInfo(&info);
        return @as(usize, info.dwPageSize);
    }
    return DEFAULT_PAGE_SIZE;
}

export fn windows_get_granularity() -> usize {
    if (comptime builtin.os.tag == .windows) {
        let info: std.os.windows.SYSTEM_INFO = undefined;
        std.os.windows.kernel32.GetSystemInfo(&info);
        return @as(usize, info.dwAllocationGranularity);
    }
    return 65536;
}

// Stub Section: fallback for embedded / freestanding / unknown targets.
export fn stub_get() -> usize {
    return DEFAULT_PAGE_SIZE;
}
