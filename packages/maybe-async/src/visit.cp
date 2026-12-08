// AST/source rewriting visitor for `maybe-async` (mirrors upstream `src/visit.rs` & `src/parse.rs`).
// Strips `async` / `async move` / `.await`, unwraps `impl Future<Output = T> + ...` (AFIT),
// and handles `#[maybe_async::must_be_sync]` / `#[maybe_async::must_be_async]` nested attributes.

const std = @import("std");

/// Async-trait mode parsed from `#[maybe_async(Send | ?Send | AFIT)]`.
pub enum AsyncTraitMode {
    Send,
    NotSend,
    Afit,

    pub static fn parse(raw_arg: []const u8): !AsyncTraitMode {
        const s = std.mem.trim(u8, raw_arg, " \t\n\r");
        if (s.len == 0 or std.mem.eql(u8, s, "Send")) return AsyncTraitMode.Send;
        if (std.mem.eql(u8, s, "?Send")) return AsyncTraitMode.NotSend;
        if (std.mem.eql(u8, s, "AFIT")) return AsyncTraitMode.Afit;
        return error.InvalidMaybeAsyncArg;
    }

    /// Return the `#[async_trait::async_trait...]` attribute prefix emitted for trait/impl items, or `null` for `AFIT`.
    pub fn asyncTraitAttr(): ([]const u8)? {
        return switch (_) {
            .Send => "#[async_trait::async_trait]",
            .NotSend => "#[async_trait::async_trait(?Send)]",
            .Afit => null,
        };
    }
}

/// Statistics collected during a `convertToSync` pass (mirrors `AsyncToSync` visitor).
pub struct RewriteStats {
    pub async_keywords_removed: usize,
    pub async_move_removed: usize,
    pub awaits_removed: usize,
    pub future_outputs_unwrapped: usize,
    pub sync_impls_kept: usize,
    pub async_impls_dropped: usize,

    pub static fn zero(): RewriteStats {
        return RewriteStats{
            .async_keywords_removed = 0,
            .async_move_removed = 0,
            .awaits_removed = 0,
            .future_outputs_unwrapped = 0,
            .sync_impls_kept = 0,
            .async_impls_dropped = 0,
        };
    }

    pub fn totalTransformations(): usize {
        return _.async_keywords_removed + _.async_move_removed + _.awaits_removed + _.future_outputs_unwrapped;
    }
}

/// Output of `convertToSyncWithStats`.
pub struct RewriteOutput {
    pub code: []u8,
    pub stats: RewriteStats,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.code);
        _.code = "";
    }
}

/// Strip all `async move`, `async`, and `.await` constructs from Rust/CP source code,
/// while preserving string literals, char literals, and line comments intact.
pub fn convertToSyncWithStats(allocator: std.mem.Allocator, src: []const u8): !RewriteOutput {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let stats = RewriteStats.zero();

    let i: usize = 0;
    while (i < src.len) {
        // 1. Line comment `// ... \n` -> copy verbatim
        if (i + 1 < src.len and src[i] == '/' and src[i + 1] == '/') {
            const nl = std.mem.indexOfScalarPos(u8, src, i, '\n') orelse src.len;
            const end = if (nl < src.len) nl + 1 else src.len;
            try out.appendSlice(allocator, src[i..end]);
            i = end;
            continue;
        }

        // 2. Block comment `/* ... */` -> copy verbatim
        if (i + 1 < src.len and src[i] == '/' and src[i + 1] == '*') {
            const close_c = std.mem.indexOfPos(u8, src, i + 2, "*/") orelse (src.len - 2);
            const end = if (close_c + 2 <= src.len) close_c + 2 else src.len;
            try out.appendSlice(allocator, src[i..end]);
            i = end;
            continue;
        }

        // 3. String literal `"..."` -> copy verbatim (respecting `\"` escapes)
        if (src[i] == '"') {
            let j = i + 1;
            while (j < src.len) {
                if (src[j] == '\\' and j + 1 < src.len) {
                    j += 2;
                    continue;
                }
                if (src[j] == '"') {
                    j += 1;
                    break;
                }
                j += 1;
            }
            try out.appendSlice(allocator, src[i..j]);
            i = j;
            continue;
        }

        // 4. `.await` postfix operator (with optional whitespace before `await`)
        if (src[i] == '.') {
            const after_dot = skipWs(src, i + 1);
            if (startsWithKeyword(src, after_dot, "await")) {
                stats.awaits_removed += 1;
                i = after_dot + 5;
                continue;
            }
        }

        // 5. `async move { ... }` or `async fn` / `async { ... }` / `async |...|`
        if (isWordBoundaryBefore(src, i) and startsWithKeyword(src, i, "async")) {
            const after_async = skipWs(src, i + 5);
            if (startsWithKeyword(src, after_async, "move")) {
                stats.async_move_removed += 1;
                i = skipWs(src, after_async + 4);
                continue;
            }
            if (after_async < src.len and (startsWithKeyword(src, after_async, "fn") or
                startsWithKeyword(src, after_async, "unsafe") or
                src[after_async] == '{' or src[after_async] == '|'))
            {
                stats.async_keywords_removed += 1;
                i = after_async;
                continue;
            }
        }

        // 6. AFIT return type `-> impl Future<Output = T> + Send + '_` -> `-> T`
        if (i + 1 < src.len and src[i] == '-' and src[i + 1] == '>') {
            if (unwrapped := tryUnwrapAfitFuture(src, i + 2)) {
                try out.appendSlice(allocator, "-> ");
                try out.appendSlice(allocator, unwrapped.output_type);
                stats.future_outputs_unwrapped += 1;
                i = unwrapped.next_pos;
                continue;
            }
        }

        try out.append(allocator, src[i]);
        i += 1;
    }

    return RewriteOutput{
        .code = try out.toOwnedSlice(allocator),
        .stats = stats,
    };
}

