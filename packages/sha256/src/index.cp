// Source: crates.io/sha256@1.6.0 (https://github.com/baoyachi/sha256-rs, MIT OR Apache-2.0) | Upstream LOC: 364 -> CP LOC: 356 (97.8%)
// Ergonomic SHA-256 digest / try_digest utilities for strings, bytes, Unicode codepoints, streams, and files.
// Reuses CP standard libraries `cap:crypto` and `cap:fs`.

const std = @import("std");
import {
    sha256 as cryptoSha256,
    sha256Raw as cryptoSha256Raw,
    Hash,
    HashAlgorithm,
    bytesToHex,
} from "cap:crypto";
import {
    exists as fsExists,
    isDirectory as fsIsDirectory,
    readFileSync as fsReadFileSync,
} from "cap:fs";

/// Length of a raw SHA-256 digest in bytes.
pub const DIGEST_BYTES_LEN: usize = 32;

/// Length of a hex-encoded SHA-256 digest in ASCII characters.
pub const DIGEST_HEX_LEN: usize = 64;

/// Default streaming read buffer size matching upstream `sha256` (1024 bytes).
pub const DEFAULT_BUF_SIZE: usize = 1024;

/// Error set returned by fallible SHA-256 digest operations (`tryDigest`, `digestFile`, `calc`).
pub const Sha256Error = error{
    FileNotFound,
    IsADirectory,
    InvalidPath,
    ReadFailed,
    InvalidUtf8,
    BufferTooSmall,
    OutOfMemory,
};

/// Fixed-size stack-allocated hex digest representation (64 lowercase ASCII hex chars).
pub struct HexDigest {
    buf: [64]u8,

    /// Construct a `HexDigest` from a 32-byte raw SHA-256 digest.
    pub static fn fromRaw(raw: [32]u8): HexDigest {
        const hex = std.fmt.bytesToHex(raw, .lower);
        return HexDigest{ .buf = hex };
    }

    /// Borrow the 64-byte lowercase hexadecimal slice.
    pub fn asSlice(): []const u8 {
        return _.buf[0..64];
    }

    /// Compare two `HexDigest` values for equality.
    pub fn eql(other: HexDigest): bool {
        let i: usize = 0;
        while (i < 64) {
            if (_.buf[i] != other.buf[i]) return false;
            i += 1;
        }
        return true;
    }

    /// Compare this `HexDigest` against a hex string slice (case-sensitive lowercase).
    pub fn eqlSlice(expected: []const u8): bool {
        if (expected.len != 64) return false;
        let i: usize = 0;
        while (i < 64) {
            if (_.buf[i] != expected[i]) return false;
            i += 1;
        }
        return true;
    }

    /// Allocate a heap-owned copy of the 64-byte hex string using the provided allocator.
    pub fn toOwned(alloc: std.mem.Allocator): ![]u8 {
        let out = unsafe { alloc.alloc(u8, 64) } catch return Sha256Error.OutOfMemory;
        @memcpy(out, _.buf[0..64]);
        return out;
    }
}

/// Streaming SHA-256 calculator selector (mirrors upstream `CalculatorSelector` + `Sha256` / `OpenSslSha256`).
pub struct Sha256Calculator {
    hasher: *Hash,
    finalized: bool,

    /// Create a new streaming SHA-256 calculator backed by `cap:crypto`.
    pub static fn init(): Sha256Calculator {
        return Sha256Calculator{
            .hasher = Hash.init(HashAlgorithm.Sha256),
            .finalized = false,
        };
    }

    /// Feed a chunk of bytes into the running SHA-256 state (`CalculatorSelector::update_inner`).
    pub fn updateInner(*_, data: []const u8) {
        if (_.finalized) return;
        * = _.hasher.update(data);
    }

    /// Convenience alias for `updateInner`.
    pub fn update(*_, data: []const u8) {
        _.updateInner(data);
    }

    /// Finalize the running SHA-256 state into a 32-byte raw digest (`CalculatorSelector::finish_inner`).
    pub fn finishInner(*_): [32]u8 {
        _.finalized = true;
        let out: [32]u8 = undefined;
        _.hasher.h256.final(&out);
        return out;
    }

    /// Finalize and return a stack-allocated `HexDigest`.
    pub fn finishHex(*_): HexDigest {
        const raw = _.finishInner();
        return HexDigest.fromRaw(raw);
    }

