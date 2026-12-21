// Source: crates.io/mac@0.1.1 (https://github.com/reem/rust-mac, MIT OR Apache-2.0) | Upstream LOC: 447 -> CP LOC: 378 (84.6%)
// Collection of ubiquitous utility helpers: `unwrapOr`, `doWhile`, `matches`, `formatIf`, `inspect`, `matchCfg`, `addrsOf`, `extBail`, and `testEq`.

const std = @import("std");

// ============================================================================
// Core Control-Flow Utilities (`unwrap_or_return!`, `do_while!`)
// ============================================================================

/// Unwrap an optional value or return `fallback` when `opt == null` (mirrors `unwrap_or_return!`).
pub fn unwrapOr(comptime T: type, opt: T?, fallback: T): T {
    if (v := opt) return v;
    return fallback;
}

/// Unwrap an optional value or invoke `on_none()` lazily when `opt == null`.
pub fn unwrapOrElse(comptime T: type, opt: T?, on_none: *const fn () T): T {
    if (v := opt) return v;
    return on_none();
}

/// Execute `body` at least once, repeating while `cond(ctx)` returns `true` (mirrors `do_while!`).
/// Returns the total number of loop iterations executed (always `>= 1`).
pub fn doWhile(comptime Ctx: type, ctx: *Ctx, body: *const fn (*Ctx) void, cond: *const fn (*const Ctx) bool): usize {
    let iters: usize = 0;
    while (true) {
        body(ctx);
        iters += 1;
        if (!cond(ctx)) break;
    }
    return iters;
}

// ============================================================================
// Pattern Matching Utilities (`matches!`)
// ============================================================================

/// Return `true` if `value` equals any element in `candidates` (mirrors `matches!(v, a | b | c)`).
pub fn matchesAny(comptime T: type, value: T, candidates: []const T): bool {
    let i: usize = 0;
    while (i < candidates.len) {
        if (value == candidates[i]) return true;
        i += 1;
    }
    return false;
}

/// Return `true` if `value` lies within the inclusive range `[lo, hi]` (mirrors `matches!(v, lo ... hi)`).
pub fn matchesRange(comptime T: type, value: T, lo: T, hi: T): bool {
    return value >= lo and value <= hi;
}

/// Return `true` if `opt` is non-null and its inner value satisfies `pred` (mirrors `matches!(opt, Some(v) if pred(v))`).
pub fn matchesSome(comptime T: type, opt: T?, pred: *const fn (T) bool): bool {
    if (v := opt) return pred(v);
    return false;
}

/// Return `true` if `opt` is `null` (mirrors `matches!(opt, None)`).
pub fn matchesNone(comptime T: type, opt: T?): bool {
    return opt == null;
}

/// Return `true` if byte slice `s` starts with any byte in `prefixes`.
pub fn matchesBytePrefix(s: []const u8, prefixes: []const u8): bool {
    if (s.len == 0) return false;
    return matchesAny(u8, s[0], prefixes);
}

// ============================================================================
// Conditional String Formatting (`format_if!`)
// ============================================================================

/// Copy-on-write string result returned by `formatIf`, avoiding heap allocation when `enabled == false`.
pub struct CowStr {
    pub bytes: []const u8,
    pub owned_buf: ([]u8)?,

    pub static fn borrowed(s: []const u8): CowStr {
        return CowStr{ .bytes = s, .owned_buf = null };
    }

    pub static fn owned(buf: []u8): CowStr {
        return CowStr{ .bytes = buf, .owned_buf = buf };
    }

    pub fn isBorrowed(): bool {
        return _.owned_buf == null;
    }

    pub fn isOwned(): bool {
        return _.owned_buf != null;
    }

    pub fn slice(): []const u8 {
        return _.bytes;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (buf := _.owned_buf) {
            unsafe { allocator.free(buf); }
            _.owned_buf = null;
            _.bytes = "";
        }
    }
}

/// Conditionally format a string (mirrors `format_if!(enabled, borrowed, fmt, args...)`).
/// When `enabled == false`, returns `CowStr.borrowed(fallback)` without allocating.
pub fn formatIf(
    allocator: std.mem.Allocator,
    enabled: bool,
    fallback: []const u8,
    comptime fmt: []const u8,
    args: anytype,
): !CowStr {
    if (!enabled) return CowStr.borrowed(fallback);
    const out = try std.fmt.allocPrint(allocator, fmt, args);
    return CowStr.owned(out);
}

// ============================================================================
// Inspection & Trace Utilities (`inspect!`)
// ============================================================================

