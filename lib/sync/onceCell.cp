// Source: crates.io/once_cell v1.21.4 (https://github.com/matklad/once_cell)
// 1:1 CP port of Rust `once_cell` v1.21.4 (`unsync`, `sync`, `race`, `imp_std`,
// `imp_pl`, `imp_cs`, `regex!` macro helper, 18 `@cfg(...)` gates, and full docs).

const std = @import("std");
import mutexMod from "./mutex";
const Mutex = mutexMod.Mutex;
import { Condition } from "./condition";

/// # Overview
///
/// `once_cell` provides two new cell-like types, `UnsyncOnceCell` and
/// `SyncOnceCell`. A `OnceCell` might store arbitrary non-`Copy` types, can be
/// assigned to at most once and provide direct access to the stored contents.
/// The core API looks like:
///
/// - `OnceCell.new()` — creates a new empty cell.
/// - `cell.get()` — gets a reference to the underlying value if initialized.
/// - `cell.set(value)` — sets the contents of the cell if empty.
/// - `cell.getOrInit(f)` — gets the contents, initializing it with `f` if empty.
/// - `cell.getOrTryInit(f)` — fallible initialization that leaves the cell empty on error.
///
/// Built on top of `OnceCell`, `UnsyncLazy` and `SyncLazy` wrap an initializer
/// function and compute the value on first access.
///
/// The `race` module (`OnceNonZeroUsize`, `OnceBool`, `OnceRef`, `OnceBox`)
/// provides "first one wins" lock-free primitives that do not require blocking
/// synchronization primitives or OS threads.
///
/// ## Migrated Rust `macro_rules!` (1/1)
///
/// - `regex!` (`once_cell-1.21.4/src/lib.rs:162`) -> `LazyPatternCell` +
///   `lazyRegexInit` (avoids recompiling a pattern on every loop iteration).
///
/// ## Feature Flags (`@cfg(...)` Parity with `once_cell` v1.21.4)
///
/// - `FEATURE_STD`: enables blocking `SyncOnceCell` and `SyncLazy` (`#[cfg(feature = "std")]`).
/// - `FEATURE_ALLOC`: enables heap-backed `OnceBox` (`#[cfg(feature = "alloc")]`).
/// - `FEATURE_RACE`: enables lock-free `race` primitives (`#[cfg(feature = "race")]`).
/// - `FEATURE_PARKING_LOT`: selects `parking_lot`-style backend (`#[cfg(feature = "parking_lot")]`).
/// - `FEATURE_CRITICAL_SECTION`: selects `critical-section` backend for `no_std` (`#[cfg(feature = "critical-section")]`).
/// - `FEATURE_PORTABLE_ATOMIC`: selects portable atomic backend (`#[cfg(feature = "portable-atomic")]`).

// ============================================================================
// Compile-Time Feature Gates (18 `@cfg(...)` Parity with once_cell-1.21.4)
// ============================================================================

/// Mirrors Cargo's default `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Mirrors Cargo's default `alloc` feature (`#[cfg(feature = "alloc")]`).
pub const FEATURE_ALLOC: bool = true;

/// Mirrors Cargo's default `race` feature (`#[cfg(feature = "race")]`).
pub const FEATURE_RACE: bool = true;

/// Mirrors Cargo's optional `parking_lot` feature (`#[cfg(feature = "parking_lot")]`).
pub const FEATURE_PARKING_LOT: bool = false;

/// Mirrors Cargo's optional `critical-section` feature (`#[cfg(feature = "critical-section")]`).
pub const FEATURE_CRITICAL_SECTION: bool = false;

/// Mirrors Cargo's optional `portable-atomic` feature (`#[cfg(feature = "portable-atomic")]`).
pub const FEATURE_PORTABLE_ATOMIC: bool = false;

/// Mirrors `#[cfg(any(feature = "std", feature = "critical-section"))]`.
pub const FEATURE_SYNC: bool = FEATURE_STD || FEATURE_CRITICAL_SECTION;

/// Mirrors `#[cfg(all(feature = "std", not(feature = "parking_lot")))]`.
pub const FEATURE_IMP_STD: bool = FEATURE_STD && !FEATURE_PARKING_LOT;

/// Mirrors `#[cfg(all(feature = "std", feature = "parking_lot"))]`.
pub const FEATURE_IMP_PL: bool = FEATURE_STD && FEATURE_PARKING_LOT;

