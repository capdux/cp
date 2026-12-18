// konst/src/slice_numeric.cp — Const slice operations for numeric types (eq, cmp, sort check, binary search, split, strip, sum, min/max).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/slice/*`).

import { CpVec } from "cap:col";
import { Ordering } from "./ordering.cp";

// --- []const u8 const slice methods ---
pub fn sliceEqU8(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpU8(a: []const u8, b: []const u8): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetU8(s: []const u8, idx: usize): u8? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstU8(s: []const u8): u8? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastU8(s: []const u8): u8? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromU8(s: []const u8, start: usize): []const u8 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToU8(s: []const u8, end: usize): []const u8 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtU8(s: []const u8, mid: usize): [[]const u8, []const u8] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithU8(s: []const u8, prefix: []const u8): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqU8(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithU8(s: []const u8, suffix: []const u8): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqU8(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixU8(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (!sliceStartsWithU8(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixU8(s: []const u8, suffix: []const u8): ([]const u8)? {
    if (!sliceEndsWithU8(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindU8(s: []const u8, target: u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindU8(s: []const u8, target: u8): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsU8(s: []const u8, target: u8): bool {
    return sliceFindU8(s, target) != null;
}
pub fn sliceIsSortedU8(s: []const u8): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchU8(s: []const u8, target: u8): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinU8(s: []const u8): u8? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxU8(s: []const u8): u8? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyU8(s: []const u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const u16 const slice methods ---
pub fn sliceEqU16(a: []const u16, b: []const u16): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpU16(a: []const u16, b: []const u16): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetU16(s: []const u16, idx: usize): u16? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstU16(s: []const u16): u16? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastU16(s: []const u16): u16? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromU16(s: []const u16, start: usize): []const u16 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToU16(s: []const u16, end: usize): []const u16 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtU16(s: []const u16, mid: usize): [[]const u16, []const u16] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithU16(s: []const u16, prefix: []const u16): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqU16(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithU16(s: []const u16, suffix: []const u16): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqU16(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixU16(s: []const u16, prefix: []const u16): ([]const u16)? {
    if (!sliceStartsWithU16(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixU16(s: []const u16, suffix: []const u16): ([]const u16)? {
    if (!sliceEndsWithU16(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindU16(s: []const u16, target: u16): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindU16(s: []const u16, target: u16): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsU16(s: []const u16, target: u16): bool {
    return sliceFindU16(s, target) != null;
}
pub fn sliceIsSortedU16(s: []const u16): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchU16(s: []const u16, target: u16): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinU16(s: []const u16): u16? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxU16(s: []const u16): u16? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyU16(s: []const u16): CpVec<u16> {
    let out = CpVec<u16>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const u32 const slice methods ---
pub fn sliceEqU32(a: []const u32, b: []const u32): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpU32(a: []const u32, b: []const u32): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetU32(s: []const u32, idx: usize): u32? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstU32(s: []const u32): u32? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastU32(s: []const u32): u32? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromU32(s: []const u32, start: usize): []const u32 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToU32(s: []const u32, end: usize): []const u32 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtU32(s: []const u32, mid: usize): [[]const u32, []const u32] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithU32(s: []const u32, prefix: []const u32): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqU32(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithU32(s: []const u32, suffix: []const u32): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqU32(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixU32(s: []const u32, prefix: []const u32): ([]const u32)? {
    if (!sliceStartsWithU32(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixU32(s: []const u32, suffix: []const u32): ([]const u32)? {
    if (!sliceEndsWithU32(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindU32(s: []const u32, target: u32): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindU32(s: []const u32, target: u32): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsU32(s: []const u32, target: u32): bool {
    return sliceFindU32(s, target) != null;
}
pub fn sliceIsSortedU32(s: []const u32): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchU32(s: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinU32(s: []const u32): u32? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxU32(s: []const u32): u32? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyU32(s: []const u32): CpVec<u32> {
    let out = CpVec<u32>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const u64 const slice methods ---
pub fn sliceEqU64(a: []const u64, b: []const u64): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpU64(a: []const u64, b: []const u64): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetU64(s: []const u64, idx: usize): u64? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstU64(s: []const u64): u64? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastU64(s: []const u64): u64? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromU64(s: []const u64, start: usize): []const u64 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToU64(s: []const u64, end: usize): []const u64 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtU64(s: []const u64, mid: usize): [[]const u64, []const u64] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithU64(s: []const u64, prefix: []const u64): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqU64(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithU64(s: []const u64, suffix: []const u64): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqU64(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixU64(s: []const u64, prefix: []const u64): ([]const u64)? {
    if (!sliceStartsWithU64(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixU64(s: []const u64, suffix: []const u64): ([]const u64)? {
    if (!sliceEndsWithU64(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindU64(s: []const u64, target: u64): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindU64(s: []const u64, target: u64): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsU64(s: []const u64, target: u64): bool {
    return sliceFindU64(s, target) != null;
}
pub fn sliceIsSortedU64(s: []const u64): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchU64(s: []const u64, target: u64): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinU64(s: []const u64): u64? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxU64(s: []const u64): u64? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyU64(s: []const u64): CpVec<u64> {
    let out = CpVec<u64>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const usize const slice methods ---
pub fn sliceEqUsize(a: []const usize, b: []const usize): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpUsize(a: []const usize, b: []const usize): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetUsize(s: []const usize, idx: usize): usize? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstUsize(s: []const usize): usize? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastUsize(s: []const usize): usize? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromUsize(s: []const usize, start: usize): []const usize {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToUsize(s: []const usize, end: usize): []const usize {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtUsize(s: []const usize, mid: usize): [[]const usize, []const usize] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithUsize(s: []const usize, prefix: []const usize): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqUsize(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithUsize(s: []const usize, suffix: []const usize): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqUsize(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixUsize(s: []const usize, prefix: []const usize): ([]const usize)? {
    if (!sliceStartsWithUsize(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixUsize(s: []const usize, suffix: []const usize): ([]const usize)? {
    if (!sliceEndsWithUsize(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindUsize(s: []const usize, target: usize): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindUsize(s: []const usize, target: usize): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsUsize(s: []const usize, target: usize): bool {
    return sliceFindUsize(s, target) != null;
}
pub fn sliceIsSortedUsize(s: []const usize): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchUsize(s: []const usize, target: usize): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinUsize(s: []const usize): usize? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxUsize(s: []const usize): usize? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyUsize(s: []const usize): CpVec<usize> {
    let out = CpVec<usize>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const i8 const slice methods ---
pub fn sliceEqI8(a: []const i8, b: []const i8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpI8(a: []const i8, b: []const i8): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetI8(s: []const i8, idx: usize): i8? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstI8(s: []const i8): i8? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastI8(s: []const i8): i8? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromI8(s: []const i8, start: usize): []const i8 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToI8(s: []const i8, end: usize): []const i8 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtI8(s: []const i8, mid: usize): [[]const i8, []const i8] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithI8(s: []const i8, prefix: []const i8): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqI8(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithI8(s: []const i8, suffix: []const i8): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqI8(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixI8(s: []const i8, prefix: []const i8): ([]const i8)? {
    if (!sliceStartsWithI8(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixI8(s: []const i8, suffix: []const i8): ([]const i8)? {
    if (!sliceEndsWithI8(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindI8(s: []const i8, target: i8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindI8(s: []const i8, target: i8): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsI8(s: []const i8, target: i8): bool {
    return sliceFindI8(s, target) != null;
}
pub fn sliceIsSortedI8(s: []const i8): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchI8(s: []const i8, target: i8): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinI8(s: []const i8): i8? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxI8(s: []const i8): i8? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyI8(s: []const i8): CpVec<i8> {
    let out = CpVec<i8>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const i16 const slice methods ---
pub fn sliceEqI16(a: []const i16, b: []const i16): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpI16(a: []const i16, b: []const i16): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetI16(s: []const i16, idx: usize): i16? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstI16(s: []const i16): i16? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastI16(s: []const i16): i16? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromI16(s: []const i16, start: usize): []const i16 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToI16(s: []const i16, end: usize): []const i16 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtI16(s: []const i16, mid: usize): [[]const i16, []const i16] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithI16(s: []const i16, prefix: []const i16): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqI16(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithI16(s: []const i16, suffix: []const i16): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqI16(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixI16(s: []const i16, prefix: []const i16): ([]const i16)? {
    if (!sliceStartsWithI16(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixI16(s: []const i16, suffix: []const i16): ([]const i16)? {
    if (!sliceEndsWithI16(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindI16(s: []const i16, target: i16): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindI16(s: []const i16, target: i16): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsI16(s: []const i16, target: i16): bool {
    return sliceFindI16(s, target) != null;
}
pub fn sliceIsSortedI16(s: []const i16): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchI16(s: []const i16, target: i16): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinI16(s: []const i16): i16? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxI16(s: []const i16): i16? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyI16(s: []const i16): CpVec<i16> {
    let out = CpVec<i16>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const i32 const slice methods ---
pub fn sliceEqI32(a: []const i32, b: []const i32): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpI32(a: []const i32, b: []const i32): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetI32(s: []const i32, idx: usize): i32? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstI32(s: []const i32): i32? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastI32(s: []const i32): i32? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromI32(s: []const i32, start: usize): []const i32 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToI32(s: []const i32, end: usize): []const i32 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtI32(s: []const i32, mid: usize): [[]const i32, []const i32] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithI32(s: []const i32, prefix: []const i32): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqI32(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithI32(s: []const i32, suffix: []const i32): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqI32(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixI32(s: []const i32, prefix: []const i32): ([]const i32)? {
    if (!sliceStartsWithI32(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixI32(s: []const i32, suffix: []const i32): ([]const i32)? {
    if (!sliceEndsWithI32(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindI32(s: []const i32, target: i32): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindI32(s: []const i32, target: i32): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsI32(s: []const i32, target: i32): bool {
    return sliceFindI32(s, target) != null;
}
pub fn sliceIsSortedI32(s: []const i32): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchI32(s: []const i32, target: i32): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinI32(s: []const i32): i32? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxI32(s: []const i32): i32? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyI32(s: []const i32): CpVec<i32> {
    let out = CpVec<i32>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const i64 const slice methods ---
pub fn sliceEqI64(a: []const i64, b: []const i64): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpI64(a: []const i64, b: []const i64): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetI64(s: []const i64, idx: usize): i64? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstI64(s: []const i64): i64? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastI64(s: []const i64): i64? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromI64(s: []const i64, start: usize): []const i64 {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToI64(s: []const i64, end: usize): []const i64 {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtI64(s: []const i64, mid: usize): [[]const i64, []const i64] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithI64(s: []const i64, prefix: []const i64): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqI64(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithI64(s: []const i64, suffix: []const i64): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqI64(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixI64(s: []const i64, prefix: []const i64): ([]const i64)? {
    if (!sliceStartsWithI64(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixI64(s: []const i64, suffix: []const i64): ([]const i64)? {
    if (!sliceEndsWithI64(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindI64(s: []const i64, target: i64): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindI64(s: []const i64, target: i64): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsI64(s: []const i64, target: i64): bool {
    return sliceFindI64(s, target) != null;
}
pub fn sliceIsSortedI64(s: []const i64): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchI64(s: []const i64, target: i64): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinI64(s: []const i64): i64? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxI64(s: []const i64): i64? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyI64(s: []const i64): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

// --- []const isize const slice methods ---
pub fn sliceEqIsize(a: []const isize, b: []const isize): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceCmpIsize(a: []const isize, b: []const isize): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}
pub fn sliceGetIsize(s: []const isize, idx: usize): isize? {
    if (idx >= s.len) { return null; }
    return s[idx];
}
pub fn sliceFirstIsize(s: []const isize): isize? {
    if (s.len == 0) { return null; }
    return s[0];
}
pub fn sliceLastIsize(s: []const isize): isize? {
    if (s.len == 0) { return null; }
    return s[s.len - 1];
}
pub fn sliceGetFromIsize(s: []const isize, start: usize): []const isize {
    if (start >= s.len) { return s[s.len .. s.len]; }
    return s[start .. s.len];
}
pub fn sliceGetUpToIsize(s: []const isize, end: usize): []const isize {
    if (end >= s.len) { return s; }
    return s[0 .. end];
}
pub fn sliceSplitAtIsize(s: []const isize, mid: usize): [[]const isize, []const isize] {
    const m = if (mid > s.len) s.len else mid;
    return [s[0 .. m], s[m .. s.len]];
}
pub fn sliceStartsWithIsize(s: []const isize, prefix: []const isize): bool {
    if (prefix.len > s.len) { return false; }
    return sliceEqIsize(s[0 .. prefix.len], prefix);
}
pub fn sliceEndsWithIsize(s: []const isize, suffix: []const isize): bool {
    if (suffix.len > s.len) { return false; }
    return sliceEqIsize(s[s.len - suffix.len .. s.len], suffix);
}
pub fn sliceStripPrefixIsize(s: []const isize, prefix: []const isize): ([]const isize)? {
    if (!sliceStartsWithIsize(s, prefix)) { return null; }
    return s[prefix.len .. s.len];
}
pub fn sliceStripSuffixIsize(s: []const isize, suffix: []const isize): ([]const isize)? {
    if (!sliceEndsWithIsize(s, suffix)) { return null; }
    return s[0 .. s.len - suffix.len];
}
pub fn sliceFindIsize(s: []const isize, target: isize): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) { return i; }
        i += 1;
    }
    return null;
}
pub fn sliceRFindIsize(s: []const isize, target: isize): usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == target) { return i; }
    }
    return null;
}
pub fn sliceContainsIsize(s: []const isize, target: isize): bool {
    return sliceFindIsize(s, target) != null;
}
pub fn sliceIsSortedIsize(s: []const isize): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (s[i] < s[i - 1]) { return false; }
        i += 1;
    }
    return true;
}
pub fn sliceBinarySearchIsize(s: []const isize, target: isize): usize? {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (s[mid] == target) { return mid; }
        if (s[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
pub fn sliceMinIsize(s: []const isize): isize? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] < m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceMaxIsize(s: []const isize): isize? {
    if (s.len == 0) { return null; }
    let m = s[0];
    let i: usize = 1;
    while (i < s.len) { if (s[i] > m) { m = s[i]; } i += 1; }
    return m;
}
pub fn sliceReverseCopyIsize(s: []const isize): CpVec<isize> {
    let out = CpVec<isize>.withCapacity(s.len);
    let i = s.len;
    while (i > 0) { i -= 1; out.push(s[i]); }
    return out;
}