    /// Finalize and return a newly allocated lowercase hex string.
    pub fn finishString(*_): string {
        const raw = _.finishInner();
        return encodeHexString(raw);
    }
}

/// Alias matching upstream `openssl_sha256::OpenSslSha256` backend selector.
pub type OpenSslSha256 = Sha256Calculator;

/// Byte-slice reader implementing the upstream `CalculatorInput` pattern.
pub struct SliceInput {
    data: []const u8,
    pos: usize,

    /// Construct a `SliceInput` over an arbitrary byte slice.
    pub static fn init(data: []const u8): SliceInput {
        return SliceInput{
            .data = data,
            .pos = 0,
        };
    }

    /// Read up to `buf.len` bytes into `buf`, returning the number of bytes copied (0 on EOF).
    pub fn readInner(*_, buf: []u8): !usize {
        if (_.pos >= _.data.len) return 0;
        const avail = _.data.len - _.pos;
        const n = if (avail < buf.len) avail else buf.len;
        @memcpy(buf[0..n], _.data[_.pos .. _.pos + n]);
        _.pos += n;
        return n;
    }

    /// Reset the read cursor to the start of the slice.
    pub fn reset(*_) {
        _.pos = 0;
    }

    /// Return the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }
}

/// Internal helper: encode a 32-byte raw SHA-256 digest into a lowercase 64-byte hex string.
fn encodeHexString(raw: [32]u8): string {
    const hex = std.fmt.bytesToHex(raw, .lower);
    let out = unsafe { std.heap.page_allocator.alloc(u8, 64) } catch unreachable;
    @memcpy(out, hex[0..64]);
    return out;
}

/// Internal helper matching upstream `__digest__(data: &[u8]) -> String`.
fn internalDigest(data: []const u8): string {
    return cryptoSha256(data);
}

/// Compute the lowercase hex SHA-256 digest of a UTF-8 string or byte slice.
///
/// Mirrors `sha256::digest(&str)` / `sha256::digest(&[u8])`.
pub fn digest(input: []const u8): string {
    return internalDigest(input);
}

/// Compute the raw 32-byte SHA-256 digest of a byte slice.
pub fn digestRaw(input: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    cryptoSha256Raw(&out, input);
    return out;
}

/// Compute the stack-allocated 64-byte `HexDigest` of a byte slice (zero heap allocation).
pub fn digestStack(input: []const u8): HexDigest {
    return HexDigest.fromRaw(digestRaw(input));
}

/// Compute the lowercase hex SHA-256 digest of a byte slice (mirrors `sha256::digest_bytes`).
pub fn digestBytes(input: []const u8): string {
    return internalDigest(input);
}

/// Compute the lowercase hex SHA-256 digest of a single Unicode scalar value (mirrors `sha256::digest(char)`).
pub fn digestChar(codepoint: u21): !string {
    let utf8_buf: [4]u8 = [0, 0, 0, 0];
    const len = std.unicode.utf8Encode(codepoint, &utf8_buf) catch return Sha256Error.InvalidUtf8;
    return internalDigest(utf8_buf[0..len]);
}

/// Compute the lowercase hex SHA-256 digest of an ASCII byte (single-byte convenience).
pub fn digestByte(b: u8): string {
    const arr: [1]u8 = [b];
    return internalDigest(arr[0..1]);
}

/// Compute the lowercase hex SHA-256 digest of a slice using an explicit allocator.
pub fn digestAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    const raw = digestRaw(input);
    const hex = HexDigest.fromRaw(raw);
    return hex.toOwned(alloc);
}

/// Stream-calculate a SHA-256 hex digest from a `SliceInput` and `Sha256Calculator`
/// using the upstream 1024-byte chunk loop (`calc`).
pub fn calc(input: *SliceInput, selector: *Sha256Calculator): !string {
    let buf: [DEFAULT_BUF_SIZE]u8 = undefined;
    while (true) {
        const n = try input.readInner(&buf);
        if (n == 0) break;
        selector.updateInner(buf[0..n]);
    }
    const raw = selector.finishInner();
    return encodeHexString(raw);
}

