// cpc_cp/src/scratch.cp
// 1:1 lossless port of cpc/src/scratch.rs:
// Reusable scratch buffers (`ScratchString`, `ScratchVec<T>`) with bounded capacity retention
// and one-shot fast-exit policy helpers (`BriefExitMode`, `isBriefExitEnabled`).

import std from "std";
import { OwnedBytes, ManagedVec, RaiiColError } from "cap:col";

pub const DEFAULT_SCRATCH_STRING_CAP: usize = 256;
pub const DEFAULT_SCRATCH_STRING_MAX_RETAIN: usize = 64 * 1024;
pub const DEFAULT_SCRATCH_VEC_MAX_RETAIN: usize = 4096;

fn trimAsciiSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

/// Reusable `OwnedBytes` string scratch buffer that clears content while retaining allocated
/// capacity, shrinking back down if a temporary spike exceeds `max_retain`.
pub struct ScratchString {
    pub alloc: std.mem.Allocator,
    pub buf: OwnedBytes,
    pub max_retain: usize,

    pub static fn init(alloc: std.mem.Allocator): RaiiColError!ScratchString {
        return ScratchString.withLimits(alloc, DEFAULT_SCRATCH_STRING_CAP, DEFAULT_SCRATCH_STRING_MAX_RETAIN);
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): RaiiColError!ScratchString {
        const retain = if (cap > DEFAULT_SCRATCH_STRING_MAX_RETAIN) cap else DEFAULT_SCRATCH_STRING_MAX_RETAIN;
        return ScratchString.withLimits(alloc, cap, retain);
    }

    pub static fn withLimits(alloc: std.mem.Allocator, initial_cap: usize, max_retain: usize): RaiiColError!ScratchString {
        const cap = if (initial_cap < max_retain) initial_cap else max_retain;
        let b = OwnedBytes.init(alloc);
        if (cap > 0) {
            b.reserve(cap)?;
        }
        return ScratchString{
            alloc: alloc,
            buf: b,
            max_retain: max_retain,
        };
    }

    ~init() {
        _.buf.~init();
    }

    pub fn capacity(): usize {
        return _.buf.capacity();
    }

    pub fn maxRetain(): usize {
        return _.max_retain;
    }

    /// Takes the underlying empty `OwnedBytes` buffer out for temporary use.
    pub fn takeBuf(*_): OwnedBytes {
        _.buf.clear();
        const taken = move _.buf;
        _.buf = OwnedBytes.init(_.alloc);
        return taken;
    }

    /// Recycles an `OwnedBytes` buffer back into this scratch slot, clearing its contents and
    /// shrinking it if its capacity exceeds `max_retain`.
    pub fn recycle(*_, taken: *OwnedBytes) {
        taken.clear();
        if (taken.capacity() > _.max_retain) {
            taken.~init();
            let shrunk = OwnedBytes.init(_.alloc);
            if (_.max_retain > 0) {
                shrunk.reserve(_.max_retain) catch {};
            }
            _.buf.~init();
            _.buf = move shrunk;
            return;
        }
        if (taken.capacity() >= _.buf.capacity()) {
            _.buf.~init();
            const moved = move taken.*;
            taken.* = OwnedBytes.init(_.alloc);
            _.buf = move moved;
        } else {
            taken.~init();
        }
    }

    /// Resets the scratch slot in place, clearing its content and shrinking if oversized.
    pub fn resetInPlace(*_) {
        _.buf.clear();
        if (_.buf.capacity() > _.max_retain) {
            _.buf.~init();
            let shrunk = OwnedBytes.init(_.alloc);
            if (_.max_retain > 0) {
                shrunk.reserve(_.max_retain) catch {};
            }
            _.buf = move shrunk;
        }
    }

    /// Borrows the cleared internal buffer for direct mutation; pair with `finishScoped()`
    /// to enforce `max_retain` shrinking after use.
    pub fn beginScoped(*_): *OwnedBytes {
        _.buf.clear();
        return &_.buf;
    }

    /// Completes a scoped borrow by clearing and shrinking if capacity exceeded `max_retain`.
    pub fn finishScoped(*_) {
        _.resetInPlace();
    }
}

/// Reusable `ManagedVec<T>` scratch buffer that clears elements while retaining allocated
/// capacity, shrinking back down if a temporary spike exceeds `max_retain`.
pub struct ScratchVec<T> {
    pub alloc: std.mem.Allocator,
    pub buf: ManagedVec<T>,
    pub max_retain: usize,