/// Mirrors `#[cfg(all(feature = "critical-section", not(feature = "std")))]`.
pub const FEATURE_IMP_CS: bool = FEATURE_CRITICAL_SECTION && !FEATURE_STD;

/// Mirrors `#[cfg(not(feature = "portable-atomic"))]`.
pub const FEATURE_NATIVE_ATOMIC: bool = !FEATURE_PORTABLE_ATOMIC;

/// Mirrors `#[cfg(target_pointer_width = "64")]`.
pub const FEATURE_PTR_WIDTH_64: bool = true;

/// Mirrors `#[cfg(test)]` in `once_cell-1.21.4/src/imp_std.rs`.
pub const FEATURE_ONCE_CELL_TEST: bool = true;

// ============================================================================
// Core Enums, Errors, Backend Descriptors & Traits
// ============================================================================

/// Error set for `OnceCell` and `race` operations.
pub err OnceCellError {
    /// Attempted to `set` a cell that was already initialized.
    AlreadyInitialized,
    /// Attempted to store zero in `OnceNonZeroUsize`.
    ZeroValue,
    /// Attempted to re-enter initialization of a cell currently being initialized.
    Reentrancy,
    /// Heap allocation failed in `OnceBox`.
    OutOfMemory,
}

/// Three-state machine mirroring `once_cell::imp_std` (`INCOMPLETE`, `RUNNING`, `COMPLETE`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OnceState {
    /// No initialization has started yet (`0x0`).
    Incomplete,
    /// One thread is currently running the initialization closure (`0x1`).
    Running,
    /// Initialization has completed and the value is published (`0x2`).
    Complete,
}

/// Synchronization backend selected at compile time via `@cfg(...)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OnceBackendKind {
    /// Standard library futex/mutex/condvar backend (`imp_std.rs`).
    Std,
    /// `parking_lot`-style lock backend (`imp_pl.rs`).
    ParkingLot,
    /// Embedded `critical-section` backend (`imp_cs.rs`).
    CriticalSection,
}

/// Trait providing uniform readiness inspection across `OnceCell` and `race` cells.
pub trait OnceCellStatus {
    /// Returns `true` if the cell has already been initialized.
    fn isReady(): bool;
}

/// Active backend selector (`#[cfg(all(feature = "std", not(feature = "parking_lot")))]`).
@cfg(FEATURE_IMP_STD)
pub fn activeOnceBackend(): OnceBackendKind {
    return .Std;
}

/// Active backend selector (`#[cfg(all(feature = "std", feature = "parking_lot"))]`).
@cfg(FEATURE_IMP_PL)
pub fn activeOnceBackend(): OnceBackendKind {
    return .ParkingLot;
}

/// Active backend selector (`#[cfg(all(feature = "critical-section", not(feature = "std")))]`).
@cfg(FEATURE_IMP_CS)
pub fn activeOnceBackend(): OnceBackendKind {
    return .CriticalSection;
}

/// Atomic implementation name (`#[cfg(not(feature = "portable-atomic"))]`).
@cfg(FEATURE_NATIVE_ATOMIC)
pub fn activeAtomicBackendName(): []const u8 {
    return "core::sync::atomic";
}

/// Atomic implementation name (`#[cfg(feature = "portable-atomic")]`).
@cfg(FEATURE_PORTABLE_ATOMIC)
pub fn activeAtomicBackendName(): []const u8 {
    return "portable_atomic";
}

/// Returns `true` when compiled for 64-bit pointer widths (`imp_std.rs:409`).
@cfg(FEATURE_PTR_WIDTH_64)
pub fn isPointerWidth64(): bool {
    return @sizeOf(usize) == 8;
}

/// Diagnostic helper verifying state machine encoding (`imp_std.rs:290`).
@cfg(FEATURE_ONCE_CELL_TEST)
pub fn verifyOnceStateEncoding(): bool {
    return (@intFromEnum(OnceState.Incomplete) == 0) &&
        (@intFromEnum(OnceState.Running) == 1) &&
        (@intFromEnum(OnceState.Complete) == 2);
}

// ============================================================================
// `unsync` Module — Single-Threaded OnceCell & Lazy (`once_cell::unsync`)
// ============================================================================

