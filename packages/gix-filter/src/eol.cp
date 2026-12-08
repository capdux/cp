// End-of-line (LF / CRLF) analysis, round-trip safety checking, and bidirectional conversion.
// Mirrors crates.io/gix-filter/src/eol/{mod,utils,convert_to_git,convert_to_worktree}.rs.

const std = @import("std");

/// Target end-of-line style.
pub enum EolMode: u8 {
    /// Unix / Git canonical (`\n`) line endings.
    lf,
    /// Windows (`\r\n`) line endings.
    crlf,

    pub static fn native(): EolMode {
        return EolMode.lf;
    }
}

/// Possible states for Git's `core.autocrlf`.
pub enum AutoCrlf: u8 {
    /// Equivalent to `text=auto eol=lf` (convert CRLF to LF on check-in, leave LF on checkout).
    input,
    /// Equivalent to `text=auto eol=crlf` (convert CRLF to LF on check-in, LF to CRLF on checkout).
    enabled,
    /// No automatic CRLF conversion.
    disabled,
}

/// Condensed representation of `crlf`, `text`, and `eol` gitattributes.
pub enum AttributesDigest: u8 {
    /// `-text` / `binary`
    binary,
    /// `text`
    text,
    /// `text eol=lf`
    text_input,
    /// `text eol=crlf`
    text_crlf,
    /// `text=auto`
    text_auto,
    /// `text=auto eol=crlf`
    text_auto_crlf,
    /// `text=auto eol=lf`
    text_auto_input,

    pub static fn fromMode(mode: EolMode): AttributesDigest {
        return switch (mode) {
            .lf => AttributesDigest.text_input,
            .crlf => AttributesDigest.text_crlf,
        };
    }

    pub static fn fromAutoCrlf(ac: AutoCrlf): AttributesDigest {
        return switch (ac) {
            .input => AttributesDigest.text_auto_input,
            .enabled => AttributesDigest.text_auto_crlf,
            .disabled => AttributesDigest.binary,
        };
    }

    /// Resolve effective checkout/worktree EOL mode given `config`.
    pub fn toWorktreeMode(config: EolConfiguration): EolMode? {
        return switch (_) {
            .binary => null,
            .text_input, .text_auto_input => EolMode.lf,
            .text_crlf, .text_auto_crlf => EolMode.crlf,
            .text, .text_auto => blk: {
                if (config.auto_crlf == AutoCrlf.enabled) break :blk EolMode.crlf;
                if (config.auto_crlf == AutoCrlf.input) break :blk EolMode.lf;
                break :blk config.eol orelse EolMode.native();
            },
        };
    }

    pub fn isAuto(): bool {
        return switch (_) {
            .text_auto, .text_auto_crlf, .text_auto_input => true,
            else => false,
        };
    }
}

/// Git configuration affecting EOL conversions (`core.autocrlf`, `core.eol`).
pub struct EolConfiguration {
    auto_crlf: AutoCrlf,
    eol: EolMode?,

    pub static fn defaultConfig(): EolConfiguration {
        return EolConfiguration {
            auto_crlf: AutoCrlf.disabled,
            eol: null,
        };
    }
}

/// Round-trip safety check policy (`core.safecrlf`) when converting to Git.
pub enum CrlfRoundTripCheck: u8 {
    /// Fail with `error.UnsafeCrlfRoundTrip` if line endings would not round-trip.
    fail,
    /// Allow conversion (caller may log warning).
    warn,
    /// Skip round-trip analysis entirely.
    skip,
}

/// Byte statistics gathered from a buffer for Git's binary & EOL heuristics.
pub struct EolStats {
    null_count: usize,
    lone_cr: usize,
    lone_lf: usize,
    crlf: usize,
    printable: usize,
    non_printable: usize,

    pub static fn zero(): EolStats {
        return EolStats {
            null_count: 0,
            lone_cr: 0,
            lone_lf: 0,
            crlf: 0,
            printable: 0,
            non_printable: 0,
        };
    }

    /// Scan `data` and gather Git-compatible text/binary and line-ending statistics.
    pub static fn fromBytes(data: []const u8): EolStats {
        let stats = EolStats.zero();
        let i: usize = 0;
        while (i < data.len) {
            const c = data[i];
            if (c == '\r') {
                if (i + 1 < data.len && data[i + 1] == '\n') {
                    stats.crlf += 1;
                    i += 2;
                    continue;
                } else {
                    stats.lone_cr += 1;
                }
            } else if (c == '\n') {
                stats.lone_lf += 1;
            } else if (c == 0) {
                stats.null_count += 1;
            } else if (c == 0x7f) {
                stats.non_printable += 1;
            } else if (c < 0x20) {
                // Tab, BS, FF, ESC are considered printable in Git's convert.c heuristic.
                if (c == '\t' || c == 0x08 || c == 0x0c || c == 0x1b) {
                    stats.printable += 1;
                } else if (c == 0x1a && i + 1 == data.len) {
                    // Trailing Ctrl-Z (DOS EOF) is ignored by Git.
                } else {
                    stats.non_printable += 1;
                }
            } else {
                stats.printable += 1;
            }
            i += 1;
        }
        return stats;
    }

