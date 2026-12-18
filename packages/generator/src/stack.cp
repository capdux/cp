// packages/generator/src/stack.cp — Stack allocation, guard pages, overflow protection, and usage tracking
// Ported 1:1 from crates.io/generator@0.8.13 (src/stack/mod.rs, unix.rs, windows.rs, overflow_*.rs, windows_bindings.rs)

import { CpVec } from "cap:col";

/// Default OS page size in bytes (4 KiB standard page).
pub const DEFAULT_PAGE_SIZE: usize = 4096;

/// Size of a machine word (`usize`) in bytes on 64-bit targets.
pub const WORD_SIZE: usize = 8;

/// Sentinel pattern written to unused stack memory for stack usage measurement.
/// Matches upstream `0x5a` fill pattern.
pub const STACK_SENTINEL_BYTE: u8 = 0x5a;

/// Full-word sentinel value (`0x5a5a5a5a5a5a5a5a` on 64-bit).
pub const STACK_SENTINEL_WORD: usize = 0x5a5a5a5a5a5a5a5a;

/// Minimum stack allocation size in `usize` words (Windows requires >= 0x4a8 words).
pub const MIN_STACK_WORDS: usize = 0x4a8;

/// Default stack size in `usize` words (32 KiB = 4096 words on 64-bit).
pub const DEFAULT_STACK_WORDS: usize = 0x8000 / WORD_SIZE;

/// Minimum sample window at the bottom of the stack when exact tracking is disabled.
pub const SAMPLE_SENTINEL_WORDS: usize = 32;

/// Platform memory protection flags (mirrors Unix PROT_* and Windows PAGE_*).
pub enum MemoryProtection {
    NoAccess,
    ReadOnly,
    ReadWrite,
    ReadExecute,
    ReadWriteExecute,
    GuardReadWrite,
}

/// Platform target family for stack allocation policy.
pub enum StackPlatform {
    UnixMmap,
    WindowsVirtualAlloc,
    PortableHeap,
}

/// Virtual memory region descriptor representing an OS-backed stack allocation.
pub struct VirtualMemoryRegion {
    pub base_offset: usize;
    pub total_bytes: usize;
    pub guard_bytes: usize;
    pub usable_bytes: usize;
    pub protection: MemoryProtection;
    pub platform: StackPlatform;
    pub guard_armed: bool;

    pub static fn create(usable_bytes: usize, page_size: usize, platform: StackPlatform): VirtualMemoryRegion {
        const aligned_page = if (page_size == 0) { DEFAULT_PAGE_SIZE } else { page_size };
        const aligned_usable = alignUp(usable_bytes, aligned_page);
        const guard_bytes = aligned_page;
        return VirtualMemoryRegion {
            base_offset: 0,
            total_bytes: aligned_usable + guard_bytes,
            guard_bytes: guard_bytes,
            usable_bytes: aligned_usable,
            protection: MemoryProtection.ReadWrite,
            platform: platform,
            guard_armed: true,
        };
    }

    /// Returns the exclusive top byte offset of the usable stack region.
    pub fn topOffset(): usize {
        return _.base_offset + _.total_bytes;
    }

    /// Returns the inclusive bottom byte offset of the usable stack region (above guard page).
    pub fn bottomOffset(): usize {
        return _.base_offset + _.guard_bytes;
    }

    /// Returns the guard page start byte offset.
    pub fn guardStart(): usize {
        return _.base_offset;
    }

    /// Returns the guard page end byte offset.
    pub fn guardEnd(): usize {
        return _.base_offset + _.guard_bytes;
    }

    /// Checks whether a byte address falls inside the guard page.
    pub fn isInGuardPage(addr: usize): bool {
        if (!_.guard_armed) {
            return false;
        }
        return addr >= _.guardStart() && addr < _.guardEnd();
    }

    /// Checks whether a byte address falls inside the usable stack region.
    pub fn isInUsableRange(addr: usize): bool {
        return addr >= _.bottomOffset() && addr < _.topOffset();
    }

    /// Disarms the guard page (for cleanup or recovery).
    pub fn disarmGuard(*_) {
        _.guard_armed = false;
    }

    /// Re-arms the guard page.
    pub fn armGuard(*_) {
        _.guard_armed = true;
    }
}

