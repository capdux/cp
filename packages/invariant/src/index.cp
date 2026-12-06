// Source: npm/invariant@2.2.4 (https://github.com/zertosh/invariant, MIT) | Upstream LOC: 51 -> CP LOC: 221 (433.3%)

const std = @import("std");

/// Error message thrown in non-production environments when `format` is omitted.
pub const MISSING_FORMAT_MESSAGE: string = "invariant requires an error message argument";

/// Generic error message thrown in production environments when `format` is stripped/omitted.
pub const MINIFIED_MESSAGE: string =
    "Minified exception occurred; use the non-minified dev environment " ++
    "for the full error message and additional helpful warnings.";

/// Default violation name matching `error.name = 'Invariant Violation'` in upstream `invariant`.
pub const VIOLATION_NAME: string = "Invariant Violation";

/// Error set returned by throwing `invariant` assertions.
pub const InvariantError = error {
    MissingFormatArgument,
    InvariantViolation,
};

/// Structured invariant violation matching the JS `Error` object produced by `invariant`:
/// - `name`: `"Invariant Violation"` (when formatted) or `"Error"` (when minified/missing format)
/// - `message`: formatted message string
/// - `framesToPop`: `1` (we don't care about invariant's own frame)
pub struct Violation {
    pub name: string,
    pub message: string,
    pub framesToPop: u32 = 1,
    pub owned: bool = false,

    /// Free heap-allocated `message` if owned.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned) {
            allocator.free(_.message);
            _.owned = false;
        }
    }
}

/// Module-level production flag mirroring `process.env.NODE_ENV === 'production'`.
let production_mode: bool = false;

/// Set whether `invariant` runs in production mode (`NODE_ENV === 'production'`).
pub fn setProduction(prod: bool) {
    production_mode = prod;
}

/// Returns whether `invariant` is currently in production mode.
pub fn isProduction(): bool {
    return production_mode;
}

/// Format a message string by replacing each `%s` placeholder sequentially with `args[argIndex++]`.
/// Missing arguments are substituted with `"undefined"` to match JavaScript `args[argIndex++]` semantics.
/// Caller owns the returned slice and must free it with `allocator.free`.
pub fn formatMessage(allocator: std.mem.Allocator, format: string, args: []const string): ![]u8 {
    // First pass: calculate exact output length
    let out_len: usize = 0;
    let arg_idx: usize = 0;
    let i: usize = 0;
    while (i < format.len) {
        if (i + 1 < format.len && format[i] == '%' && format[i + 1] == 's') {
            const replacement = if (arg_idx < args.len) args[arg_idx] else "undefined";
            out_len += replacement.len;
            arg_idx += 1;
            i += 2;
        } else {
            out_len += 1;
            i += 1;
        }
    }

    let out = try allocator.alloc(u8, out_len);
    let pos: usize = 0;
    arg_idx = 0;
    i = 0;
    while (i < format.len) {
        if (i + 1 < format.len && format[i] == '%' && format[i + 1] == 's') {
            const replacement = if (arg_idx < args.len) args[arg_idx] else "undefined";
            let k: usize = 0;
            while (k < replacement.len) : (k += 1) {
                out[pos] = replacement[k];
                pos += 1;
            }
            arg_idx += 1;
            i += 2;
        } else {
            out[pos] = format[i];
            pos += 1;
            i += 1;
        }
    }
    return out;
}

/// Zero-allocation `%s` formatter writing into caller-provided `buf`.
/// Returns the number of bytes written (truncated to `buf.len` if buffer is too small).
pub fn formatMessageBuf(buf: []u8, format: string, args: []const string): usize {
    let pos: usize = 0;
    let arg_idx: usize = 0;
    let i: usize = 0;
    while (i < format.len && pos < buf.len) {
        if (i + 1 < format.len && format[i] == '%' && format[i + 1] == 's') {
            const replacement = if (arg_idx < args.len) args[arg_idx] else "undefined";
            let k: usize = 0;
            while (k < replacement.len && pos < buf.len) : (k += 1) {
                buf[pos] = replacement[k];
                pos += 1;
            }
            arg_idx += 1;
            i += 2;
        } else {
            buf[pos] = format[i];
            pos += 1;
            i += 1;
        }
    }
    return pos;
}

/// Evaluate an invariant check with explicit `is_prod` environment flag and return
/// a structured `Violation` on failure (or `null` when valid).
///
/// Mirrors `invariant(condition, format, a, b, c, d, e, f)` from npm `invariant@2.2.4`:
/// - In non-production mode, if `format == null`, returns a violation with `MISSING_FORMAT_MESSAGE`
///   even if `condition` is true!
/// - If `!condition`:
///   - If `format == null`, returns `MINIFIED_MESSAGE` with `framesToPop = 1`.
///   - Otherwise formats `%s` placeholders using `args`, sets `name = "Invariant Violation"`,
///     and `framesToPop = 1`.
pub fn checkWithEnv(
    allocator: std.mem.Allocator,
    condition: bool,
    format: string?,
    args: []const string,
    is_prod: bool,
): !Violation? {
    if (!is_prod) {
        if (format == null) {
            return Violation {
                name: "Error",
                message: MISSING_FORMAT_MESSAGE,
                framesToPop: 0,
                owned: false,
            };
        }
    }

    if (!condition) {
        if (format == null) {
            return Violation {
                name: "Error",
                message: MINIFIED_MESSAGE,
                framesToPop: 1,
                owned: false,
            };
        } else {
            const formatted = try formatMessage(allocator, format.?, args);
            return Violation {
                name: VIOLATION_NAME,
                message: formatted,
                framesToPop: 1,
                owned: true,
            };
        }
    }

    return null;
}

/// Evaluate an invariant check using the current module production mode (`isProduction()`).
pub fn check(
    allocator: std.mem.Allocator,
    condition: bool,
    format: string?,
    args: []const string,
): !Violation? {
    return checkWithEnv(allocator, condition, format, args, production_mode);
}

/// Use `invariant()` to assert state which your program assumes to be true.
///
/// Returns `error.MissingFormatArgument` in non-production mode if `format == null`,
/// or `error.InvariantViolation` if `!condition`.
pub fn invariant(condition: bool, format: string?, args: []const string): ! {
    if (args.len == 0 && !production_mode && format == null) {
        return error.MissingFormatArgument;
    }
    if (!production_mode) {
        if (format == null) {
            return error.MissingFormatArgument;
        }
    }
    if (!condition) {
        return error.InvariantViolation;
    }
}

/// 6-argument variant matching upstream `invariant(condition, format, a, b, c, d, e, f)` verbatim.
pub fn check6(
    allocator: std.mem.Allocator,
    condition: bool,
    format: string?,
    a: string?,
    b: string?,
    c: string?,
    d: string?,
    e: string?,
    f: string?,
): !Violation? {
    const args: [6]string = [
        a ?? "undefined",
        b ?? "undefined",
        c ?? "undefined",
        d ?? "undefined",
        e ?? "undefined",
        f ?? "undefined",
    ];
    return checkWithEnv(allocator, condition, format, &args, production_mode);
}