    /// Git's standard binary detection heuristic:
    /// binary if any NUL byte is present or `non_printable * 128 > printable`.
    pub fn isBinary(): bool {
        if (_.null_count > 0) return true;
        return (_.printable >> 7) < _.non_printable;
    }

    pub fn hasMixedLineEndings(): bool {
        return _.lone_lf > 0 && _.crlf > 0;
    }
}

/// Errors returned by EOL conversion functions.
pub const EolError = error {
    UnsafeCrlfRoundTrip,
    OutOfMemory,
};

/// Check whether converting `stats` to LF would violate `core.safecrlf`.
pub fn checkSafeCrlf(
    stats: EolStats,
    digest: AttributesDigest,
    config: EolConfiguration,
    roundtrip_check: CrlfRoundTripCheck,
): !void {
    if (roundtrip_check != CrlfRoundTripCheck.fail) return;
    const out_mode = digest.toWorktreeMode(config) orelse return;
    switch (out_mode) {
        .lf => {
            // Checking in CRLF when checkout produces LF is irreversible.
            if (stats.crlf > 0) return error.UnsafeCrlfRoundTrip;
        },
        .crlf => {
            // Checking in lone LF when checkout produces CRLF is irreversible.
            if (stats.lone_lf > 0) return error.UnsafeCrlfRoundTrip;
        },
    }
}

/// Convert `src` line endings from worktree format to Git canonical (`\n`) format, writing to `buf`.
///
/// Returns `true` if `buf` was written with converted bytes, or `false` if `src` needs no change.
pub fn eolConvertToGit(
    alloc: std.mem.Allocator,
    src: []const u8,
    digest: AttributesDigest,
    config: EolConfiguration,
    roundtrip_check: CrlfRoundTripCheck,
    buf: *std.ArrayListUnmanaged(u8),
): !bool {
    if (digest == AttributesDigest.binary || src.len == 0) return false;

    const stats = EolStats.fromBytes(src);
    if (digest.isAuto() && stats.isBinary()) return false;

    // If `text=auto` with no CRLF, nothing to convert (and check safecrlf if needed).
    try checkSafeCrlf(stats, digest, config, roundtrip_check);

    if (stats.crlf == 0) return false;

    // In `text=auto` mode without explicit eol=lf/crlf, if there are no CRLF bytes we already returned.
    buf.clearRetainingCapacity();
    try buf.ensureTotalCapacity(alloc, src.len - stats.crlf);

    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '\r' && i + 1 < src.len && src[i + 1] == '\n') {
            try buf.append(alloc, '\n');
            i += 2;
        } else {
            try buf.append(alloc, src[i]);
            i += 1;
        }
    }
    return true;
}

/// Convert `src` line endings from Git canonical (`\n`) format to worktree format (`\r\n` if CRLF),
/// writing to `buf`.
///
/// Returns `true` if `buf` was written with converted bytes, or `false` if `src` needs no change.
pub fn eolConvertToWorktree(
    alloc: std.mem.Allocator,
    src: []const u8,
    digest: AttributesDigest,
    config: EolConfiguration,
    buf: *std.ArrayListUnmanaged(u8),
): !bool {
    if (digest == AttributesDigest.binary || src.len == 0) return false;
    const mode = digest.toWorktreeMode(config) orelse return false;
    if (mode != EolMode.crlf) return false;

    const stats = EolStats.fromBytes(src);
    if (digest.isAuto() && stats.isBinary()) return false;
    if (stats.lone_lf == 0) return false;
    // Git does not convert files that already contain CRLF in auto mode.
    if (digest.isAuto() && stats.crlf > 0) return false;

    buf.clearRetainingCapacity();
    try buf.ensureTotalCapacity(alloc, src.len + stats.lone_lf);

    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '\r' && i + 1 < src.len && src[i + 1] == '\n') {
            try buf.appendSlice(alloc, "\r\n");
            i += 2;
        } else if (src[i] == '\n') {
            try buf.appendSlice(alloc, "\r\n");
            i += 1;
        } else {
            try buf.append(alloc, src[i]);
            i += 1;
        }
    }
    return true;
}