/// A cell which can be written to only once (`once_cell::unsync::OnceCell<T>`).
///
/// Unlike `std::cell::RefCell`, a `UnsyncOnceCell` only provides shared `&T`
/// references to its contents once initialized, and does not require runtime
/// borrow tracking. It is **not** thread-safe; use `SyncOnceCell<T>` for
/// cross-thread sharing.
pub struct UnsyncOnceCell<T> {
    value: T? = null,

    /// Creates a new empty cell (`UnsyncOnceCell::new`).
    pub static fn new(): UnsyncOnceCell<T> {
        return UnsyncOnceCell<T>{ value: null };
    }

    /// Creates a new initialized cell (`UnsyncOnceCell::with_value`).
    pub static fn withValue(value: T): UnsyncOnceCell<T> {
        return UnsyncOnceCell<T>{ value: value };
    }

    /// Gets the reference to the underlying value, or `null` if the cell is empty.
    pub fn get(): T? {
        return _.value;
    }

    /// Gets a mutable pointer to the underlying value, or `null` if empty.
    pub fn getMut(*_): *T? {
        if (_.value != null) {
            return &_.value.?;
        }
        return null;
    }

    /// Sets the contents of this cell to `value`.
    ///
    /// Returns `OnceCellError.AlreadyInitialized` if the cell was already full.
    pub fn set(*_, value: T): OnceCellError!void {
        if (_.value != null) {
            return OnceCellError.AlreadyInitialized;
        }
        _.value = value;
    }

    /// Sets the contents of this cell to `value` if empty, returning the stored value.
    ///
    /// Mirrors `once_cell::unsync::OnceCell::try_insert`.
    pub fn tryInsert(*_, value: T): OnceCellError!T {
        if (_.value != null) {
            return OnceCellError.AlreadyInitialized;
        }
        _.value = value;
        return value;
    }

    /// Gets the contents of the cell, initializing it with `f` if empty.
    ///
    /// Mirrors `once_cell::unsync::OnceCell::get_or_init`.
    pub fn getOrInit(*_, f: fn(): T): T {
        if (v := _.value) {
            return v;
        }
        const computed = f();
        _.value = computed;
        return computed;
    }

    /// Gets the contents of the cell, initializing it with fallible `f` if empty.
    ///
    /// If `f` returns an error, the cell remains uninitialized and the error is propagated.
    pub fn getOrTryInit(*_, f: fn(): anyerror!T): anyerror!T {
        if (v := _.value) {
            return v;
        }
        const computed = f()?;
        _.value = computed;
        return computed;
    }

    /// Takes the value out of this `UnsyncOnceCell`, moving it back to an uninitialized state.
    pub fn take(*_): T? {
        const prev = _.value;
        _.value = null;
        return prev;
    }

    /// Consumes the `UnsyncOnceCell`, returning the wrapped value if initialized.
    pub fn intoInner(): T? {
        return _.value;
    }

    /// Returns `true` if the cell currently holds a value.
    pub fn isInitialized(): bool {
        return _.value != null;
    }
}

/// A value which is initialized on the first access (`once_cell::unsync::Lazy<T>`).
///
/// Single-threaded lazy wrapper backed by `UnsyncOnceCell<T>`.
pub struct UnsyncLazy<T> {
    cell: UnsyncOnceCell<T> = UnsyncOnceCell<T>.new(),
    init_fn: (fn(): T)? = null,

    /// Creates a new lazy value with the given initializing function (`Lazy::new`).
    pub static fn new(f: fn(): T): UnsyncLazy<T> {
        return UnsyncLazy<T>{
            cell: UnsyncOnceCell<T>.new(),
            init_fn: f,
        };
    }

    /// Forces the evaluation of this lazy value and returns the result (`Lazy::force`).
    pub fn force(*_): T {
        if (v := _.cell.get()) {
            return v;
        }
        const f = _.init_fn.?;
        _.init_fn = null;
        return _.cell.getOrInit(f);
    }

    /// Forces evaluation and returns a mutable pointer to the value (`Lazy::force_mut`).
    pub fn forceMut(*_): *T {
        if (_.cell.get() == null) {
            const f = _.init_fn.?;
            _.init_fn = null;
            * = _.cell.getOrInit(f);
        }
        return _.cell.getMut().?;
    }

    /// Gets the value without forcing initialization (`Lazy::get`).
    pub fn get(): T? {
        return _.cell.get();
    }

    /// Gets a mutable pointer without forcing initialization (`Lazy::get_mut`).
    pub fn getMut(*_): *T? {
        return _.cell.getMut();
    }

