// failure/src/backtrace.cp — Backtrace capture, lazy resolution, and env var policy
// Mirrors crates.io/failure@0.1.8 src/backtrace/mod.rs & src/backtrace/internal.rs.
const std = @import("std");
import { BufWriter } from "cap:fmt";

pub const GENERAL_BACKTRACE: []const u8 = "RUST_BACKTRACE";
pub const FAILURE_BACKTRACE: []const u8 = "RUST_FAILURE_BACKTRACE";

/// Cached backtrace enablement state: 0 = uninitialized, 1 = disabled, 2 = enabled.
let g_bt_enabled_state: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
/// Optional test override: -1 = none, 0 = force disabled, 1 = force enabled.
let g_bt_override: std.atomic.Value(i8) = std.atomic.Value(i8).init(-1);

/// Optional environment variable value slice.
pub type EnvVal = ([]const u8)?;
/// Lookup function signature for querying environment variables in tests or runtime.
pub type EnvLookupFn = fn ([]const u8) EnvVal;

/// Overrides backtrace enablement for deterministic testing.
/// Pass `null` to clear the override and restore environment-driven behavior.
pub fn setBacktraceEnabledOverride(enabled: bool?) {
    if (v := enabled) {
        g_bt_override.store(if (v) 1 else 0, .seq_cst);
    } else {
        g_bt_override.store(-1, .seq_cst);
    }
}

/// Resets the cached environment lookup state so subsequent `Backtrace.new()`
/// calls re-evaluate environment variables.
pub fn resetBacktraceCache() {
    g_bt_enabled_state.store(0, .seq_cst);
}

/// Evaluates whether backtraces should be captured given a custom env-lookup callback.
/// Mirrors `failure::backtrace::internal::is_backtrace_enabled`:
/// 1. If `RUST_FAILURE_BACKTRACE` is set: `"0"` => false, any other value => true.
/// 2. Otherwise if `RUST_BACKTRACE` is set: `"0"` => false, any other value => true.
/// 3. Otherwise => false.
pub fn isBacktraceEnabledWith(get_var: EnvLookupFn): bool {
    if (val := get_var(FAILURE_BACKTRACE)) {
        return !std.mem.eql(u8, val, "0");
    }
    if (val := get_var(GENERAL_BACKTRACE)) {
        return !std.mem.eql(u8, val, "0");
    }
    return false;
}

fn defaultEnvLookup(key: []const u8): ([]const u8)? {
    let ptr: ([*:0]const u8)? = null;
    if (std.mem.eql(u8, key, FAILURE_BACKTRACE)) {
        unsafe { ptr = std.c.getenv("RUST_FAILURE_BACKTRACE"); }
    } else if (std.mem.eql(u8, key, GENERAL_BACKTRACE)) {
        unsafe { ptr = std.c.getenv("RUST_BACKTRACE"); }
    }
    if (p := ptr) {
        return std.mem.span(p);
    }
    return null;
}

/// Returns whether backtraces are currently enabled according to override or environment.
pub fn isBacktraceEnabled(): bool {
    const ov = g_bt_override.load(.seq_cst);
    if (ov == 0) return false;
    if (ov == 1) return true;

    const cached = g_bt_enabled_state.load(.seq_cst);
    if (cached == 1) return false;
    if (cached >= 2) return true;

    const enabled = isBacktraceEnabledWith(defaultEnvLookup);
    const next_state: usize = if (enabled) 2 else 1;
    g_bt_enabled_state.store(next_state, .seq_cst);
    return enabled;
}

/// A single resolved or unresolved stack frame inside a `Backtrace`.
pub struct BacktraceFrame {
    ip: usize,
    symbol: []u8,
    file: []u8,
    line: u32,
    column: u32,
    resolved: bool,

    pub static fn unresolved(alloc: std.mem.Allocator, ip: usize): !BacktraceFrame {
        return BacktraceFrame {
            ip: ip,
            symbol: try unsafe { alloc.dupe(u8, "<unresolved>") },
            file: try unsafe { alloc.dupe(u8, "") },
            line: 0,
            column: 0,
            resolved: false,
        };
    }