/// Captured inspection record emitted by `inspectToBuffer` or `Inspector`.
pub struct InspectRecord {
    pub file: []const u8,
    pub line: u32,
    pub prefix: []const u8,
    pub formatted: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.formatted); }
        _.formatted = "";
    }
}

/// Format an inspection line `<file>:<line> - <prefix><value>` and return `value` unchanged (mirrors `inspect!`).
pub fn inspectFormat(
    allocator: std.mem.Allocator,
    file: []const u8,
    line: u32,
    prefix: []const u8,
    value: anytype,
): !InspectRecord {
    const line_str = try std.fmt.allocPrint(allocator, "{s}:{d} - {s}{any}", .{ file, line, prefix, value });
    return InspectRecord{
        .file = file,
        .line = line,
        .prefix = prefix,
        .formatted = line_str,
    };
}

/// Evaluate and pass through `value`, optionally appending a formatted trace line to `sink`.
pub fn inspectTap(
    comptime T: type,
    allocator: std.mem.Allocator,
    sink: (*std.ArrayListUnmanaged(u8))?,
    prefix: []const u8,
    value: T,
): !T {
    if (out := sink) {
        const msg = try std.fmt.allocPrint(allocator, "{s}{any}\n", .{ prefix, value });
        defer { unsafe { allocator.free(msg); } }
        try out.appendSlice(allocator, msg);
    }
    return value;
}

// ============================================================================
// Low-Level Memory & Layout Utilities (`addrs_of!`)
// ============================================================================

/// Return the byte address (`usize`) of a field pointer inside a struct instance.
pub fn addrOf(ptr_val: anytype): usize {
    return unsafe { @intFromPtr(ptr_val) };
}

/// Return the byte offset of `field_name` inside struct type `T`.
pub fn fieldOffset(comptime T: type, comptime field_name: []const u8): usize {
    return @offsetOf(T, field_name);
}

/// Verify that two struct types `A` and `B` have identical size, alignment, and field offset for `field_name`.
pub fn layoutsMatchField(
    comptime A: type,
    comptime B: type,
    comptime field_a: []const u8,
    comptime field_b: []const u8,
): bool {
    return @sizeOf(A) == @sizeOf(B) and
        @alignOf(A) == @alignOf(B) and
        @offsetOf(A, field_a) == @offsetOf(B, field_b);
}

/// Return a pair of runtime addresses `(addr_a, addr_b)` for two pointers (mirrors `addrs_of!(obj => a, b)`).
pub fn addrsOfPair(ptr_a: anytype, ptr_b: anytype): [2]usize {
    return .{
        unsafe { @intFromPtr(ptr_a) },
        unsafe { @intFromPtr(ptr_b) },
    };
}

// ============================================================================
// Conditional Compilation / Target Config Utilities (`match_cfg!`, `if_cfg!`)
// ============================================================================

/// Target platform configuration descriptor for compile-time and runtime `matchCfg` queries.
pub struct TargetCfg {
    pub os_name: []const u8,
    pub arch_name: []const u8,
    pub is_unix: bool,
    pub is_windows: bool,
    pub is_macos: bool,
    pub is_linux: bool,
    pub pointer_width: u16,

    pub static fn host(): TargetCfg {
        const builtin = @import("builtin");
        const os_tag = builtin.os.tag;
        return TargetCfg{
            .os_name = @tagName(builtin.os.tag),
            .arch_name = @tagName(builtin.cpu.arch),
            .is_unix = os_tag == .linux or os_tag == .macos or os_tag == .freebsd or os_tag == .openbsd or os_tag == .netbsd,
            .is_windows = os_tag == .windows,
            .is_macos = os_tag == .macos,
            .is_linux = os_tag == .linux,
            .pointer_width = @bitSizeOf(usize),
        };
    }

    pub fn matchesOs(name: []const u8): bool {
        return std.mem.eql(u8, _.os_name, name);
    }

    pub fn matchesArch(name: []const u8): bool {
        return std.mem.eql(u8, _.arch_name, name);
    }
}

/// Select `when_true` or `when_false` based on a compile-time boolean condition (mirrors `if_cfg!`).
pub fn ifCfg(comptime T: type, comptime cond: bool, when_true: T, when_false: T): T {
    if (comptime cond) return when_true;
    return when_false;
}