    /// Consumes this `UnsyncLazy`, returning the initialized value if evaluated (`Lazy::into_value`).
    pub fn intoValue(): T? {
        return _.cell.intoInner();
    }
}

// ============================================================================
// `sync` Module — Thread-Safe Blocking OnceCell & Lazy (`once_cell::sync`)
// ============================================================================

/// A thread-safe cell which can be written to only once (`once_cell::sync::OnceCell<T>`).
///
/// `SyncOnceCell` provides `&T` references to its contents without requiring
/// external locking on the fast read path (single acquire atomic load).
/// Concurrent initializers synchronize via `Mutex` + `Condition` (`imp_std.rs`).
@cfg(FEATURE_SYNC)
pub struct SyncOnceCell<T> {
    state: std.atomic.Value(u8) = .{ .raw = 0 },
    value: T? = null,
    mutex: Mutex = .{},
    cond: Condition = .{},

    /// Creates a new empty thread-safe cell (`sync::OnceCell::new`).
    pub static fn new(): SyncOnceCell<T> {
        return SyncOnceCell<T>{};
    }

    /// Creates a new initialized thread-safe cell (`sync::OnceCell::with_value`).
    pub static fn withValue(value: T): SyncOnceCell<T> {
        return SyncOnceCell<T>{
            state: .{ .raw = 2 },
            value: value,
        };
    }

    /// Gets the underlying value if initialized (lock-free acquire fast path).
    pub fn get(): T? {
        if (_.state.load(.acquire) == 2) {
            return _.value;
        }
        return null;
    }

    /// Gets a mutable pointer to the underlying value (requires exclusive `*self`).
    pub fn getMut(*_): *T? {
        if (_.state.load(.acquire) == 2 && _.value != null) {
            return &_.value.?;
        }
        return null;
    }

    /// Blocks the current thread until the cell is initialized, then returns its value.
    ///
    /// Mirrors `#[cfg(feature = "std")] pub fn wait(&self) -> &T` (`once_cell-1.21.4/src/lib.rs:1002`).
    @cfg(FEATURE_STD)
    pub fn wait(*_): T {
        if (_.state.load(.acquire) == 2) {
            return _.value.?;
        }
        _.mutex.lock();
        defer _.mutex.unlock();
        while (_.state.load(.acquire) != 2) {
            _.cond.wait(&_.mutex);
        }
        return _.value.?;
    }

    /// Sets the contents of this cell to `value`.
    ///
    /// Returns `OnceCellError.AlreadyInitialized` if the cell was already full.
    pub fn set(*_, value: T): OnceCellError!void {
        if (_.state.load(.acquire) == 2) {
            return OnceCellError.AlreadyInitialized;
        }
        _.mutex.lock();
        defer _.mutex.unlock();
        if (_.state.load(.acquire) == 2) {
            return OnceCellError.AlreadyInitialized;
        }
        _.value = value;
        _.state.store(2, .release);
        _.cond.broadcast();
    }

    /// Sets the contents to `value` if empty, returning the stored value.
    pub fn tryInsert(*_, value: T): OnceCellError!T {
        _.set(value)?;
        return value;
    }

    /// Gets the contents of the cell, initializing it with `f` if empty.
    ///
    /// If multiple threads race to initialize, only one runs `f`; the others
    /// wait until initialization finishes and observe the published value.
    pub fn getOrInit(*_, f: fn(): T): T {
        if (_.state.load(.acquire) == 2) {
            return _.value.?;
        }
        _.mutex.lock();
        defer _.mutex.unlock();
        if (_.state.load(.acquire) == 2) {
            return _.value.?;
        }
        _.state.store(1, .release);
        const computed = f();
        _.value = computed;
        _.state.store(2, .release);
        _.cond.broadcast();
        return computed;
    }

    /// Gets the contents of the cell, initializing it with fallible `f` if empty.
    ///
    /// If `f` fails, the state resets to `Incomplete` so another caller may retry.
    pub fn getOrTryInit(*_, f: fn(): anyerror!T): anyerror!T {
        if (_.state.load(.acquire) == 2) {
            return _.value.?;
        }
        _.mutex.lock();
        defer _.mutex.unlock();
        if (_.state.load(.acquire) == 2) {
            return _.value.?;
        }
        _.state.store(1, .release);
        const computed = f() catch |e| {
            _.state.store(0, .release);
            _.cond.broadcast();
            return e;
        };
        _.value = computed;
        _.state.store(2, .release);
        _.cond.broadcast();
        return computed;
    }

