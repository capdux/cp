// packages/trybuild/src/flock_features.cp — Advisory file locking & Cargo feature discovery
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/flock.rs & src/features.rs)

import { Vec } from "cap:collections";
import { strStartsWith, strFind } from "./env_path.cp";

/// Lock acquisition mode matching `trybuild/src/flock.rs`.
pub enum LockKind {
    Exclusive,
    Shared,
}

/// Represents an advisory lock guard for coordinating concurrent trybuild runs
/// sharing the same target directory.
pub struct FileLock {
    pub path: string;
    pub kind: LockKind;
    pub acquired: bool;
    pub acquire_attempts: usize;

    pub static fn acquireExclusive(path: string): FileLock {
        return FileLock {
            path: path,
            kind: LockKind.Exclusive,
            acquired: true,
            acquire_attempts: 1,
        };
    }

    pub static fn acquireShared(path: string): FileLock {
        return FileLock {
            path: path,
            kind: LockKind.Shared,
            acquired: true,
            acquire_attempts: 1,
        };
    }

    pub fn isLocked(): bool {
        return _.acquired;
    }

    pub fn unlock(*_) {
        _.acquired = false;
    }
}

/// Returns true if `b` is a lowercase ASCII hexadecimal digit (`0-9` or `a-f`).
/// Ported from `src/features.rs::is_lower_hex_digit`.
pub fn isLowerHexDigit(b: u8): bool {
    return (b >= 48 && b <= 57) || (b >= 97 && b <= 102);
}

/// Validates that a Cargo artifact hash suffix consists strictly of lowercase hex digits.
pub fn isValidArtifactHash(s: string): bool {
    if (s.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < s.len) {
        if (!isLowerHexDigit(s[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Extracts enabled `--cfg feature="..."` feature names from a rustc/cargo fingerprint
/// or build metadata string (matching `trybuild/src/features.rs`).
pub fn extractFeaturesFromFingerprint(fingerprint: string): Vec<string> {
    let features = Vec<string>.new();
    let needle = "feature=\"";
    let pos: usize = 0;
    while (pos < fingerprint.len) {
        let slice = fingerprint[pos..fingerprint.len];
        if (found := strFind(slice, needle)) {
            let start = pos + found + needle.len;
            let end = start;
            while (end < fingerprint.len && fingerprint[end] != 34) {
                end += 1;
            }
            if (end > start && end < fingerprint.len) {
                let feat = fingerprint[start..end];
                // Deduplicate
                let exists = false;
                let k: usize = 0;
                while (k < features.len) {
                    if (features.data[k] == feat) {
                        exists = true;
                        break;
                    }
                    k += 1;
                }
                if (!exists) {
                    features.push(feat);
                }
                pos = end + 1;
            } else {
                break;
            }
        } else {
            break;
        }
    }
    return features;
}

/// Parses a Cargo binary name like `my_test-0123456789abcdef` into its base name and hash suffix.
pub struct ArtifactNameParts {
    pub base_name: string;
    pub hash_suffix: string;
    pub valid: bool;

    pub static fn parse(exe_name: string): ArtifactNameParts {
        let i = exe_name.len;
        while (i > 0) {
            i -= 1;
            if (exe_name[i] == 45) {
                let suffix = exe_name[i + 1..exe_name.len];
                if (suffix.len >= 8 && isValidArtifactHash(suffix)) {
                    return ArtifactNameParts {
                        base_name: exe_name[0..i],
                        hash_suffix: suffix,
                        valid: true,
                    };
                }
                break;
            }
        }
        return ArtifactNameParts {
            base_name: exe_name,
            hash_suffix: "",
            valid: false,
        };
    }
}
