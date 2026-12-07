// Source: npm/warning@4.0.3 (https://github.com/BerkeleyTrue/warning, MIT) | Upstream LOC: 62 -> CP LOC: 68 (109.7%)

const std = @import("std");

/// Errors returned by `warning` when `format` is missing in development mode.
pub const WarningError = error{
    MissingFormat,
    OutOfMemory,
};

/// Format a warning message by substituting `%s` placeholders in `format` with `args`,
/// prefixed with `"Warning: "` (mirrors `printWarning(format, ...args)` in `warning@4.0.3`).
pub fn formatWarning(allocator: std.mem.Allocator, format: []const u8, args: []const []const u8): WarningError![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    out.appendSlice(allocator, "Warning: ") catch return WarningError.OutOfMemory;

    let arg_idx: usize = 0;
    let i: usize = 0;
    while (i < format.len) {
        if (i + 1 < format.len && format[i] == '%' && format[i + 1] == 's') {
            if (arg_idx < args.len) {
                out.appendSlice(allocator, args[arg_idx]) catch return WarningError.OutOfMemory;
                arg_idx += 1;
            } else {
                out.appendSlice(allocator, "undefined") catch return WarningError.OutOfMemory;
            }
            i += 2;
        } else {
            out.append(allocator, format[i]) catch return WarningError.OutOfMemory;
            i += 1;
        }
    }

    return out.toOwnedSlice(allocator) catch return WarningError.OutOfMemory;
}

/// Evaluate `condition` and return the formatted warning message if `!condition` (in dev mode),
/// or `null` if `condition` is true or `is_production` is true.
/// Mirrors `warning(condition, format, ...args)` from `warning@4.0.3`.
pub fn checkWarning(
    allocator: std.mem.Allocator,
    condition: bool,
    format_opt: ([]const u8)?,
    args: []const []const u8,
    is_production: bool,
): WarningError!([]u8)? {
    if (is_production) {
        return null;
    }
    const fmt = format_opt orelse return WarningError.MissingFormat;
    if (!condition) {
        const msg = try formatWarning(allocator, fmt, args);
        return msg;
    }
    return null;
}

/// Convenience development-mode warning check returning formatted warning string or `null`.
pub fn warning(
    allocator: std.mem.Allocator,
    condition: bool,
    format_opt: ([]const u8)?,
    args: []const []const u8,
): WarningError!([]u8)? {
    return checkWarning(allocator, condition, format_opt, args, false);
}