    pub static fn fromResolved(
        alloc: std.mem.Allocator,
        ip: usize,
        symbol: []const u8,
        file: []const u8,
        line: u32,
        column: u32,
    ): !BacktraceFrame {
        const sym_dup = try unsafe { alloc.dupe(u8, symbol) };
        errdefer { unsafe { alloc.free(sym_dup); } }
        const file_dup = try unsafe { alloc.dupe(u8, file) };
        return BacktraceFrame {
            ip: ip,
            symbol: sym_dup,
            file: file_dup,
            line: line,
            column: column,
            resolved: true,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !BacktraceFrame {
        const sym_dup = try unsafe { alloc.dupe(u8, _.symbol) };
        errdefer { unsafe { alloc.free(sym_dup); } }
        const file_dup = try unsafe { alloc.dupe(u8, _.file) };
        return BacktraceFrame {
            ip: _.ip,
            symbol: sym_dup,
            file: file_dup,
            line: _.line,
            column: _.column,
            resolved: _.resolved,
        };
    }

    /// Lazily resolves an unresolved frame's symbol into a hexadecimal address label.
    pub fn resolve(*_, alloc: std.mem.Allocator): !void {
        if (_.resolved) return;
        const sym_hex = try std.fmt.allocPrint(alloc, "0x{x}", .{_.ip});
        if (_.symbol.len > 0) unsafe { alloc.free(_.symbol); }
        _.symbol = sym_hex;
        _.resolved = true;
    }

    /// Formats this frame into a dynamic `ArrayListUnmanaged(u8)`.
    pub fn formatInto(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), index: usize): !void {
        const header = try std.fmt.allocPrint(alloc, "  {d:>2}: {s}", .{ index, _.symbol });
        defer { unsafe { alloc.free(header); } }
        try out.appendSlice(alloc, header);
        if (_.file.len > 0) {
            const loc = try std.fmt.allocPrint(alloc, "\n      at {s}:{d}:{d}", .{ _.file, _.line, _.column });
            defer { unsafe { alloc.free(loc); } }
            try out.appendSlice(alloc, loc);
        }
        try out.append(alloc, '\n');
    }

    /// Formats this frame into a zero-heap `cap:fmt` `BufWriter`.
    pub fn formatToBuf(writer: *BufWriter, index: usize) {
        writer.writeStr("  ");
        if (index < 10) {
            writer.writeByte(' ');
        }
        writer.writeU64(index as u64);
        writer.writeStr(": ");
        writer.writeStr(_.symbol);
        if (_.file.len > 0) {
            writer.writeStr("\n      at ");
            writer.writeStr(_.file);
            writer.writeByte(':');
            writer.writeU64(_.line as u64);
            writer.writeByte(':');
            writer.writeU64(_.column as u64);
        }
        writer.writeByte('\n');
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.symbol.len > 0) unsafe { alloc.free(_.symbol); }
        if (_.file.len > 0) unsafe { alloc.free(_.file); }
        _.symbol = _.symbol[0..0];
        _.file = _.file[0..0];
    }
}

/// Internal lazily-resolved backtrace storage mirroring `InternalBacktrace`.
pub struct InternalBacktrace {
    active: bool,
    resolved: bool,
    frames: std.ArrayListUnmanaged(BacktraceFrame),

    pub static fn none(): InternalBacktrace {
        return InternalBacktrace {
            active: false,
            resolved: true,
            frames: std.ArrayListUnmanaged(BacktraceFrame).empty,
        };
    }

    pub static fn new(alloc: std.mem.Allocator): !InternalBacktrace {
        if (!isBacktraceEnabled()) {
            return InternalBacktrace.none();
        }
        let bt = InternalBacktrace {
            active: true,
            resolved: false,
            frames: std.ArrayListUnmanaged(BacktraceFrame).empty,
        };
        const return_addr = @returnAddress();
        if (return_addr != 0) {
            const frame = try BacktraceFrame.unresolved(alloc, return_addr);
            try bt.frames.append(alloc, frame);
        }
        return bt;
    }

    pub static fn fromFrames(alloc: std.mem.Allocator, src_frames: []const BacktraceFrame): !InternalBacktrace {
        let bt = InternalBacktrace {
            active: true,
            resolved: true,
            frames: std.ArrayListUnmanaged(BacktraceFrame).empty,
        };
        errdefer bt.deinit(alloc);
        let i: usize = 0;
        while (i < src_frames.len) : (i += 1) {
            const cloned = try src_frames[i].clone(alloc);
            if (!cloned.resolved) {
                bt.resolved = false;
            }
            try bt.frames.append(alloc, cloned);
        }
        return bt;
    }

    pub fn isNone(): bool {
        return !_.active;
    }

    pub fn isResolved(): bool {
        return _.resolved;
    }

