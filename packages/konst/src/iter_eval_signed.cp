// konst/src/iter_eval_signed.cp — Const iterator evaluation & functional combinators (signed integers).
// Ported 1:1 from crates.io/konst@0.4.3 (`src/iter/iter_eval_macro.rs`, `src/iter/collect_const.rs`, `src/iter/for_each_macro.rs`).

import { CpVec } from "cap:col";

// ==================== I8 (i8) Functional Iterator Evaluators ====================
pub fn iterFoldI8(slice: []const i8, init: i64, f: fn(i64, i8): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldI8(slice: []const i8, init: i64, f: fn(i64, i8): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceI8(slice: []const i8, f: fn(i8, i8): i8): i8? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapI8(slice: []const i8, f: fn(i8): i8): CpVec<i8> {
    let out = CpVec<i8>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterI8(slice: []const i8, pred: fn(i8): bool): CpVec<i8> {
    let out = CpVec<i8>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapI8(slice: []const i8, f: fn(i8): i8?): CpVec<i8> {
    let out = CpVec<i8>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindI8(slice: []const i8, pred: fn(i8): bool): i8? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindI8(slice: []const i8, pred: fn(i8): bool): i8? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionI8(slice: []const i8, pred: fn(i8): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionI8(slice: []const i8, pred: fn(i8): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyI8(slice: []const i8, pred: fn(i8): bool): bool {
    return iterPositionI8(slice, pred) != null;
}
pub fn iterAllI8(slice: []const i8, pred: fn(i8): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfI8(slice: []const i8, pred: fn(i8): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumI8(slice: []const i8): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductI8(slice: []const i8): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileI8(slice: []const i8, pred: fn(i8): bool): CpVec<i8> {
    let out = CpVec<i8>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileI8(slice: []const i8, pred: fn(i8): bool): CpVec<i8> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<i8>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupI8(slice: []const i8): CpVec<i8> {
    let out = CpVec<i8>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumI8(slice: []const i8): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithI8(a: []const i8, b: []const i8, f: fn(i8, i8): i8): CpVec<i8> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<i8>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== I16 (i16) Functional Iterator Evaluators ====================
pub fn iterFoldI16(slice: []const i16, init: i64, f: fn(i64, i16): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldI16(slice: []const i16, init: i64, f: fn(i64, i16): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceI16(slice: []const i16, f: fn(i16, i16): i16): i16? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapI16(slice: []const i16, f: fn(i16): i16): CpVec<i16> {
    let out = CpVec<i16>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterI16(slice: []const i16, pred: fn(i16): bool): CpVec<i16> {
    let out = CpVec<i16>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapI16(slice: []const i16, f: fn(i16): i16?): CpVec<i16> {
    let out = CpVec<i16>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindI16(slice: []const i16, pred: fn(i16): bool): i16? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindI16(slice: []const i16, pred: fn(i16): bool): i16? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionI16(slice: []const i16, pred: fn(i16): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionI16(slice: []const i16, pred: fn(i16): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyI16(slice: []const i16, pred: fn(i16): bool): bool {
    return iterPositionI16(slice, pred) != null;
}
pub fn iterAllI16(slice: []const i16, pred: fn(i16): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfI16(slice: []const i16, pred: fn(i16): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumI16(slice: []const i16): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductI16(slice: []const i16): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileI16(slice: []const i16, pred: fn(i16): bool): CpVec<i16> {
    let out = CpVec<i16>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileI16(slice: []const i16, pred: fn(i16): bool): CpVec<i16> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<i16>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupI16(slice: []const i16): CpVec<i16> {
    let out = CpVec<i16>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumI16(slice: []const i16): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithI16(a: []const i16, b: []const i16, f: fn(i16, i16): i16): CpVec<i16> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<i16>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== I32 (i32) Functional Iterator Evaluators ====================
pub fn iterFoldI32(slice: []const i32, init: i64, f: fn(i64, i32): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldI32(slice: []const i32, init: i64, f: fn(i64, i32): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceI32(slice: []const i32, f: fn(i32, i32): i32): i32? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapI32(slice: []const i32, f: fn(i32): i32): CpVec<i32> {
    let out = CpVec<i32>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterI32(slice: []const i32, pred: fn(i32): bool): CpVec<i32> {
    let out = CpVec<i32>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapI32(slice: []const i32, f: fn(i32): i32?): CpVec<i32> {
    let out = CpVec<i32>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindI32(slice: []const i32, pred: fn(i32): bool): i32? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindI32(slice: []const i32, pred: fn(i32): bool): i32? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionI32(slice: []const i32, pred: fn(i32): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionI32(slice: []const i32, pred: fn(i32): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyI32(slice: []const i32, pred: fn(i32): bool): bool {
    return iterPositionI32(slice, pred) != null;
}
pub fn iterAllI32(slice: []const i32, pred: fn(i32): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfI32(slice: []const i32, pred: fn(i32): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumI32(slice: []const i32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductI32(slice: []const i32): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileI32(slice: []const i32, pred: fn(i32): bool): CpVec<i32> {
    let out = CpVec<i32>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileI32(slice: []const i32, pred: fn(i32): bool): CpVec<i32> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<i32>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupI32(slice: []const i32): CpVec<i32> {
    let out = CpVec<i32>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumI32(slice: []const i32): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithI32(a: []const i32, b: []const i32, f: fn(i32, i32): i32): CpVec<i32> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<i32>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== I64 (i64) Functional Iterator Evaluators ====================
pub fn iterFoldI64(slice: []const i64, init: i64, f: fn(i64, i64): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldI64(slice: []const i64, init: i64, f: fn(i64, i64): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceI64(slice: []const i64, f: fn(i64, i64): i64): i64? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapI64(slice: []const i64, f: fn(i64): i64): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterI64(slice: []const i64, pred: fn(i64): bool): CpVec<i64> {
    let out = CpVec<i64>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapI64(slice: []const i64, f: fn(i64): i64?): CpVec<i64> {
    let out = CpVec<i64>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindI64(slice: []const i64, pred: fn(i64): bool): i64? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindI64(slice: []const i64, pred: fn(i64): bool): i64? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionI64(slice: []const i64, pred: fn(i64): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionI64(slice: []const i64, pred: fn(i64): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyI64(slice: []const i64, pred: fn(i64): bool): bool {
    return iterPositionI64(slice, pred) != null;
}
pub fn iterAllI64(slice: []const i64, pred: fn(i64): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfI64(slice: []const i64, pred: fn(i64): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumI64(slice: []const i64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductI64(slice: []const i64): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileI64(slice: []const i64, pred: fn(i64): bool): CpVec<i64> {
    let out = CpVec<i64>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileI64(slice: []const i64, pred: fn(i64): bool): CpVec<i64> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<i64>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupI64(slice: []const i64): CpVec<i64> {
    let out = CpVec<i64>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumI64(slice: []const i64): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithI64(a: []const i64, b: []const i64, f: fn(i64, i64): i64): CpVec<i64> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<i64>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

// ==================== Isize (isize) Functional Iterator Evaluators ====================
pub fn iterFoldIsize(slice: []const isize, init: i64, f: fn(i64, isize): i64): i64 {
    let acc = init;
    let i: usize = 0;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterRFoldIsize(slice: []const isize, init: i64, f: fn(i64, isize): i64): i64 {
    let acc = init;
    let i = slice.len;
    while (i > 0) { i -= 1; acc = f(acc, slice[i]); }
    return acc;
}
pub fn iterReduceIsize(slice: []const isize, f: fn(isize, isize): isize): isize? {
    if (slice.len == 0) { return null; }
    let acc = slice[0];
    let i: usize = 1;
    while (i < slice.len) { acc = f(acc, slice[i]); i += 1; }
    return acc;
}
pub fn iterMapIsize(slice: []const isize, f: fn(isize): isize): CpVec<isize> {
    let out = CpVec<isize>.withCapacity(slice.len);
    let i: usize = 0;
    while (i < slice.len) { out.push(f(slice[i])); i += 1; }
    return out;
}
pub fn iterFilterIsize(slice: []const isize, pred: fn(isize): bool): CpVec<isize> {
    let out = CpVec<isize>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterFilterMapIsize(slice: []const isize, f: fn(isize): isize?): CpVec<isize> {
    let out = CpVec<isize>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (v := f(slice[i])) { out.push(v); }
        i += 1;
    }
    return out;
}
pub fn iterFindIsize(slice: []const isize, pred: fn(isize): bool): isize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return slice[i]; }
        i += 1;
    }
    return null;
}
pub fn iterRFindIsize(slice: []const isize, pred: fn(isize): bool): isize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return slice[i]; }
    }
    return null;
}
pub fn iterPositionIsize(slice: []const isize, pred: fn(isize): bool): usize? {
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { return i; }
        i += 1;
    }
    return null;
}
pub fn iterRPositionIsize(slice: []const isize, pred: fn(isize): bool): usize? {
    let i = slice.len;
    while (i > 0) {
        i -= 1;
        if (pred(slice[i])) { return i; }
    }
    return null;
}
pub fn iterAnyIsize(slice: []const isize, pred: fn(isize): bool): bool {
    return iterPositionIsize(slice, pred) != null;
}
pub fn iterAllIsize(slice: []const isize, pred: fn(isize): bool): bool {
    let i: usize = 0;
    while (i < slice.len) {
        if (!pred(slice[i])) { return false; }
        i += 1;
    }
    return true;
}
pub fn iterCountIfIsize(slice: []const isize, pred: fn(isize): bool): usize {
    let c: usize = 0;
    let i: usize = 0;
    while (i < slice.len) {
        if (pred(slice[i])) { c += 1; }
        i += 1;
    }
    return c;
}
pub fn iterSumIsize(slice: []const isize): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterProductIsize(slice: []const isize): i64 {
    let acc: i64 = 1;
    let i: usize = 0;
    while (i < slice.len) { acc *= i64(slice[i]); i += 1; }
    return acc;
}
pub fn iterTakeWhileIsize(slice: []const isize, pred: fn(isize): bool): CpVec<isize> {
    let out = CpVec<isize>.new();
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterSkipWhileIsize(slice: []const isize, pred: fn(isize): bool): CpVec<isize> {
    let i: usize = 0;
    while (i < slice.len && pred(slice[i])) { i += 1; }
    let out = CpVec<isize>.withCapacity(slice.len - i);
    while (i < slice.len) { out.push(slice[i]); i += 1; }
    return out;
}
pub fn iterDedupIsize(slice: []const isize): CpVec<isize> {
    let out = CpVec<isize>.new();
    let i: usize = 0;
    while (i < slice.len) {
        if (i == 0 || slice[i] != slice[i - 1]) { out.push(slice[i]); }
        i += 1;
    }
    return out;
}
pub fn iterScanSumIsize(slice: []const isize): CpVec<i64> {
    let out = CpVec<i64>.withCapacity(slice.len);
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < slice.len) { acc += i64(slice[i]); out.push(acc); i += 1; }
    return out;
}
pub fn iterZipWithIsize(a: []const isize, b: []const isize, f: fn(isize, isize): isize): CpVec<isize> {
    const lim = if (a.len < b.len) a.len else b.len;
    let out = CpVec<isize>.withCapacity(lim);
    let i: usize = 0;
    while (i < lim) { out.push(f(a[i], b[i])); i += 1; }
    return out;
}

