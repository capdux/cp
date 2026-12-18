// Origin: Losslessly ported from `lib/agent/sandbox.cp` into `@agent/skillSandbox`
// Subprocess environment variable sensitive-key detection and allowlist filtering.

fn strEquals(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

fn toUpperAscii(b: u8): u8 {
    if (b >= 'a' && b <= 'z') {
        return b - 32;
    }
    return b;
}

fn endsWithIgnoreCase(s: string, suffix_upper: string): bool {
    if (s.len < suffix_upper.len) {
        return false;
    }
    const off = s.len - suffix_upper.len;
    let i: usize = 0;
    while (i < suffix_upper.len) : (i += 1) {
        if (toUpperAscii(s[off + i]) != suffix_upper[i]) {
            return false;
        }
    }
    return true;
}

fn equalsIgnoreCase(s: string, upper_lit: string): bool {
    if (s.len != upper_lit.len) {
        return false;
    }
    let i: usize = 0;
    while (i < upper_lit.len) : (i += 1) {
        if (toUpperAscii(s[i]) != upper_lit[i]) {
            return false;
        }
    }
    return true;
}

fn containsIgnoreCase(s: string, needle_upper: string): bool {
    if (needle_upper.len == 0 || s.len < needle_upper.len) {
        return false;
    }
    const limit = s.len - needle_upper.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let ok: bool = true;
        let j: usize = 0;
        while (j < needle_upper.len) : (j += 1) {
            if (toUpperAscii(s[i + j]) != needle_upper[j]) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

/// Returns `true` if `key` matches common sensitive credential/secret environment variable
/// naming patterns (case-insensitive suffixes like `_KEY`, `_SECRET`, `_TOKEN`, `_PASSWORD`,
/// `_PASSWD`, `_CREDENTIAL`, `_AUTH`, or exact/embedded secret identifiers).
pub fn isSensitiveEnvKey(key: string): bool {
    if (key.len == 0) {
        return false;
    }
    if (equalsIgnoreCase(key, "SECRET") ||
        equalsIgnoreCase(key, "TOKEN") ||
        equalsIgnoreCase(key, "PASSWORD") ||
        equalsIgnoreCase(key, "PASSWD") ||
        equalsIgnoreCase(key, "APIKEY")) {
        return true;
    }
    if (endsWithIgnoreCase(key, "_KEY") ||
        endsWithIgnoreCase(key, "_SECRET") ||
        endsWithIgnoreCase(key, "_TOKEN") ||
        endsWithIgnoreCase(key, "_PASSWORD") ||
        endsWithIgnoreCase(key, "_PASSWD") ||
        endsWithIgnoreCase(key, "_AUTH") ||
        endsWithIgnoreCase(key, "_CREDENTIAL") ||
        endsWithIgnoreCase(key, "_CREDENTIALS")) {
        return true;
    }
    if (containsIgnoreCase(key, "SECRET") ||
        containsIgnoreCase(key, "PASSWORD") ||
        containsIgnoreCase(key, "API_KEY") ||
        containsIgnoreCase(key, "ACCESS_KEY") ||
        containsIgnoreCase(key, "PRIVATE_KEY") ||
        containsIgnoreCase(key, "AUTH_TOKEN")) {
        return true;
    }
    return false;
}

/// Filters environment variable `keys`, writing the indices of permitted entries into `out_indices`.
/// When `strip_sensitive` is `true`, keys matching `isSensitiveEnvKey` are always excluded.
/// When `allow_list` is non-empty, only keys present in `allow_list` are retained.
/// Returns the number of indices written into `out_indices`.
pub fn filterEnvIndices(
    keys: []const string,
    allow_list: []const string,
    strip_sensitive: bool,
    out_indices: *[]usize,
): usize {
    let out_count: usize = 0;
    let i: usize = 0;
    while (i < keys.len && out_count < out_indices.len) : (i += 1) {
        const k = keys[i];
        if (k.len == 0) {
            continue;
        }
        if (strip_sensitive && isSensitiveEnvKey(k)) {
            continue;
        }
        if (allow_list.len > 0) {
            let allowed: bool = false;
            let j: usize = 0;
            while (j < allow_list.len) : (j += 1) {
                if (strEquals(k, allow_list[j])) {
                    allowed = true;
                    break;
                }
            }
            if (!allowed) {
                continue;
            }
        }
        out_indices[out_count] = i;
        out_count += 1;
    }
    return out_count;
}