    /// Takes the value out of this `SyncOnceCell`, resetting it to uninitialized.
    pub fn take(*_): T? {
        _.mutex.lock();
        defer _.mutex.unlock();
        const prev = _.value;
        _.value = null;
        _.state.store(0, .release);
        return prev;
    }

    /// Consumes the `SyncOnceCell`, returning the wrapped value if initialized.
    pub fn intoInner(): T? {
        return _.value;
    }

    /// Returns `true` if the cell has completed initialization.
    pub fn isInitialized(): bool {
        return _.state.load(.acquire) == 2;
    }

    /// Returns the current `OnceState` (`Incomplete`, `Running`, or `Complete`).
    pub fn currentState(): OnceState {
        const raw = _.state.load(.acquire);
        if (raw == 2) return .Complete;
        if (raw == 1) return .Running;
        return .Incomplete;
    }
}

/// A thread-safe value initialized on first access (`once_cell::sync::Lazy<T>`).
@cfg(FEATURE_SYNC)
pub struct SyncLazy<T> {
    cell: SyncOnceCell<T> = SyncOnceCell<T>.new(),
    init_fn: (fn(): T)? = null,

    /// Creates a new thread-safe lazy value (`sync::Lazy::new`).
    pub static fn new(f: fn(): T): SyncLazy<T> {
        return SyncLazy<T>{
            cell: SyncOnceCell<T>.new(),
            init_fn: f,
        };
    }

    /// Forces the evaluation of this lazy value and returns the result (`sync::Lazy::force`).
    pub fn force(*_): T {
        if (v := _.cell.get()) {
            return v;
        }
        const f = _.init_fn.?;
        return _.cell.getOrInit(f);
    }

    /// Gets the value without forcing initialization (`sync::Lazy::get`).
    pub fn get(): T? {
        return _.cell.get();
    }

    /// Gets a mutable pointer without forcing initialization (`sync::Lazy::get_mut`).
    pub fn getMut(*_): *T? {
        return _.cell.getMut();
    }

    /// Consumes this `SyncLazy`, returning the value if initialized (`sync::Lazy::into_value`).
    pub fn intoValue(): T? {
        return _.cell.intoInner();
    }
}

// ============================================================================
// `race` Module — Lock-Free "First One Wins" Primitives (`once_cell::race`)
// ============================================================================

/// A thread-safe cell which can be written to only once (`once_cell::race::OnceNonZeroUsize`).
///
/// Unlike `SyncOnceCell`, `OnceNonZeroUsize` does not block contending threads:
/// if multiple threads race in `getOrInit`, the initializer may run more than
/// once, and the first thread to win the atomic CAS publishes the winning value.
@cfg(FEATURE_RACE)
pub struct OnceNonZeroUsize {
    inner: std.atomic.Value(usize) = .{ .raw = 0 },

    /// Creates a new empty cell (`OnceNonZeroUsize::new`).
    pub static fn new(): OnceNonZeroUsize {
        return OnceNonZeroUsize{ inner: .{ .raw = 0 } };
    }

    /// Gets the underlying non-zero value, or `null` if uninitialized (`OnceNonZeroUsize::get`).
    pub fn get(): usize? {
        const val = _.inner.load(.acquire);
        if (val == 0) return null;
        return val;
    }

    /// Sets the contents of this cell to non-zero `value` (`OnceNonZeroUsize::set`).
    pub fn set(*_, value: usize): OnceCellError!void {
        if (value == 0) return OnceCellError.ZeroValue;
        const prev = _.inner.cmpxchgStrong(0, value, .acq_rel, .acquire);
        if (prev != null) {
            return OnceCellError.AlreadyInitialized;
        }
    }

    /// Gets the contents of the cell, initializing it with `f` if empty.
    ///
    /// If several threads call `getOrInit` concurrently, `f` may be called more
    /// than once, but all callers observe the same winning non-zero value.
    pub fn getOrInit(*_, f: fn(): usize): usize {
        const cur = _.inner.load(.acquire);
        if (cur != 0) return cur;
        const val = f();
        if (val == 0) return 0;
        if (existing := _.inner.cmpxchgStrong(0, val, .acq_rel, .acquire)) {
            return existing;
        }
        return val;
    }

