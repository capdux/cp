// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-http-cache/src/path_safety.rs | Synced: 2026-12-03
// packages/http-cache/src/path_safety.cp — Path traversal defense & sharded directory helpers.

import { startsWith, endsWith } from "./types.cp";

/// Validates that a body filename from untrusted metadata is a single safe filename
/// of the form `body.<suffix>.bin` with no path separators or parent traversal.
pub fn safeBodyFileName(body_file: string): bool {
    if (!startsWith(body_file, "body.") || !endsWith(body_file, ".bin")) {
        return false;
    }
    if (body_file.len <= 9) {
        return false;
    }
    let i: usize = 0;
    while (i < body_file.len) {
        const c = body_file[i];
        if (c == '/' || c == '\\' || c == 0) return false;
        if (c == '.' && i + 1 < body_file.len && body_file[i + 1] == '.') return false;
        i += 1;
    }
    return true;
}

/// Validates that a cache entry key is a non-empty lowercase hexadecimal stem.
pub fn safeEntryKey(key: string): bool {
    if (key.len == 0) return false;
    let i: usize = 0;
    while (i < key.len) {
        const c = key[i];
        const is_digit = c >= '0' && c <= '9';
        const is_lower_hex = c >= 'a' && c <= 'f';
        if (!is_digit && !is_lower_hex) return false;
        i += 1;
    }
    return true;
}

/// Returns the 2-hex-char shard prefix for a safe entry key (e.g. `"a3"` from `"a3f9..."`).
/// Ensures disk caches distribute entries evenly across up to 256 shard subdirectories.
pub fn shardPrefix(key: string): string? {
    if (!safeEntryKey(key)) return null;
    if (key.len >= 2) return key[0..2];
    return key[0..1];
}