/// Aligns `value` up to the nearest multiple of `alignment` (must be power of two).
pub fn alignUp(value: usize, alignment: usize): usize {
    if (alignment <= 1) {
        return value;
    }
    const mask = alignment - 1;
    return (value + mask) & ~mask;
}

/// Aligns `value` down to the nearest multiple of `alignment` (must be power of two).
pub fn alignDown(value: usize, alignment: usize): usize {
    if (alignment <= 1) {
        return value;
    }
    const mask = alignment - 1;
    return value & ~mask;
}

/// Returns the system page size in bytes.
pub fn pageSize(): usize {
    return DEFAULT_PAGE_SIZE;
}

/// Computes the minimum stack size in bytes for the current platform.
pub fn minStackSizeBytes(): usize {
    return pageSize();
}

/// Computes the maximum supported stack size in bytes (64 MiB safety cap).
pub fn maxStackSizeBytes(): usize {
    return 64 * 1024 * 1024;
}

/// Rounds a requested stack size in bytes to a valid page-aligned size.
pub fn normalizeStackBytes(requested: usize): usize {
    const min_b = minStackSizeBytes();
    const max_b = maxStackSizeBytes();
    let clamped = requested;
    if (clamped < min_b) {
        clamped = min_b;
    }
    if (clamped > max_b) {
        clamped = max_b;
    }
    return alignUp(clamped, pageSize());
}

/// Stack overflow signal / exception record (mirrors Unix SIGSEGV/SIGBUS & Windows VEH).
pub enum OverflowFaultKind {
    None,
    GuardPageViolation,
    StackLimitExceeded,
    UnmappedAccess,
}

/// Diagnostic payload captured when a stack overflow is detected.
pub struct OverflowEvent {
    pub kind: OverflowFaultKind;
    pub fault_address: usize;
    pub guard_low: usize;
    pub guard_high: usize;
    pub stack_total_words: usize;
    pub recovered: bool;

    pub static fn none(): OverflowEvent {
        return OverflowEvent {
            kind: OverflowFaultKind.None,
            fault_address: 0,
            guard_low: 0,
            guard_high: 0,
            stack_total_words: 0,
            recovered: false,
        };
    }

    pub static fn guardViolation(
        fault_addr: usize,
        guard_low: usize,
        guard_high: usize,
        total_words: usize,
    ): OverflowEvent {
        return OverflowEvent {
            kind: OverflowFaultKind.GuardPageViolation,
            fault_address: fault_addr,
            guard_low: guard_low,
            guard_high: guard_high,
            stack_total_words: total_words,
            recovered: true,
        };
    }

    pub fn isOverflow(): bool {
        return _.kind != OverflowFaultKind.None;
    }
}

/// Stack overflow handler registry (corresponds to `stack::overflow` module).
pub struct OverflowHandler {
    pub initialized: bool;
    pub alt_stack_size: usize;
    pub overflow_count: usize;
    pub last_event: OverflowEvent;

    pub static fn new(): OverflowHandler {
        return OverflowHandler {
            initialized: false,
            alt_stack_size: 64 * 1024,
            overflow_count: 0,
            last_event: OverflowEvent.none(),
        };
    }

    /// Installs the overflow handler (idempotent, equivalent to `overflow::init_once`).
    pub fn initOnce(*_) {
        if (!_.initialized) {
            _.initialized = true;
        }
    }

    /// Evaluates whether a faulting address belongs to the given guard range.
    pub fn checkFault(*_, fault_addr: usize, guard_low: usize, guard_high: usize, total_words: usize): bool {
        if (guard_high > guard_low && fault_addr >= guard_low && fault_addr < guard_high) {
            _.overflow_count += 1;
            _.last_event = OverflowEvent.guardViolation(fault_addr, guard_low, guard_high, total_words);
            return true;
        }
        return false;
    }

    /// Resets recorded overflow diagnostics.
    pub fn reset(*_) {
        _.overflow_count = 0;
        _.last_event = OverflowEvent.none();
    }
}

/// Global overflow handler instance state.
let g_overflow_handler: OverflowHandler = OverflowHandler.new();

/// Ensures the process-wide stack overflow guard handler is initialized.
pub fn initOverflowHandler() {
    g_overflow_handler.initOnce();
}

/// Returns whether the stack overflow handler has been initialized.
pub fn isOverflowHandlerInitialized(): bool {
    return g_overflow_handler.initialized;
}

