// Source: crates.io/console_error_panic_hook@0.1.7 (https://github.com/rustwasm/console_error_panic_hook, Apache-2.0/MIT) | Upstream LOC: 152 -> CP LOC: 126 (82.9%)
// Panic hook that formats panic messages and stack traces for console/stderr with atomic `setOnce`.

const std = @import("std");
const builtin = @import("builtin");

/// Structured panic metadata passed to the panic hook.
pub struct PanicInfo {
    pub message: []const u8;
    pub file: ([]const u8)? = null;
    pub line: u32? = null;
    pub column: u32? = null;
    pub stack: ([]const u8)? = null;

    pub static fn init(message: []const u8): PanicInfo {
        return PanicInfo{ message: message };
    }

    pub static fn withLocation(message: []const u8, file: []const u8, line: u32, column: u32): PanicInfo {
        return PanicInfo{ message: message, file: file, line: line, column: column };
    }
}

/// Sink callback receiving the formatted panic output string.
pub const HookSink = *const fn ([]const u8) void;

let g_initialized: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let g_custom_sink: HookSink? = null;
let g_hook_invocations: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let g_stack_trace_limit: u32 = 10;

/// Set or clear a custom log sink (defaults to stderr when null).
pub fn setSink(sink: HookSink?) {
    g_custom_sink = sink;
}

/// Configure the stack frame limit (mirrors `Error.stackTraceLimit`).
pub fn setStackTraceLimit(limit: u32) {
    g_stack_trace_limit = limit;
}

/// Return the currently configured stack frame limit.
pub fn getStackTraceLimit(): u32 {
    return g_stack_trace_limit;
}

/// Return true if `setOnce()` has already installed the panic hook.
pub fn isInstalled(): bool {
    return g_initialized.load(.acquire);
}

/// Return the total number of times `hook()` has been invoked.
pub fn invocationCount(): usize {
    return g_hook_invocations.load(.acquire);
}

/// Reset hook installation state and invocation counter (useful in tests).
pub fn resetForTest() {
    g_initialized.store(false, .release);
    g_hook_invocations.store(0, .release);
    g_custom_sink = null;
    g_stack_trace_limit = 10;
}

/// Format a `PanicInfo` into a complete diagnostic string including location and stack section.
/// Appends trailing double newline (`\n\n`) matching Safari devtools workaround in upstream.
pub fn formatPanicMessage(allocator: std.mem.Allocator, info: PanicInfo): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "panicked at '");
    try out.appendSlice(allocator, info.message);
    try out.append(allocator, '\'');

    if (file := info.file) {
        try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, file);
        if (line := info.line) {
            let num_buf: [32]u8 = undefined;
            const s = try std.fmt.bufPrint(&num_buf, ":{d}", .{line});
            try out.appendSlice(allocator, s);
            if (col := info.column) {
                const cs = try std.fmt.bufPrint(&num_buf, ":{d}", .{col});
                try out.appendSlice(allocator, cs);
            }
        }
    }

    if (stack := info.stack) {
        if (stack.len > 0) {
            try out.appendSlice(allocator, "\n\nStack:\n\n");
            let lines_kept: u32 = 0;
            let it = std.mem.splitScalar(u8, stack, '\n');
            while (line := it.next()) {
                if (lines_kept >= g_stack_trace_limit) break;
                if (lines_kept > 0) try out.append(allocator, '\n');
                try out.appendSlice(allocator, line);
                lines_kept += 1;
            }
        }
    }

    try out.appendSlice(allocator, "\n\n");
    return out.toOwnedSlice(allocator);
}

/// Invoke the panic hook for `info`, dispatching formatted output to custom sink or stderr.
pub fn hook(info: PanicInfo) {
    * = g_hook_invocations.fetchAdd(1, .acq_rel);
    let buf: [4096]u8 = undefined;
    let fba = std.heap.FixedBufferAllocator.init(&buf);
    let formatted: []const u8 = info.message;
    if (s := formatPanicMessage(fba.allocator(), info) catch null) formatted = s;
    if (sink := g_custom_sink) {
        sink(formatted);
        return;
    }
    if (builtin.cpu.arch != .wasm32) {
        std.debug.print("{s}", .{formatted});
    }
}

/// Install the panic hook atomically on first call; subsequent calls are no-ops.
pub fn setOnce(): bool {
    return g_initialized.cmpxchgStrong(false, true, .acq_rel, .acquire) == null;
}