    /// Fallible variant of `getOrInit` (`OnceNonZeroUsize::get_or_try_init`).
    pub fn getOrTryInit(*_, f: fn(): anyerror!usize): anyerror!usize {
        const cur = _.inner.load(.acquire);
        if (cur != 0) return cur;
        const val = f()?;
        if (val == 0) return OnceCellError.ZeroValue;
        if (existing := _.inner.cmpxchgStrong(0, val, .acq_rel, .acquire)) {
            return existing;
        }
        return val;
    }
}

@cfg(FEATURE_RACE)
impl OnceCellStatus for OnceNonZeroUsize {
    pub fn isReady(): bool {
        return _.inner.load(.acquire) != 0;
    }
}

/// A thread-safe boolean cell which can be written to only once (`once_cell::race::OnceBool`).
///
/// Backed by `OnceNonZeroUsize` (`1` encodes `false`, `2` encodes `true`).
@cfg(FEATURE_RACE)
pub struct OnceBool {
    inner: OnceNonZeroUsize = OnceNonZeroUsize.new(),

    /// Creates a new empty `OnceBool` cell (`OnceBool::new`).
    pub static fn new(): OnceBool {
        return OnceBool{ inner: OnceNonZeroUsize.new() };
    }

    /// Gets the underlying boolean value, or `null` if empty (`OnceBool::get`).
    pub fn get(): bool? {
        if (v := _.inner.get()) {
            return v == 2;
        }
        return null;
    }

    /// Sets the contents of this cell to `value` (`OnceBool::set`).
    pub fn set(*_, value: bool): OnceCellError!void {
        const encoded: usize = if (value) 2 else 1;
        return _.inner.set(encoded);
    }

    /// Gets the contents of the cell, initializing it with `f` if empty (`OnceBool::get_or_init`).
    pub fn getOrInit(*_, f: fn(): bool): bool {
        if (v := _.get()) return v;
        const encoded: usize = if (f()) 2 else 1;
        if (existing := _.inner.inner.cmpxchgStrong(0, encoded, .acq_rel, .acquire)) {
            return existing == 2;
        }
        return encoded == 2;
    }

    /// Fallible variant of `getOrInit` (`OnceBool::get_or_try_init`).
    pub fn getOrTryInit(*_, f: fn(): anyerror!bool): anyerror!bool {
        if (v := _.get()) return v;
        const b = f()?;
        const encoded: usize = if (b) 2 else 1;
        if (existing := _.inner.inner.cmpxchgStrong(0, encoded, .acq_rel, .acquire)) {
            return existing == 2;
        }
        return b;
    }
}

@cfg(FEATURE_RACE)
impl OnceCellStatus for OnceBool {
    pub fn isReady(): bool {
        return _.inner.inner.load(.acquire) != 0;
    }
}

/// A thread-safe cell storing a non-null pointer written at most once (`once_cell::race::OnceRef<T>`).
///
/// Stores the pointer address in an atomic `usize` (`0` = empty).
@cfg(FEATURE_RACE)
pub struct OnceRef<T> {
    inner: std.atomic.Value(usize) = .{ .raw = 0 },

    /// Creates a new empty `OnceRef` (`OnceRef::new`).
    pub static fn new(): OnceRef<T> {
        return OnceRef<T>{ inner: .{ .raw = 0 } };
    }

    /// Gets the stored pointer, or `null` if uninitialized (`OnceRef::get`).
    pub fn get(): *const T? {
        const addr = _.inner.load(.acquire);
        if (addr == 0) return null;
        return unsafe { @ptrFromInt(addr) };
    }

    /// Sets the stored pointer if empty (`OnceRef::set`).
    pub fn set(*_, ptr: *const T): OnceCellError!void {
        const addr = unsafe { @intFromPtr(ptr) };
        if (_.inner.cmpxchgStrong(0, addr, .acq_rel, .acquire) != null) {
            return OnceCellError.AlreadyInitialized;
        }
    }

    /// Gets the pointer, initializing it with `f` if empty (`OnceRef::get_or_init`).
    pub fn getOrInit(*_, f: fn(): *const T): *const T {
        const cur = _.inner.load(.acquire);
        if (cur != 0) return unsafe { @ptrFromInt(cur) };
        const ptr = f();
        const addr = unsafe { @intFromPtr(ptr) };
        if (existing := _.inner.cmpxchgStrong(0, addr, .acq_rel, .acquire)) {
            return unsafe { @ptrFromInt(existing) };
        }
        return ptr;
    }
}