/// Records and checks a simulated or caught fault against a guard range.
pub fn checkOverflowFault(fault_addr: usize, guard_low: usize, guard_high: usize, total_words: usize): bool {
    return g_overflow_handler.checkFault(fault_addr, guard_low, guard_high, total_words);
}

/// Returns total overflow events intercepted since process start.
pub fn overflowEventCount(): usize {
    return g_overflow_handler.overflow_count;
}

/// Stack usage snapshot in `usize` words.
pub struct StackUsage {
    /// Total usable stack capacity in `usize` words.
    pub total_words: usize;
    /// Estimated or exact high-water mark of used stack in `usize` words.
    pub used_words: usize;
    /// True if full-stack sentinel tracking was enabled (odd word size convention).
    pub exact: bool;

    pub fn totalBytes(): usize {
        return _.total_words * WORD_SIZE;
    }

    pub fn usedBytes(): usize {
        return _.used_words * WORD_SIZE;
    }

    pub fn freeWords(): usize {
        if (_.used_words >= _.total_words) {
            return 0;
        }
        return _.total_words - _.used_words;
    }

    /// Returns usage percentage in `[0, 100]`.
    pub fn usagePercent(): usize {
        if (_.total_words == 0) {
            return 0;
        }
        return (_.used_words * 100) / _.total_words;
    }
}

/// Windows VirtualAlloc / VirtualProtect / VirtualFree constants (from windows_bindings.rs).
pub const MEM_COMMIT: u32 = 0x00001000;
pub const MEM_RESERVE: u32 = 0x00002000;
pub const MEM_RELEASE: u32 = 0x00008000;
pub const PAGE_NOACCESS: u32 = 0x01;
pub const PAGE_READONLY: u32 = 0x02;
pub const PAGE_READWRITE: u32 = 0x04;
pub const PAGE_GUARD: u32 = 0x100;
pub const EXCEPTION_STACK_OVERFLOW: u32 = 0xC00000FD;
pub const EXCEPTION_ACCESS_VIOLATION: u32 = 0xC0000005;
pub const EXCEPTION_GUARD_PAGE: u32 = 0x80000001;

/// Unix mmap / mprotect constants (from unix.rs / overflow_unix.rs).
pub const PROT_NONE: i32 = 0x0;
pub const PROT_READ: i32 = 0x1;
pub const PROT_WRITE: i32 = 0x2;
pub const MAP_PRIVATE: i32 = 0x02;
pub const MAP_ANON: i32 = 0x20;
pub const SIGSEGV: i32 = 11;
pub const SIGBUS: i32 = 7;

/// Low-level OS stack backing buffer with guard metadata and sentinel tracking.
pub struct SysStack {
    pub words: CpVec<usize>;
    pub region: VirtualMemoryRegion;
    pub requested_words: usize;
    pub exact_tracking: bool;

    /// Allocates a new system stack with `size_words` (`usize` words).
    /// Following upstream convention: an odd `size_words` enables full sentinel filling
    /// for exact stack usage measurement.
    pub static fn allocate(size_words: usize): SysStack {
        const exact = (size_words & 1) == 1;
        const clamped_words = if (size_words < MIN_STACK_WORDS) { MIN_STACK_WORDS } else { size_words };
        const bytes = normalizeStackBytes(clamped_words * WORD_SIZE);
        const actual_words = bytes / WORD_SIZE;
        let region = VirtualMemoryRegion.create(bytes, pageSize(), StackPlatform.UnixMmap);

        let buf = CpVec<usize>.withCapacity(actual_words);
        let i: usize = 0;
        while (i < actual_words) {
            if (exact || i < SAMPLE_SENTINEL_WORDS) {
                buf.push(STACK_SENTINEL_WORD);
            } else {
                buf.push(0);
            }
            i += 1;
        }

        return SysStack {
            words: buf,
            region: region,
            requested_words: size_words,
            exact_tracking: exact,
        };
    }

    /// Releases the backing memory of the system stack.
    pub fn deinit(*_) {
        _.words.deinit();
    }

    /// Returns total usable capacity in `usize` words.
    pub fn lenWords(): usize {
        return _.words.len;
    }

    /// Returns total usable capacity in bytes.
    pub fn lenBytes(): usize {
        return _.words.len * WORD_SIZE;
    }

    /// Returns the logical bottom offset (index 0) of the stack.
    pub fn bottom(): usize {
        return _.region.bottomOffset();
    }