/// Async-style chunked calculator mirroring upstream `async_digest::async_calc`.
pub fn asyncCalc(input: *SliceInput, selector: *Sha256Calculator): !string {
    return calc(input, selector);
}

/// Compute the lowercase hex SHA-256 digest of a file at `path`.
///
/// Mirrors `sha256::try_digest(Path::new(path))`.
/// Validates path existence and rejects directories before reading via `cap:fs`.
pub fn tryDigest(path: string): !string {
    if (path.len == 0) {
        return Sha256Error.InvalidPath;
    }
    if (!fsExists(path)) {
        return Sha256Error.FileNotFound;
    }
    if (fsIsDirectory(path)) {
        return Sha256Error.IsADirectory;
    }
    const content = fsReadFileSync(path);
    let reader = SliceInput.init(content);
    let selector = Sha256Calculator.init();
    return calc(&reader, &selector);
}

/// Compute the lowercase hex SHA-256 digest of a file at `path` into a caller-provided 64-byte buffer.
pub fn tryDigestInto(path: string, out_hex: *[64]u8): !void {
    if (path.len == 0) {
        return Sha256Error.InvalidPath;
    }
    if (!fsExists(path)) {
        return Sha256Error.FileNotFound;
    }
    if (fsIsDirectory(path)) {
        return Sha256Error.IsADirectory;
    }
    const content = fsReadFileSync(path);
    const raw = digestRaw(content);
    const hex = std.fmt.bytesToHex(raw, .lower);
    @memcpy(out_hex[0..64], hex[0..64]);
}

/// Compute the raw 32-byte SHA-256 digest of a file at `path`.
pub fn tryDigestRaw(path: string): ![32]u8 {
    if (path.len == 0) {
        return Sha256Error.InvalidPath;
    }
    if (!fsExists(path)) {
        return Sha256Error.FileNotFound;
    }
    if (fsIsDirectory(path)) {
        return Sha256Error.IsADirectory;
    }
    const content = fsReadFileSync(path);
    return digestRaw(content);
}

/// Compute the lowercase hex SHA-256 digest of a file at `path` (mirrors `sha256::digest_file`).
pub fn digestFile(path: string): !string {
    return tryDigest(path);
}

/// Async-compatible file SHA-256 digest entry point (mirrors `sha256::try_async_digest`).
pub fn tryAsyncDigest(path: string): !string {
    return tryDigest(path);
}

/// Async-compatible OpenSSL-selector file SHA-256 digest entry point (mirrors `sha256::try_async_openssl_digest`).
pub fn tryAsyncOpensslDigest(path: string): !string {
    if (path.len == 0) {
        return Sha256Error.InvalidPath;
    }
    if (!fsExists(path)) {
        return Sha256Error.FileNotFound;
    }
    if (fsIsDirectory(path)) {
        return Sha256Error.IsADirectory;
    }
    const content = fsReadFileSync(path);
    let reader = SliceInput.init(content);
    let selector = OpenSslSha256.init();
    return asyncCalc(&reader, &selector);
}

/// Verify that `input` matches an expected 64-character hex SHA-256 digest (case-insensitive).
pub fn verifyDigest(input: []const u8, expected_hex: []const u8): bool {
    if (expected_hex.len != DIGEST_HEX_LEN) return false;
    const actual = digestStack(input);
    let i: usize = 0;
    while (i < DIGEST_HEX_LEN) {
        let c = expected_hex[i];
        if (c >= 'A' and c <= 'F') {
            c = c + 32;
        }
        if (actual.buf[i] != c) return false;
        i += 1;
    }
    return true;
}

/// Verify that the file at `path` matches an expected 64-character hex SHA-256 digest.
pub fn tryVerifyFile(path: string, expected_hex: []const u8): !bool {
    if (expected_hex.len != DIGEST_HEX_LEN) return false;
    const raw = try tryDigestRaw(path);
    const actual = HexDigest.fromRaw(raw);
    let i: usize = 0;
    while (i < DIGEST_HEX_LEN) {
        let c = expected_hex[i];
        if (c >= 'A' and c <= 'F') {
            c = c + 32;
        }
        if (actual.buf[i] != c) return false;
        i += 1;
    }
    return true;
}

/// Re-export `bytesToHex` from `cap:crypto` for callers formatting raw digests.
pub fn formatRawHex(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    return bytesToHex(alloc, raw);
}
