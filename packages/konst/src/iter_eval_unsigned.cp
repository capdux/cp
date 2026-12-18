// konst/src/iter_eval_unsigned.cp — Const iterator evaluation & functional combinators (unsigned integers).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/iter/iter_eval_macro.rs`, `src/iter/collect_const.rs`, `src/iter/for_each_macro.rs`).

import { CpVec } from "cap:col";

// ==================== U8 (u8) Functional Iterator Evaluators ====================
pub fn iterFoldU8(slice: []const u8, init: i64, f: fn(i64, u8): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldU8(slice: []const u8, init: i64, f: fn(i64, u8): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceU8(slice: []const u8, f: fn(u8, u8): u8): u8? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapU8(slice: []const u8, f: fn(u8): u8): CpVec<u8> {
    let out = CpVec<u8>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterU8(slice: []const u8, pred: fn(u8): bool): CpVec<u8> {
    let out = CpVec<u8>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapU8(slice: []const u8, f: fn(u8): u8?): CpVec<u8> {
    let out = CpVec<u8>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindU8(slice: []const u8, pred: fn(u8): bool): u8? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindU8(slice: []const u8, pred: fn(u8): bool): u8? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionU8(slice: []const u8, pred: fn(u8): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionU8(slice: []const u8, pred: fn(u8): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyU8(slice: []const u8, pred: fn(u8): bool): bool {
    return iterPositionU8(slice, pred) != null;
}
pub fn iterAllU8(slice: []const u8, pred: fn(u8): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfU8(slice: []const u8, pred: fn(u8): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumU8(slice: []const u8): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductU8(slice: []const u8): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileU8(slice: []const u8, pred: fn(u8): bool): CpVec<u8> {
    let out = CpVec<u8>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileU8(slice: []const u8, pred: fn(u8): bool): CpVec<u8> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<u8>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupU8(slice: []const u8): CpVec<u8> {
    let out = CpVec<u8>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumU8(slice: []const u8): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithU8(a: []const u8, b: []const u8, f: fn(u8, u8): u8): CpVec<u8> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<u8>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== U16 (u16) Functional Iterator Evaluators ====================
pub fn iterFoldU16(slice: []const u16, init: i64, f: fn(i64, u16): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldU16(slice: []const u16, init: i64, f: fn(i64, u16): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceU16(slice: []const u16, f: fn(u16, u16): u16): u16? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapU16(slice: []const u16, f: fn(u16): u16): CpVec<u16> {
    let out = CpVec<u16>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterU16(slice: []const u16, pred: fn(u16): bool): CpVec<u16> {
    let out = CpVec<u16>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapU16(slice: []const u16, f: fn(u16): u16?): CpVec<u16> {
    let out = CpVec<u16>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindU16(slice: []const u16, pred: fn(u16): bool): u16? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindU16(slice: []const u16, pred: fn(u16): bool): u16? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionU16(slice: []const u16, pred: fn(u16): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionU16(slice: []const u16, pred: fn(u16): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyU16(slice: []const u16, pred: fn(u16): bool): bool {
    return iterPositionU16(slice, pred) != null;
}
pub fn iterAllU16(slice: []const u16, pred: fn(u16): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfU16(slice: []const u16, pred: fn(u16): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumU16(slice: []const u16): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductU16(slice: []const u16): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileU16(slice: []const u16, pred: fn(u16): bool): CpVec<u16> {
    let out = CpVec<u16>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileU16(slice: []const u16, pred: fn(u16): bool): CpVec<u16> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<u16>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupU16(slice: []const u16): CpVec<u16> {
    let out = CpVec<u16>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumU16(slice: []const u16): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithU16(a: []const u16, b: []const u16, f: fn(u16, u16): u16): CpVec<u16> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<u16>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== U32 (u32) Functional Iterator Evaluators ====================
pub fn iterFoldU32(slice: []const u32, init: i64, f: fn(i64, u32): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldU32(slice: []const u32, init: i64, f: fn(i64, u32): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceU32(slice: []const u32, f: fn(u32, u32): u32): u32? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapU32(slice: []const u32, f: fn(u32): u32): CpVec<u32> {
    let out = CpVec<u32>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterU32(slice: []const u32, pred: fn(u32): bool): CpVec<u32> {
    let out = CpVec<u32>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapU32(slice: []const u32, f: fn(u32): u32?): CpVec<u32> {
    let out = CpVec<u32>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindU32(slice: []const u32, pred: fn(u32): bool): u32? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindU32(slice: []const u32, pred: fn(u32): bool): u32? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionU32(slice: []const u32, pred: fn(u32): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionU32(slice: []const u32, pred: fn(u32): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyU32(slice: []const u32, pred: fn(u32): bool): bool {
    return iterPositionU32(slice, pred) != null;
}
pub fn iterAllU32(slice: []const u32, pred: fn(u32): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfU32(slice: []const u32, pred: fn(u32): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumU32(slice: []const u32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductU32(slice: []const u32): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileU32(slice: []const u32, pred: fn(u32): bool): CpVec<u32> {
    let out = CpVec<u32>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileU32(slice: []const u32, pred: fn(u32): bool): CpVec<u32> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<u32>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupU32(slice: []const u32): CpVec<u32> {
    let out = CpVec<u32>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumU32(slice: []const u32): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithU32(a: []const u32, b: []const u32, f: fn(u32, u32): u32): CpVec<u32> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<u32>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== U64 (u64) Functional Iterator Evaluators ====================
pub fn iterFoldU64(slice: []const u64, init: i64, f: fn(i64, u64): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldU64(slice: []const u64, init: i64, f: fn(i64, u64): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceU64(slice: []const u64, f: fn(u64, u64): u64): u64? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapU64(slice: []const u64, f: fn(u64): u64): CpVec<u64> {
    let out = CpVec<u64>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterU64(slice: []const u64, pred: fn(u64): bool): CpVec<u64> {
    let out = CpVec<u64>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapU64(slice: []const u64, f: fn(u64): u64?): CpVec<u64> {
    let out = CpVec<u64>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindU64(slice: []const u64, pred: fn(u64): bool): u64? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindU64(slice: []const u64, pred: fn(u64): bool): u64? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionU64(slice: []const u64, pred: fn(u64): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionU64(slice: []const u64, pred: fn(u64): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyU64(slice: []const u64, pred: fn(u64): bool): bool {
    return iterPositionU64(slice, pred) != null;
}
pub fn iterAllU64(slice: []const u64, pred: fn(u64): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfU64(slice: []const u64, pred: fn(u64): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumU64(slice: []const u64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductU64(slice: []const u64): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileU64(slice: []const u64, pred: fn(u64): bool): CpVec<u64> {
    let out = CpVec<u64>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileU64(slice: []const u64, pred: fn(u64): bool): CpVec<u64> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<u64>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupU64(slice: []const u64): CpVec<u64> {
    let out = CpVec<u64>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumU64(slice: []const u64): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithU64(a: []const u64, b: []const u64, f: fn(u64, u64): u64): CpVec<u64> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<u64>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== Usize (usize) Functional Iterator Evaluators ====================
pub fn iterFoldUsize(slice: []const usize, init: i64, f: fn(i64, usize): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldUsize(slice: []const usize, init: i64, f: fn(i64, usize): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceUsize(slice: []const usize, f: fn(usize, usize): usize): usize? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapUsize(slice: []const usize, f: fn(usize): usize): CpVec<usize> {
    let out = CpVec<usize>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterUsize(slice: []const usize, pred: fn(usize): bool): CpVec<usize> {
    let out = CpVec<usize>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapUsize(slice: []const usize, f: fn(usize): usize?): CpVec<usize> {
    let out = CpVec<usize>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindUsize(slice: []const usize, pred: fn(usize): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindUsize(slice: []const usize, pred: fn(usize): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionUsize(slice: []const usize, pred: fn(usize): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionUsize(slice: []const usize, pred: fn(usize): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyUsize(slice: []const usize, pred: fn(usize): bool): bool {
    return iterPositionUsize(slice, pred) != null;
}
pub fn iterAllUsize(slice: []const usize, pred: fn(usize): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfUsize(slice: []const usize, pred: fn(usize): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumUsize(slice: []const usize): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductUsize(slice: []const usize): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileUsize(slice: []const usize, pred: fn(usize): bool): CpVec<usize> {
    let out = CpVec<usize>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileUsize(slice: []const usize, pred: fn(usize): bool): CpVec<usize> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<usize>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupUsize(slice: []const usize): CpVec<usize> {
    let out = CpVec<usize>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumUsize(slice: []const usize): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithUsize(a: []const usize, b: []const usize, f: fn(usize, usize): usize): CpVec<usize> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<usize>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