/// Match host OS against a `(linux, macos, windows, fallback)` tuple (mirrors `match_cfg!`).
pub fn matchOsCfg(comptime T: type, on_linux: T, on_macos: T, on_windows: T, fallback: T): T {
    return switch (@import("builtin").os.tag) {
        .linux => on_linux,
        .macos => on_macos,
        .windows => on_windows,
        else => fallback,
    };
}

// ============================================================================
// Syntax Extension Diagnostics (`ext_bail!`, `ext_bail_if!`, `ext_expect!`)
// ============================================================================

pub struct Span {
    pub start: usize,
    pub end: usize,

    pub static fn init(start: usize, end: usize): Span {
        return Span{ .start = start, .end = end };
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }
}

pub struct SpanDiagnostic {
    pub span: Span,
    pub message: []const u8,
}

/// Minimal syntax-extension context collecting span errors (mirrors `ExtCtxt` in `src/syntax_ext.rs`).
pub struct ExtCtxt {
    pub diagnostics: std.ArrayListUnmanaged(SpanDiagnostic),

    pub static fn init(): ExtCtxt {
        return ExtCtxt{ .diagnostics = std.ArrayListUnmanaged(SpanDiagnostic).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.diagnostics.deinit(allocator);
    }

    pub fn spanErr(*_, allocator: std.mem.Allocator, sp: Span, msg: []const u8): !void {
        try _.diagnostics.append(allocator, SpanDiagnostic{ .span = sp, .message = msg });
    }

    pub fn hasErrors(): bool {
        return _.diagnostics.items.len > 0;
    }

    pub fn errorCount(): usize {
        return _.diagnostics.items.len;
    }
}

/// Record a span error on `cx` and return `error.SyntaxExtensionBail` (mirrors `ext_bail!`).
pub fn extBail(allocator: std.mem.Allocator, cx: *ExtCtxt, sp: Span, msg: []const u8): !void {
    try cx.spanErr(allocator, sp, msg);
    return error.SyntaxExtensionBail;
}

/// Bail with a span error if `cond` is `true` (mirrors `ext_bail_if!`).
pub fn extBailIf(allocator: std.mem.Allocator, cond: bool, cx: *ExtCtxt, sp: Span, msg: []const u8): !void {
    if (cond) return extBail(allocator, cx, sp, msg);
}

/// Unwrap `opt` or record a span error on `cx` and fail (mirrors `ext_expect!`).
pub fn extExpect(comptime T: type, allocator: std.mem.Allocator, cx: *ExtCtxt, sp: Span, opt: T?, msg: []const u8): !T {
    if (v := opt) return v;
    try cx.spanErr(allocator, sp, msg);
    return error.SyntaxExtensionBail;
}

// ============================================================================
// Test Assertion Helpers (`test_eq!`)
// ============================================================================

/// Assert equality of two scalar values, returning `error.AssertionFailed` on mismatch (mirrors `test_eq!`).
pub fn testEq(comptime T: type, left: T, right: T): !void {
    if (left != right) return error.AssertionFailed;
}

/// Assert byte-slice equality, returning `error.AssertionFailed` on mismatch.
pub fn testEqSlices(left: []const u8, right: []const u8): !void {
    if (!std.mem.eql(u8, left, right)) return error.AssertionFailed;
}

/// Assert inequality of two scalar values, returning `error.AssertionFailed` when equal.
pub fn testNe(comptime T: type, left: T, right: T): !void {
    if (left == right) return error.AssertionFailed;
}

/// Assert that a boolean condition is `true`.
pub fn testTrue(cond: bool): !void {
    if (!cond) return error.AssertionFailed;
}

/// Assert that a boolean condition is `false`.
pub fn testFalse(cond: bool): !void {
    if (cond) return error.AssertionFailed;
}

/// Return `true` if `value` does not equal any element in `excluded`.
pub fn matchesNoneOf(comptime T: type, value: T, excluded: []const T): bool {
    return !matchesAny(T, value, excluded);
}

/// Return `true` if every element in `items` satisfies predicate `pred`.
pub fn matchesAll(comptime T: type, items: []const T, pred: *const fn (T) bool): bool {
    let i: usize = 0;
    while (i < items.len) {
        if (!pred(items[i])) return false;
        i += 1;
    }
    return true;
}

/// Conditionally format a string only when `input.len > 0`, otherwise return `fallback` borrowed.
pub fn formatIfNonEmpty(
    allocator: std.mem.Allocator,
    input: []const u8,
    fallback: []const u8,
    comptime fmt: []const u8,
    args: anytype,
): !CowStr {
    return formatIf(allocator, input.len > 0, fallback, fmt, args);
}