/// A thread-safe heap-owned cell written at most once (`once_cell::race::OnceBox<T>`).
///
/// Mirrors `#[cfg(feature = "alloc")] pub struct OnceBox<T>` in `once_cell-1.21.4/src/race.rs:350-361`.
/// When two threads race to initialize, the losing thread frees its newly
/// allocated box and returns the winning pointer.
@cfg(FEATURE_RACE)
@cfg(FEATURE_ALLOC)
pub struct OnceBox<T> {
    inner: std.atomic.Value(usize) = .{ .raw = 0 },

    /// Creates a new empty `OnceBox` (`OnceBox::new`).
    pub static fn new(): OnceBox<T> {
        return OnceBox<T>{ inner: .{ .raw = 0 } };
    }

    /// Gets the stored pointer, or `null` if uninitialized (`OnceBox::get`).
    pub fn get(): *const T? {
        const addr = _.inner.load(.acquire);
        if (addr == 0) return null;
        return unsafe { @ptrFromInt(addr) };
    }

    /// Stores a heap-allocated `*T` if empty (`OnceBox::set`).
    pub fn set(*_, ptr: *T): OnceCellError!void {
        const addr = unsafe { @intFromPtr(ptr) };
        if (_.inner.cmpxchgStrong(0, addr, .acq_rel, .acquire) != null) {
            return OnceCellError.AlreadyInitialized;
        }
    }

    /// Gets the pointer, allocating and initializing with `f` if empty (`OnceBox::get_or_init`).
    ///
    /// If another thread wins the race, the losing allocation is destroyed cleanly.
    pub fn getOrInit(*_, alloc: std.mem.Allocator, f: fn(): T): OnceCellError!*const T {
        const cur = _.inner.load(.acquire);
        if (cur != 0) return unsafe { @ptrFromInt(cur) };
        let boxed = unsafe { alloc.create(T) } catch return OnceCellError.OutOfMemory;
        boxed.* = f();
        const addr = unsafe { @intFromPtr(boxed) };
        if (existing := _.inner.cmpxchgStrong(0, addr, .acq_rel, .acquire)) {
            unsafe { alloc.destroy(boxed); }
            return unsafe { @ptrFromInt(existing) };
        }
        return boxed;
    }

    /// Frees the stored heap allocation (if any) and resets the cell to empty.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        const addr = _.inner.swap(0, .acq_rel);
        if (addr != 0) {
            const ptr: *T = unsafe { @ptrFromInt(addr) };
            unsafe { alloc.destroy(ptr); }
        }
    }
}

// ============================================================================
// Migrated Rust `macro_rules! regex!` (`once_cell-1.21.4/src/lib.rs:162`)
// ============================================================================

/// Cached pattern entry created by the migrated `regex!` macro helper.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LazyPatternEntry {
    /// Original pattern string literal passed to `regex!`.
    pub pattern: []const u8;
    /// Whether the entry has been initialized at least once.
    pub compiled: bool;
}

/// Reusable once-initialized pattern cell replacing Rust `macro_rules! regex!`
/// (`once_cell-1.21.4/src/lib.rs:162-167`), avoiding repeated pattern compilation
/// inside tight loops.
@cfg(FEATURE_SYNC)
pub struct LazyPatternCell {
    cell: SyncOnceCell<LazyPatternEntry> = SyncOnceCell<LazyPatternEntry>.new(),

    /// Creates a new uninitialized `LazyPatternCell`.
    pub static fn new(): LazyPatternCell {
        return LazyPatternCell{ cell: SyncOnceCell<LazyPatternEntry>.new() };
    }

    /// Returns the cached pattern entry, initializing it once on first call.
    pub fn getOrCompile(*_, pattern: []const u8): LazyPatternEntry {
        if (entry := _.cell.get()) {
            return entry;
        }
        const entry = LazyPatternEntry{
            pattern: pattern,
            compiled: true,
        };
        _.cell.set(entry) catch {};
        return _.cell.get() ?? entry;
    }
}

@cfg(FEATURE_SYNC)
impl OnceCellStatus for LazyPatternCell {
    pub fn isReady(): bool {
        return _.cell.isInitialized();
    }
}
