// Display-safe quoting for arbitrary byte slices.
// 1:1 port of `gix-quote/src/display.rs`.

import { Vec } from "cap:collections";

/// Return `true` if `b` is a printable ASCII byte that does not need escaping in debug format
/// (i.e., `0x20..=0x7E` excluding `"` and `\`).
fn isSafeDisplayAscii(b: u8): bool {
    return b >= 0x20 && b <= 0x7e && b != '"' && b != '\\';
}

/// Append a single byte's lowercase hexadecimal escape `\xHH` into `scratch`.
fn pushHexEscape(scratch: *Vec<u8>, b: u8) {
    const hex = "0123456789abcdef";
    scratch.push('\\');
    scratch.push('x');
    scratch.push(hex[@as(usize, @intCast((b >> 4) & 0x0f))]);
    scratch.push(hex[@as(usize, @intCast(b & 0x0f))]);
}

/// Append a single byte's Rust/BStr debug-escaped representation into `scratch`.
fn pushDebugByte(scratch: *Vec<u8>, b: u8) {
    if (b == '\t') {
        scratch.push('\\');
        scratch.push('t');
    } else if (b == '\r') {
        scratch.push('\\');
        scratch.push('r');
    } else if (b == '\n') {
        scratch.push('\\');
        scratch.push('n');
    } else if (b == '\\') {
        scratch.push('\\');
        scratch.push('\\');
    } else if (b == '"') {
        scratch.push('\\');
        scratch.push('"');
    } else if (b == 0) {
        scratch.push('\\');
        scratch.push('0');
    } else if (b >= 0x20 && b <= 0x7e) {
        scratch.push(b);
    } else {
        pushHexEscape(scratch, b);
    }
}

/// Format `input` using Rust `BStr` `Debug` representation (surrounded by `"`).
/// Valid UTF-8 non-ASCII printable characters are preserved as-is; invalid UTF-8 bytes
/// and ASCII control characters are escaped.
fn writeBstrDebug(scratch: *Vec<u8>, input: []const u8) {
    scratch.push('"');
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b < 0x80) {
            pushDebugByte(scratch, b);
            i += 1;
        } else {
            // Check for valid multi-byte UTF-8 sequence (2, 3, or 4 bytes).
            let seqLen: usize = 0;
            if ((b & 0xe0) == 0xc0 && i + 1 < input.len && (input[i + 1] & 0xc0) == 0x80) {
                const cp: u32 = (@as(u32, b & 0x1f) << 6) | @as(u32, input[i + 1] & 0x3f);
                if (cp >= 0x80) {
                    seqLen = 2;
                }
            } else if ((b & 0xf0) == 0xe0 && i + 2 < input.len && (input[i + 1] & 0xc0) == 0x80 && (input[i + 2] & 0xc0) == 0x80) {
                const cp: u32 = (@as(u32, b & 0x0f) << 12) | (@as(u32, input[i + 1] & 0x3f) << 6) | @as(u32, input[i + 2] & 0x3f);
                if (cp >= 0x800 && !(cp >= 0xd800 && cp <= 0xdfff)) {
                    seqLen = 3;
                }
            } else if ((b & 0xf8) == 0xf0 && i + 3 < input.len && (input[i + 1] & 0xc0) == 0x80 && (input[i + 2] & 0xc0) == 0x80 && (input[i + 3] & 0xc0) == 0x80) {
                const cp: u32 = (@as(u32, b & 0x07) << 18) | (@as(u32, input[i + 1] & 0x3f) << 12) | (@as(u32, input[i + 2] & 0x3f) << 6) | @as(u32, input[i + 3] & 0x3f);
                if (cp >= 0x10000 && cp <= 0x10ffff) {
                    seqLen = 4;
                }
            }

            if (seqLen > 0) {
                let k: usize = 0;
                while (k < seqLen) {
                    scratch.push(input[i + k]);
                    k += 1;
                }
                i += seqLen;
            } else {
                pushHexEscape(scratch, b);
                i += 1;
            }
        }
    }
    scratch.push('"');
}

/// Compare two byte slices for equality.
fn slicesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return arbitrary bytes as text safe for display, quoting the entire value with its debug
/// representation if it contains control characters, quotes, backslashes, or invalid UTF-8.
///
/// Examples:
/// - `"hello world"` -> `hello world` (no escaping).
/// - `"hello\nworld"` -> `"hello\nworld"` (newline escaped and the entire value quoted).
///
/// Safe text borrows `input`; quoted text borrows the reusable `scratch` buffer, which is cleared
/// on each call. This quoting is for display, not for passing arguments to a shell.
pub fn forDisplay(input: []const u8, scratch: *Vec<u8>): []const u8 {
    scratch.clear();
    writeBstrDebug(scratch, input);
    const dbg = scratch.asSlice();
    let debugMatchesInput = false;
    if (dbg.len >= 2 && dbg[0] == '"' && dbg[dbg.len - 1] == '"') {
        const inner = dbg[1..(dbg.len - 1)];
        if (slicesEqual(inner, input)) {
            debugMatchesInput = true;
        }
    }
    if (debugMatchesInput) {
        return input;
    }
    return scratch.asSlice();
}

/// Snake-case alias matching Rust `gix_quote::for_display`.
pub fn for_display(input: []const u8, scratch: *Vec<u8>): []const u8 {
    return forDisplay(input, scratch);
}
