// error-chain/src/backtrace.cp — Backtrace capture, lazy resolution, and InternalBacktrace
const std = @import("std");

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

    pub fn resolve(*_, alloc: std.mem.Allocator): !void {
        if (_.resolved) return;
        const sym_hex = try std.fmt.allocPrint(alloc, "0x{x}", .{_.ip});
        unsafe { alloc.free(_.symbol); }
        _.symbol = sym_hex;
        _.resolved = true;
    }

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

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.symbol.len > 0) unsafe { alloc.free(_.symbol); }
        if (_.file.len > 0) unsafe { alloc.free(_.file); }
        _.symbol = "";
        _.file = "";
    }
}

/// Captured stack backtrace with lazy frame resolution.
pub struct Backtrace {
    frames: std.ArrayListUnmanaged(BacktraceFrame),
    resolved: bool,

    pub static fn empty(): Backtrace {
        return Backtrace {
            frames: std.ArrayListUnmanaged(BacktraceFrame).empty,
            resolved: true,
        };
    }

    pub static fn newUnresolved(alloc: std.mem.Allocator): !Backtrace {
        let bt = Backtrace {
            frames: std.ArrayListUnmanaged(BacktraceFrame).empty,
            resolved: false,
        };
        errdefer bt.deinit(alloc);
        const ret_addr = @returnAddress();
        try bt.frames.append(alloc, try BacktraceFrame.unresolved(alloc, ret_addr));
        return bt;
    }

    pub static fn capture(alloc: std.mem.Allocator): !Backtrace {
        let bt = try Backtrace.newUnresolved(alloc);
        errdefer bt.deinit(alloc);
        try bt.resolve(alloc);
        return bt;
    }

    pub fn pushFrame(
        *_,
        alloc: std.mem.Allocator,
        symbol: []const u8,
        file: []const u8,
        line: u32,
        column: u32,
    ): !void {
        const frame = try BacktraceFrame.fromResolved(alloc, _.frames.items.len + 1, symbol, file, line, column);
        try _.frames.append(alloc, frame);
    }

    pub fn pushUnresolved(*_, alloc: std.mem.Allocator, ip: usize): !void {
        try _.frames.append(alloc, try BacktraceFrame.unresolved(alloc, ip));
        _.resolved = false;
    }

    pub fn resolve(*_, alloc: std.mem.Allocator): !void {
        if (_.resolved) return;
        let i: usize = 0;
        while (i < _.frames.items.len) {
            try _.frames.items[i].resolve(alloc);
            i += 1;
        }
        _.resolved = true;
    }

    pub fn isResolved(): bool {
        return _.resolved;
    }

    pub fn frameCount(): usize {
        return _.frames.items.len;
    }

    pub fn clone(alloc: std.mem.Allocator): !Backtrace {
        let copy = Backtrace {
            frames: std.ArrayListUnmanaged(BacktraceFrame).empty,
            resolved: _.resolved,
        };
        errdefer copy.deinit(alloc);
        for (f of _.frames.items) {
            try copy.frames.append(alloc, try f.clone(alloc));
        }
        return copy;
    }

    pub fn formatInto(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.appendSlice(alloc, "stack backtrace:\n");
        let i: usize = 0;
        while (i < _.frames.items.len) {
            try _.frames.items[i].formatInto(alloc, out, i);
            i += 1;
        }
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.formatInto(alloc, &out);
        return out.toOwnedSlice(alloc);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.frames.items.len) {
            _.frames.items[i].deinit(alloc);
            i += 1;
        }
        _.frames.deinit(alloc);
    }
}

/// Global backtrace mode override for deterministic testing and runtime control.
let global_backtrace_override: i8 = -1; // -1 = check env, 0 = disabled, 1 = enabled

pub fn setBacktraceEnabledOverride(enabled: bool?) {
    if (v := enabled) {
        global_backtrace_override = if (v) 1 else 0;
    } else {
        global_backtrace_override = -1;
    }
}

pub fn isBacktraceEnabled(): bool {
    if (global_backtrace_override == 0) return false;
    if (global_backtrace_override == 1) return true;
    let ptr: ([*:0]const u8)? = null;
    unsafe {
        ptr = std.c.getenv("RUST_BACKTRACE");
    }
    if (p := ptr) {
        const val = std.mem.span(p);
        return val.len > 0 && !std.mem.eql(u8, val, "0");
    }
    return false;
}

/// Internal backtrace wrapper matching `error_chain::InternalBacktrace`.
/// Captures a backtrace lazily when `RUST_BACKTRACE` is enabled (non-zero).
pub struct InternalBacktrace {
    inner: Backtrace?,

    pub static fn none(): InternalBacktrace {
        return InternalBacktrace { inner: null };
    }

    pub static fn new(alloc: std.mem.Allocator): !InternalBacktrace {
        if (!isBacktraceEnabled()) {
            return InternalBacktrace { inner: null };
        }
        return InternalBacktrace { inner: try Backtrace.newUnresolved(alloc) };
    }

    pub static fn fromBacktrace(bt: Backtrace): InternalBacktrace {
        return InternalBacktrace { inner: bt };
    }

    pub fn hasBacktrace(): bool {
        return _.inner != null;
    }

    pub fn asBacktrace(*_, alloc: std.mem.Allocator): !(*const Backtrace)? {
        if (_.inner != null) {
            try _.inner.?.resolve(alloc);
            return &_.inner.?;
        }
        return null;
    }

    pub fn clone(alloc: std.mem.Allocator): !InternalBacktrace {
        if (bt := _.inner) {
            return InternalBacktrace { inner: try bt.clone(alloc) };
        }
        return InternalBacktrace { inner: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.inner != null) {
            _.inner.?.deinit(alloc);
            _.inner = null;
        }
    }
}
