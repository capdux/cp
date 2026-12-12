// Debug logging from the ISLE compiler itself.
// Ported from `crates.io/cranelift-isle@0.138.1/src/log.rs`.

const std = @import("std");

/// Global debug logging switch for the ISLE compiler.
pub let logging_enabled: bool = false;

/// Enable or disable compiler-internal trace logging.
pub fn setLoggingEnabled(enabled: bool) {
    logging_enabled = enabled;
}

/// Check whether compiler-internal trace logging is currently enabled.
pub fn isLoggingEnabled(): bool {
    return logging_enabled;
}

/// Log a compiler-internal message for debugging purposes when logging is enabled.
pub fn logTrace(msg: []const u8) {
    if (logging_enabled) {
        std.debug.print("[isle] {s}\n", .{msg});
    }
}

/// Log a formatted compiler-internal message with a label and integer detail.
pub fn logTraceId(label: []const u8, id: usize) {
    if (logging_enabled) {
        std.debug.print("[isle] {s}: {d}\n", .{ label, id });
    }
}