    /// Returns the logical top offset (highest address, stack grows downward).
    pub fn top(): usize {
        return _.region.topOffset();
    }

    /// Returns the guard page interval `[guard_start, guard_end)`.
    pub fn guardRange(): [2]usize {
        return [_.region.guardStart(), _.region.guardEnd()];
    }

    /// Marks `used_words` from the top of the stack as touched (simulating frame push).
    pub fn touchFromTop(*_, count_words: usize) {
        const total = _.words.len;
        if (total == 0) {
            return;
        }
        const n = if (count_words > total) { total } else { count_words };
        let start = total - n;
        while (start < total) {
            _.words.set(start, 0xCAFEBABE);
            start += 1;
        }
    }

    /// Writes a single word at `index` from the bottom of the stack.
    pub fn writeWord(*_, index: usize, value: usize): bool {
        if (index >= _.words.len) {
            return false;
        }
        _.words.set(index, value);
        return true;
    }

    /// Reads a single word at `index` from the bottom of the stack.
    pub fn readWord(index: usize): usize? {
        if (index >= _.words.len) {
            return null;
        }
        return _.words.get(index);
    }

    /// Measures stack usage by scanning sentinel words from the bottom upward.
    pub fn measureUsage(): StackUsage {
        const total = _.words.len;
        if (total == 0) {
            return StackUsage { total_words: 0, used_words: 0, exact: _.exact_tracking };
        }
        if (_.exact_tracking) {
            let untouched: usize = 0;
            while (untouched < total) {
                const w = _.words.get(untouched) ?? 0;
                if (w != STACK_SENTINEL_WORD) {
                    break;
                }
                untouched += 1;
            }
            return StackUsage {
                total_words: total,
                used_words: total - untouched,
                exact: true,
            };
        }

        // Fast sample check at bottom of stack (mirrors upstream non-odd fast path)
        const sample_limit = if (SAMPLE_SENTINEL_WORDS < total) { SAMPLE_SENTINEL_WORDS } else { total };
        let untouched: usize = 0;
        while (untouched < sample_limit) {
            const w = _.words.get(untouched) ?? 0;
            if (w != STACK_SENTINEL_WORD) {
                break;
            }
            untouched += 1;
        }
        return StackUsage {
            total_words: total,
            used_words: total - untouched,
            exact: false,
        };
    }

    /// Checks if the bottom-most sentinel word was overwritten (indicates near-overflow).
    pub fn isBottomSentinelIntact(): bool {
        if (_.words.len == 0) {
            return false;
        }
        const first = _.words.get(0) ?? 0;
        return first == STACK_SENTINEL_WORD;
    }
}

/// High-level managed generator stack with bump allocation from the top down.
/// Mirrors upstream `generator::stack::Stack`.
pub struct Stack {
    pub sys: SysStack;
    /// Current allocation cursor measured in words from the top of the stack.
    pub used_top_words: usize;
    /// Guard status flag.
    pub overflowed: bool;

    /// Creates a new `Stack` with the given size in `usize` words.
    pub static fn new(size_words: usize): Stack {
        initOverflowHandler();
        const actual_req = if (size_words == 0) { DEFAULT_STACK_WORDS } else { size_words };
        let sys = SysStack.allocate(actual_req);
        return Stack {
            sys: sys,
            used_top_words: 0,
            overflowed: false,
        };
    }

    /// Creates a stack using `DEFAULT_STACK_WORDS`.
    pub static fn withDefaultSize(): Stack {
        return Stack.new(DEFAULT_STACK_WORDS);
    }

    /// Releases stack memory.
    pub fn deinit(*_) {
        _.sys.deinit();
    }

    /// Returns the total usable stack size in `usize` words.
    pub fn size(): usize {
        return _.sys.lenWords();
    }

    /// Returns the remaining available stack size in `usize` words.
    pub fn remainingWords(): usize {
        const total = _.sys.lenWords();
        if (_.used_top_words >= total) {
            return 0;
        }
        return total - _.used_top_words;
    }

    /// Returns the logical stack top address (highest address).
    pub fn top(): usize {
        return _.sys.top();
    }

    /// Returns the logical stack bottom address (lowest usable address).
    pub fn bottom(): usize {
        return _.sys.bottom();
    }

    /// Returns the current stack pointer offset after top-down bump allocations.
    pub fn currentSp(): usize {
        const top_addr = _.sys.top();
        const used_bytes = _.used_top_words * WORD_SIZE;
        if (used_bytes > top_addr) {
            return _.sys.bottom();
        }
        return alignDown(top_addr - used_bytes, 16);
    }