    pub fn len(): usize {
        if (!_.active) return 0;
        return _.frames.items.len;
    }

    pub fn pushFrame(*_, alloc: std.mem.Allocator, frame: BacktraceFrame): !void {
        _.active = true;
        if (!frame.resolved) {
            _.resolved = false;
        }
        try _.frames.append(alloc, frame);
    }

    /// Resolves all unresolved frames on demand.
    pub fn resolve(*_, alloc: std.mem.Allocator): !void {
        if (!_.active || _.resolved) return;
        let i: usize = 0;
        while (i < _.frames.items.len) : (i += 1) {
            try _.frames.items[i].resolve(alloc);
        }
        _.resolved = true;
    }

    pub fn clone(alloc: std.mem.Allocator): !InternalBacktrace {
        if (!_.active) return InternalBacktrace.none();
        let copy = InternalBacktrace {
            active: true,
            resolved: _.resolved,
            frames: std.ArrayListUnmanaged(BacktraceFrame).empty,
        };
        errdefer copy.deinit(alloc);
        let i: usize = 0;
        while (i < _.frames.items.len) : (i += 1) {
            try copy.frames.append(alloc, try _.frames.items[i].clone(alloc));
        }
        return copy;
    }

    pub fn formatInto(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (!_.active) return;
        try out.appendSlice(alloc, "stack backtrace:\n");
        let i: usize = 0;
        while (i < _.frames.items.len) : (i += 1) {
            try _.frames.items[i].formatInto(alloc, out, i);
        }
    }

    pub fn formatToBuf(writer: *BufWriter) {
        if (!_.active) return;
        writer.writeStr("stack backtrace:\n");
        let i: usize = 0;
        while (i < _.frames.items.len) : (i += 1) {
            _.frames.items[i].formatToBuf(writer, i);
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.frames.items.len) : (i += 1) {
            _.frames.items[i].deinit(alloc);
        }
        _.frames.deinit(alloc);
        _.active = false;
    }
}

/// Public `Backtrace` wrapper mirroring `failure::Backtrace`.
pub struct Backtrace {
    internal: InternalBacktrace,

    /// Constructs a new backtrace if `RUST_FAILURE_BACKTRACE` or `RUST_BACKTRACE` is enabled.
    pub static fn new(alloc: std.mem.Allocator): !Backtrace {
        return Backtrace {
            internal: try InternalBacktrace.new(alloc),
        };
    }

    /// Constructs an explicitly empty/disabled backtrace (zero allocations).
    pub static fn none(): Backtrace {
        return Backtrace {
            internal: InternalBacktrace.none(),
        };
    }

    /// Alias for `Backtrace.none()` representing a disabled backtrace.
    pub static fn disabled(): Backtrace {
        return Backtrace.none();
    }

    /// Constructs a backtrace populated with explicit frames.
    pub static fn fromFrames(alloc: std.mem.Allocator, src_frames: []const BacktraceFrame): !Backtrace {
        return Backtrace {
            internal: try InternalBacktrace.fromFrames(alloc, src_frames),
        };
    }

    /// Returns true if no backtrace was captured.
    pub fn isNone(): bool {
        return _.internal.isNone();
    }

    /// Returns true if displaying this backtrace would produce an empty string.
    pub fn isEmpty(): bool {
        return _.internal.isNone();
    }

    /// Returns the number of captured frames (0 when disabled).
    pub fn len(): usize {
        return _.internal.len();
    }

    /// Returns a read-only slice of captured frames.
    pub fn frames(): []const BacktraceFrame {
        return _.internal.frames.items;
    }

    /// Appends a frame to this backtrace (activating it if previously none).
    pub fn pushFrame(*_, alloc: std.mem.Allocator, frame: BacktraceFrame): !void {
        try _.internal.pushFrame(alloc, frame);
    }

    /// Lazily resolves all frames in this backtrace.
    pub fn resolve(*_, alloc: std.mem.Allocator): !void {
        try _.internal.resolve(alloc);
    }

    /// Formats the backtrace into `out` (empty if disabled).
    pub fn formatInto(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try _.internal.formatInto(alloc, out);
    }

    /// Formats the backtrace into a stack `BufWriter` (empty if disabled).
    pub fn formatToBuf(writer: *BufWriter) {
        _.internal.formatToBuf(writer);
    }

    /// Allocates and returns the Display/Debug string for this backtrace.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.formatInto(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Backtrace {
        return Backtrace {
            internal: try _.internal.clone(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.internal.deinit(alloc);
    }
}
