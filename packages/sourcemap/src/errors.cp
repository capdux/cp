// Error types and sentinel constants for sourcemap (mirrors getsentry/rust-sourcemap).
const std = @import("std");

/// Tombstone sentinel for absent source or name IDs (matches Rust `!0u32`).
pub const NO_ID: u32 = std.math.maxInt(u32);

pub error SourceMapError {
    Utf8Error,
    BadJson,
    VlqLeftover,
    VlqNoValues,
    VlqOverflow,
    BadSegmentSize,
    BadSourceReference,
    BadNameReference,
    IncompatibleSourceMap,
    InvalidDataUrl,
    CannotFlatten,
    InvalidRamBundleMagic,
    InvalidRamBundleIndex,
    InvalidRamBundleEntry,
    NotARamBundle,
    InvalidRangeMappingIndex,
    InvalidBase64,
    OutOfMemory,
}

/// Human-readable error description matching upstream `sourcemap::Error` Display messages.
pub fn errorMessage(err_val: SourceMapError): []const u8 {
    return switch (err_val) {
        error.Utf8Error => "invalid UTF-8 in sourcemap",
        error.BadJson => "bad json in sourcemap",
        error.VlqLeftover => "leftover cur/shift in vlq decode",
        error.VlqNoValues => "vlq decode did not produce any values",
        error.VlqOverflow => "vlq decode caused an overflow",
        error.BadSegmentSize => "unexpected VLQ segment size, expected 1, 4, or 5",
        error.BadSourceReference => "bad reference to source index",
        error.BadNameReference => "bad reference to name index",
        error.IncompatibleSourceMap => "encountered incompatible sourcemap format",
        error.InvalidDataUrl => "the provided data URL is invalid",
        error.CannotFlatten => "cannot flatten the indexed sourcemap",
        error.InvalidRamBundleMagic => "invalid magic number for ram bundle",
        error.InvalidRamBundleIndex => "invalid module index in ram bundle",
        error.InvalidRamBundleEntry => "invalid ram bundle module entry",
        error.NotARamBundle => "not a ram bundle",
        error.InvalidRangeMappingIndex => "invalid range mapping index",
        error.InvalidBase64 => "invalid base64 character",
        error.OutOfMemory => "out of memory",
    };
}

/// Debug ID representation (UUID string, e.g. `"12345678-1234-5678-1234-567812345678"`).
pub struct DebugId {
    pub raw: [36]u8,

    pub static fn parse(s: []const u8): DebugId? {
        const trimmed = std.mem.trim(u8, s, " \t\r\n");
        if (trimmed.len != 36) return null;
        if (trimmed[8] != '-' or trimmed[13] != '-' or trimmed[18] != '-' or trimmed[23] != '-') {
            return null;
        }
        let out = DebugId { raw: [0; 36] };
        for (i of 0..36) {
            const c = trimmed[i];
            if (i == 8 or i == 13 or i == 18 or i == 23) {
                out.raw[i] = '-';
            } else if (std.ascii.isHex(c)) {
                out.raw[i] = std.ascii.toLower(c);
            } else {
                return null;
            }
        }
        return out;
    }

    pub fn slice(*_): []const u8 {
        return _.raw[0..36];
    }

    pub fn eql(other: DebugId): bool {
        const a = _.raw;
        return std.mem.eql(u8, &a, &other.raw);
    }
}