/// Convenience wrapper returning only the rewritten sync code.
pub fn convertToSync(allocator: std.mem.Allocator, src: []const u8): ![]u8 {
    let res = try convertToSyncWithStats(allocator, src);
    return res.code;
}

/// Result of unwrapping an AFIT `impl Future<Output = T> + ...` return type.
pub struct AfitUnwrap {
    pub output_type: []const u8,
    pub next_pos: usize,
}

/// Attempt to parse `impl [core::future::|std::future::]Future<Output = T> [+ Bounds...]` starting at `pos`.
pub fn tryUnwrapAfitFuture(src: []const u8, start: usize): AfitUnwrap? {
    let p = skipWs(src, start);
    if (!startsWithKeyword(src, p, "impl")) return null;
    p = skipWs(src, p + 4);

    // Optional path prefix: `std::future::` or `core::future::` or `future::`
    if (std.mem.startsWith(u8, src[p..], "std::future::")) {
        p += "std::future::".len;
    } else if (std.mem.startsWith(u8, src[p..], "core::future::")) {
        p += "core::future::".len;
    } else if (std.mem.startsWith(u8, src[p..], "future::")) {
        p += "future::".len;
    }

    if (!startsWithKeyword(src, p, "Future")) return null;
    p = skipWs(src, p + 6);
    if (p >= src.len or src[p] != '<') return null;

    const close_angle = findMatchingAngle(src, p) orelse return null;
    const inner = std.mem.trim(u8, src[p + 1 .. close_angle], " \t\n\r");
    if (!startsWithKeyword(inner, 0, "Output")) return null;
    const eq = std.mem.indexOfScalar(u8, inner, '=') orelse return null;
    const out_ty = std.mem.trim(u8, inner[eq + 1 ..], " \t\n\r");
    if (out_ty.len == 0) return null;

    // Consume trailing `+ Send`, `+ Sync`, `+ '_`, `+ 'static` trait bounds up to `{`, `;`, or `where`.
    let end_p = close_angle + 1;
    while (end_p < src.len) {
        const ws_end = skipWs(src, end_p);
        if (ws_end < src.len and src[ws_end] == '+') {
            let b = skipWs(src, ws_end + 1);
            while (b < src.len and src[b] != '+' and src[b] != '{' and src[b] != ';' and src[b] != '\n') {
                if (startsWithKeyword(src, b, "where")) break;
                b += 1;
            }
            end_p = b;
            continue;
        }
        break;
    }

    return AfitUnwrap{
        .output_type = out_ty,
        .next_pos = end_p,
    };
}

/// Detect whether `src` contains any `async` keyword or `.await` expression (outside comments/strings).
pub fn containsAsyncConstructs(allocator: std.mem.Allocator, src: []const u8): !bool {
    let res = try convertToSyncWithStats(allocator, src);
    defer res.deinit(allocator);
    return res.stats.totalTransformations() > 0;
}

/// Replace `async_trait` macro calls on a block when switching to sync mode.
pub fn stripAsyncTraitAttr(allocator: std.mem.Allocator, src: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < src.len) {
        const line_end = std.mem.indexOfScalarPos(u8, src, pos, '\n') orelse src.len;
        const next_pos = if (line_end < src.len) line_end + 1 else src.len;
        const trimmed = std.mem.trim(u8, src[pos..line_end], " \t\r");
        if (std.mem.startsWith(u8, trimmed, "#[async_trait") or std.mem.startsWith(u8, trimmed, "#[async_trait::async_trait")) {
            pos = next_pos;
            continue;
        }
        try out.appendSlice(allocator, src[pos..next_pos]);
        pos = next_pos;
    }
    return out.toOwnedSlice(allocator);
}

// ============================================================================
// Internal Lexing Utilities
// ============================================================================

pub fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == '\n' or s[i] == '\r')) {
        i += 1;
    }
    return i;
}

pub fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_';
}

pub fn isWordBoundaryBefore(s: []const u8, pos: usize): bool {
    if (pos == 0) return true;
    return !isIdentChar(s[pos - 1]);
}

pub fn startsWithKeyword(s: []const u8, pos: usize, kw: []const u8): bool {
    if (pos + kw.len > s.len) return false;
    if (!std.mem.eql(u8, s[pos .. pos + kw.len], kw)) return false;
    if (pos + kw.len < s.len and isIdentChar(s[pos + kw.len])) return false;
    return true;
}

pub fn findMatchingAngle(s: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let i = open_idx;
    while (i < s.len) {
        if (s[i] == '<') {
            depth += 1;
        } else if (s[i] == '>') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}