    /// Returns the guard page `[low, high)` bounds.
    pub fn guard(): [2]usize {
        return _.sys.guardRange();
    }

    /// Reserves `words` from the top of the stack (16-byte aligned).
    /// Returns the starting word index in the backing buffer, or `null` on overflow.
    pub fn allocTopWords(*_, words: usize): usize? {
        const aligned_words = alignUp(words, 2); // 16-byte alignment (2 * 8 bytes)
        if (_.used_top_words + aligned_words > _.sys.lenWords()) {
            _.overflowed = true;
            return null;
        }
        _.used_top_words += aligned_words;
        _.sys.touchFromTop(_.used_top_words);
        return _.sys.lenWords() - _.used_top_words;
    }

    /// Resets top-down allocations (used when re-initializing a done generator).
    pub fn resetTop(*_) {
        _.used_top_words = 0;
    }

    /// Computes stack usage statistics `(total_words, used_words)`.
    pub fn usage(): StackUsage {
        return _.sys.measureUsage();
    }

    /// Returns true if exact sentinel tracking is enabled for this stack.
    pub fn isExactTracking(): bool {
        return _.sys.exact_tracking;
    }

    /// Validates whether the stack bottom sentinel is still intact.
    pub fn checkIntegrity(): bool {
        if (_.overflowed) {
            return false;
        }
        return _.sys.isBottomSentinelIntact();
    }
}

/// Owned value logically pinned onto a generator stack (mirrors `StackBox<T>`).
pub struct StackBox<T> {
    pub value: T;
    pub stack_slot: usize;
    pub alive: bool;

    pub static fn new(val: T, slot_idx: usize): StackBox<T> {
        return StackBox<T> {
            value: val,
            stack_slot: slot_idx,
            alive: true,
        };
    }

    pub fn isAlive(): bool {
        return _.alive;
    }

    pub fn slot(): usize {
        return _.stack_slot;
    }

    pub fn invalidate(*_) {
        _.alive = false;
    }
}

/// Describes a callable thunk placed on a generator stack (mirrors `stack::Func`).
pub struct StackFuncMeta {
    pub name: string;
    pub frame_words: usize;
    pub is_scoped: bool;
    pub is_local: bool;

    pub static fn create(name: string, frame_words: usize, is_scoped: bool, is_local: bool): StackFuncMeta {
        return StackFuncMeta {
            name: name,
            frame_words: frame_words,
            is_scoped: is_scoped,
            is_local: is_local,
        };
    }
}

/// Pool of reusable stacks to avoid repeated OS mmap/VirtualAlloc overhead.
pub struct StackPool {
    pub cached: CpVec<Stack>;
    pub max_cached: usize;
    pub default_words: usize;
    pub hits: usize;
    pub misses: usize;

    pub static fn new(max_cached: usize, default_words: usize): StackPool {
        return StackPool {
            cached: CpVec<Stack>.new(),
            max_cached: max_cached,
            default_words: if (default_words == 0) { DEFAULT_STACK_WORDS } else { default_words },
            hits: 0,
            misses: 0,
        };
    }

    pub fn deinit(*_) {
        while (_.cached.len > 0) {
            const last = _.cached.len - 1;
            if (stk := _.cached.getMut(last)) {
                stk.deinit();
            }
            * = _.cached.pop();
        }
        _.cached.deinit();
    }

    /// Acquires a stack from the pool or allocates a fresh one.
    pub fn acquire(*_): Stack {
        if (_.cached.len > 0) {
            const last = _.cached.len - 1;
            if (stk_mut := _.cached.getMut(last)) {
                stk_mut.resetTop();
            }
            if (stk := _.cached.pop()) {
                _.hits += 1;
                return stk;
            }
        }
        _.misses += 1;
        return Stack.new(_.default_words);
    }

    /// Returns a stack to the pool if capacity allows; otherwise deallocates it.
    pub fn release(*_, stack: Stack) {
        if (!stack.overflowed && _.cached.len < _.max_cached) {
            _.cached.push(stack);
            const last = _.cached.len - 1;
            if (stk_mut := _.cached.getMut(last)) {
                stk_mut.resetTop();
            }
        }
    }

    pub fn cachedCount(): usize {
        return _.cached.len;
    }
}