    pub static fn init(alloc: std.mem.Allocator): ScratchVec<T> {
        return ScratchVec<T>{
            alloc: alloc,
            buf: ManagedVec<T>.init(alloc),
            max_retain: DEFAULT_SCRATCH_VEC_MAX_RETAIN,
        };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): RaiiColError!ScratchVec<T> {
        const retain = if (cap > DEFAULT_SCRATCH_VEC_MAX_RETAIN) cap else DEFAULT_SCRATCH_VEC_MAX_RETAIN;
        return ScratchVec<T>.withLimits(alloc, cap, retain);
    }

    pub static fn withLimits(alloc: std.mem.Allocator, initial_cap: usize, max_retain: usize): RaiiColError!ScratchVec<T> {
        const cap = if (initial_cap < max_retain) initial_cap else max_retain;
        let v = ManagedVec<T>.init(alloc);
        if (cap > 0) {
            v.reserve(cap)?;
        }
        return ScratchVec<T>{
            alloc: alloc,
            buf: v,
            max_retain: max_retain,
        };
    }

    ~init() {
        _.buf.~init();
    }

    pub fn capacity(): usize {
        return _.buf.capacity();
    }

    pub fn maxRetain(): usize {
        return _.max_retain;
    }

    /// Takes the underlying empty `ManagedVec<T>` out for temporary use.
    pub fn take(*_): ManagedVec<T> {
        _.buf.clear();
        const taken = move _.buf;
        _.buf = ManagedVec<T>.init(_.alloc);
        return taken;
    }

    /// Recycles a `ManagedVec<T>` back into this scratch slot, clearing its elements and
    /// shrinking if its capacity exceeds `max_retain`.
    pub fn recycle(*_, taken: *ManagedVec<T>) {
        taken.clear();
        if (taken.capacity() > _.max_retain) {
            taken.~init();
            let shrunk = ManagedVec<T>.init(_.alloc);
            if (_.max_retain > 0) {
                shrunk.reserve(_.max_retain) catch {};
            }
            _.buf.~init();
            _.buf = move shrunk;
            return;
        }
        if (taken.capacity() >= _.buf.capacity()) {
            _.buf.~init();
            const moved = move taken.*;
            taken.* = ManagedVec<T>.init(_.alloc);
            _.buf = move moved;
        } else {
            taken.~init();
        }
    }

    /// Resets the scratch slot in place, clearing elements and shrinking if oversized.
    pub fn resetInPlace(*_) {
        _.buf.clear();
        if (_.buf.capacity() > _.max_retain) {
            _.buf.~init();
            let shrunk = ManagedVec<T>.init(_.alloc);
            if (_.max_retain > 0) {
                shrunk.reserve(_.max_retain) catch {};
            }
            _.buf = move shrunk;
        }
    }

    /// Borrows the cleared internal vector; pair with `finishScoped()` to enforce `max_retain`.
    pub fn beginScoped(*_): *ManagedVec<T> {
        _.buf.clear();
        return &_.buf;
    }

    /// Completes a scoped borrow by clearing and shrinking if capacity exceeded `max_retain`.
    pub fn finishScoped(*_) {
        _.resetInPlace();
    }
}

/// Controls whether short-lived one-shot CLI invocations skip deep AST/Codegen drop trees on exit.
pub enum BriefExitMode {
    Enabled,
    Disabled,

    pub static fn current(): BriefExitMode {
        if (isBriefExitEnabled()) {
            return BriefExitMode.Enabled;
        }
        return BriefExitMode.Disabled;
    }

    pub fn isEnabled(): bool {
        return _ == BriefExitMode.Enabled;
    }
}

/// Returns `true` unless `CPC_NO_FAST_EXIT=1` is set in the environment.
pub fn isBriefExitEnabled(): bool {
    if (raw := std.c.getenv("CPC_NO_FAST_EXIT")) {
        const val = trimAsciiSpaces(std.mem.span(raw));
        return !std.mem.eql(u8, val, "1");
    }
    return true;
}

/// Evaluates whether a destructor should run under the given `BriefExitMode`.
/// When `BriefExitMode.Enabled`, one-shot CLI exit paths may skip recursive teardown.
pub fn shouldSkipDropOnExit(mode: BriefExitMode): bool {
    return mode.isEnabled();
}

/// Helper mirroring `cpc/src/scratch.rs::forget_if_enabled`: invokes the provided teardown
/// callback only when `mode` is `BriefExitMode.Disabled`.
pub fn runCleanupIfDisabled(mode: BriefExitMode, ctx_ptr: *usize, on_drop: *const fn (*usize) void) {
    if (!mode.isEnabled()) {
        on_drop(ctx_ptr);
    }
}
