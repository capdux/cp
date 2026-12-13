// konst/src/array_fixed_ops.cp — Const fixed-size array operations (N = 2, 4, 8, 16): eq, cmp, map, zip, reverse, fill, from_fn, sum, min, max.
// Ported 1:1 from crates.io/konst@0.4.3 (`src/array.rs`, `src/array/__array_macros_2.rs`).

import { Ordering } from "./ordering.cp";

// --- [2]u8 ---
pub fn arr2EqU8(a: [2]u8, b: [2]u8): bool {
    let i: usize = 0;
    while (i < 2) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr2CmpU8(a: [2]u8, b: [2]u8): Ordering {
    let i: usize = 0;
    while (i < 2) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr2FillU8(val: u8): [2]u8 {
    let out: [2]u8 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = val; i += 1; }
    return out;
}
pub fn arr2FromFnU8(f: fn(usize): u8): [2]u8 {
    let out: [2]u8 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr2MapU8(a: [2]u8, f: fn(u8): u8): [2]u8 {
    let out: [2]u8 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr2ReverseU8(a: [2]u8): [2]u8 {
    let out: [2]u8 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = a[2 - 1 - i]; i += 1; }
    return out;
}
pub fn arr2SumU8(a: [2]u8): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 2) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr2MinU8(a: [2]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr2MaxU8(a: [2]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [4]u8 ---
pub fn arr4EqU8(a: [4]u8, b: [4]u8): bool {
    let i: usize = 0;
    while (i < 4) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr4CmpU8(a: [4]u8, b: [4]u8): Ordering {
    let i: usize = 0;
    while (i < 4) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr4FillU8(val: u8): [4]u8 {
    let out: [4]u8 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = val; i += 1; }
    return out;
}
pub fn arr4FromFnU8(f: fn(usize): u8): [4]u8 {
    let out: [4]u8 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr4MapU8(a: [4]u8, f: fn(u8): u8): [4]u8 {
    let out: [4]u8 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr4ReverseU8(a: [4]u8): [4]u8 {
    let out: [4]u8 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = a[4 - 1 - i]; i += 1; }
    return out;
}
pub fn arr4SumU8(a: [4]u8): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 4) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr4MinU8(a: [4]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr4MaxU8(a: [4]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [8]u8 ---
pub fn arr8EqU8(a: [8]u8, b: [8]u8): bool {
    let i: usize = 0;
    while (i < 8) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr8CmpU8(a: [8]u8, b: [8]u8): Ordering {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr8FillU8(val: u8): [8]u8 {
    let out: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = val; i += 1; }
    return out;
}
pub fn arr8FromFnU8(f: fn(usize): u8): [8]u8 {
    let out: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr8MapU8(a: [8]u8, f: fn(u8): u8): [8]u8 {
    let out: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr8ReverseU8(a: [8]u8): [8]u8 {
    let out: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = a[8 - 1 - i]; i += 1; }
    return out;
}
pub fn arr8SumU8(a: [8]u8): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 8) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr8MinU8(a: [8]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr8MaxU8(a: [8]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [16]u8 ---
pub fn arr16EqU8(a: [16]u8, b: [16]u8): bool {
    let i: usize = 0;
    while (i < 16) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr16CmpU8(a: [16]u8, b: [16]u8): Ordering {
    let i: usize = 0;
    while (i < 16) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr16FillU8(val: u8): [16]u8 {
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = val; i += 1; }
    return out;
}
pub fn arr16FromFnU8(f: fn(usize): u8): [16]u8 {
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr16MapU8(a: [16]u8, f: fn(u8): u8): [16]u8 {
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr16ReverseU8(a: [16]u8): [16]u8 {
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = a[16 - 1 - i]; i += 1; }
    return out;
}
pub fn arr16SumU8(a: [16]u8): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 16) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr16MinU8(a: [16]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr16MaxU8(a: [16]u8): u8 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [2]u16 ---
pub fn arr2EqU16(a: [2]u16, b: [2]u16): bool {
    let i: usize = 0;
    while (i < 2) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr2CmpU16(a: [2]u16, b: [2]u16): Ordering {
    let i: usize = 0;
    while (i < 2) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr2FillU16(val: u16): [2]u16 {
    let out: [2]u16 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = val; i += 1; }
    return out;
}
pub fn arr2FromFnU16(f: fn(usize): u16): [2]u16 {
    let out: [2]u16 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr2MapU16(a: [2]u16, f: fn(u16): u16): [2]u16 {
    let out: [2]u16 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr2ReverseU16(a: [2]u16): [2]u16 {
    let out: [2]u16 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = a[2 - 1 - i]; i += 1; }
    return out;
}
pub fn arr2SumU16(a: [2]u16): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 2) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr2MinU16(a: [2]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr2MaxU16(a: [2]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [4]u16 ---
pub fn arr4EqU16(a: [4]u16, b: [4]u16): bool {
    let i: usize = 0;
    while (i < 4) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr4CmpU16(a: [4]u16, b: [4]u16): Ordering {
    let i: usize = 0;
    while (i < 4) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr4FillU16(val: u16): [4]u16 {
    let out: [4]u16 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = val; i += 1; }
    return out;
}
pub fn arr4FromFnU16(f: fn(usize): u16): [4]u16 {
    let out: [4]u16 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr4MapU16(a: [4]u16, f: fn(u16): u16): [4]u16 {
    let out: [4]u16 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr4ReverseU16(a: [4]u16): [4]u16 {
    let out: [4]u16 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = a[4 - 1 - i]; i += 1; }
    return out;
}
pub fn arr4SumU16(a: [4]u16): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 4) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr4MinU16(a: [4]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr4MaxU16(a: [4]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [8]u16 ---
pub fn arr8EqU16(a: [8]u16, b: [8]u16): bool {
    let i: usize = 0;
    while (i < 8) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr8CmpU16(a: [8]u16, b: [8]u16): Ordering {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr8FillU16(val: u16): [8]u16 {
    let out: [8]u16 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = val; i += 1; }
    return out;
}
pub fn arr8FromFnU16(f: fn(usize): u16): [8]u16 {
    let out: [8]u16 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr8MapU16(a: [8]u16, f: fn(u16): u16): [8]u16 {
    let out: [8]u16 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr8ReverseU16(a: [8]u16): [8]u16 {
    let out: [8]u16 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = a[8 - 1 - i]; i += 1; }
    return out;
}
pub fn arr8SumU16(a: [8]u16): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 8) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr8MinU16(a: [8]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr8MaxU16(a: [8]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [16]u16 ---
pub fn arr16EqU16(a: [16]u16, b: [16]u16): bool {
    let i: usize = 0;
    while (i < 16) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr16CmpU16(a: [16]u16, b: [16]u16): Ordering {
    let i: usize = 0;
    while (i < 16) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr16FillU16(val: u16): [16]u16 {
    let out: [16]u16 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = val; i += 1; }
    return out;
}
pub fn arr16FromFnU16(f: fn(usize): u16): [16]u16 {
    let out: [16]u16 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr16MapU16(a: [16]u16, f: fn(u16): u16): [16]u16 {
    let out: [16]u16 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr16ReverseU16(a: [16]u16): [16]u16 {
    let out: [16]u16 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = a[16 - 1 - i]; i += 1; }
    return out;
}
pub fn arr16SumU16(a: [16]u16): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 16) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr16MinU16(a: [16]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr16MaxU16(a: [16]u16): u16 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [2]u32 ---
pub fn arr2EqU32(a: [2]u32, b: [2]u32): bool {
    let i: usize = 0;
    while (i < 2) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr2CmpU32(a: [2]u32, b: [2]u32): Ordering {
    let i: usize = 0;
    while (i < 2) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr2FillU32(val: u32): [2]u32 {
    let out: [2]u32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = val; i += 1; }
    return out;
}
pub fn arr2FromFnU32(f: fn(usize): u32): [2]u32 {
    let out: [2]u32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr2MapU32(a: [2]u32, f: fn(u32): u32): [2]u32 {
    let out: [2]u32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr2ReverseU32(a: [2]u32): [2]u32 {
    let out: [2]u32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = a[2 - 1 - i]; i += 1; }
    return out;
}
pub fn arr2SumU32(a: [2]u32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 2) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr2MinU32(a: [2]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr2MaxU32(a: [2]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [4]u32 ---
pub fn arr4EqU32(a: [4]u32, b: [4]u32): bool {
    let i: usize = 0;
    while (i < 4) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr4CmpU32(a: [4]u32, b: [4]u32): Ordering {
    let i: usize = 0;
    while (i < 4) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr4FillU32(val: u32): [4]u32 {
    let out: [4]u32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = val; i += 1; }
    return out;
}
pub fn arr4FromFnU32(f: fn(usize): u32): [4]u32 {
    let out: [4]u32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr4MapU32(a: [4]u32, f: fn(u32): u32): [4]u32 {
    let out: [4]u32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr4ReverseU32(a: [4]u32): [4]u32 {
    let out: [4]u32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = a[4 - 1 - i]; i += 1; }
    return out;
}
pub fn arr4SumU32(a: [4]u32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 4) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr4MinU32(a: [4]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr4MaxU32(a: [4]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [8]u32 ---
pub fn arr8EqU32(a: [8]u32, b: [8]u32): bool {
    let i: usize = 0;
    while (i < 8) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr8CmpU32(a: [8]u32, b: [8]u32): Ordering {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr8FillU32(val: u32): [8]u32 {
    let out: [8]u32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = val; i += 1; }
    return out;
}
pub fn arr8FromFnU32(f: fn(usize): u32): [8]u32 {
    let out: [8]u32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr8MapU32(a: [8]u32, f: fn(u32): u32): [8]u32 {
    let out: [8]u32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr8ReverseU32(a: [8]u32): [8]u32 {
    let out: [8]u32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = a[8 - 1 - i]; i += 1; }
    return out;
}
pub fn arr8SumU32(a: [8]u32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 8) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr8MinU32(a: [8]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr8MaxU32(a: [8]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [16]u32 ---
pub fn arr16EqU32(a: [16]u32, b: [16]u32): bool {
    let i: usize = 0;
    while (i < 16) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr16CmpU32(a: [16]u32, b: [16]u32): Ordering {
    let i: usize = 0;
    while (i < 16) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr16FillU32(val: u32): [16]u32 {
    let out: [16]u32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = val; i += 1; }
    return out;
}
pub fn arr16FromFnU32(f: fn(usize): u32): [16]u32 {
    let out: [16]u32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr16MapU32(a: [16]u32, f: fn(u32): u32): [16]u32 {
    let out: [16]u32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr16ReverseU32(a: [16]u32): [16]u32 {
    let out: [16]u32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = a[16 - 1 - i]; i += 1; }
    return out;
}
pub fn arr16SumU32(a: [16]u32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 16) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr16MinU32(a: [16]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr16MaxU32(a: [16]u32): u32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [2]u64 ---
pub fn arr2EqU64(a: [2]u64, b: [2]u64): bool {
    let i: usize = 0;
    while (i < 2) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr2CmpU64(a: [2]u64, b: [2]u64): Ordering {
    let i: usize = 0;
    while (i < 2) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr2FillU64(val: u64): [2]u64 {
    let out: [2]u64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = val; i += 1; }
    return out;
}
pub fn arr2FromFnU64(f: fn(usize): u64): [2]u64 {
    let out: [2]u64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr2MapU64(a: [2]u64, f: fn(u64): u64): [2]u64 {
    let out: [2]u64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr2ReverseU64(a: [2]u64): [2]u64 {
    let out: [2]u64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = a[2 - 1 - i]; i += 1; }
    return out;
}
pub fn arr2SumU64(a: [2]u64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 2) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr2MinU64(a: [2]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr2MaxU64(a: [2]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [4]u64 ---
pub fn arr4EqU64(a: [4]u64, b: [4]u64): bool {
    let i: usize = 0;
    while (i < 4) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr4CmpU64(a: [4]u64, b: [4]u64): Ordering {
    let i: usize = 0;
    while (i < 4) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr4FillU64(val: u64): [4]u64 {
    let out: [4]u64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = val; i += 1; }
    return out;
}
pub fn arr4FromFnU64(f: fn(usize): u64): [4]u64 {
    let out: [4]u64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr4MapU64(a: [4]u64, f: fn(u64): u64): [4]u64 {
    let out: [4]u64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr4ReverseU64(a: [4]u64): [4]u64 {
    let out: [4]u64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = a[4 - 1 - i]; i += 1; }
    return out;
}
pub fn arr4SumU64(a: [4]u64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 4) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr4MinU64(a: [4]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr4MaxU64(a: [4]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [8]u64 ---
pub fn arr8EqU64(a: [8]u64, b: [8]u64): bool {
    let i: usize = 0;
    while (i < 8) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr8CmpU64(a: [8]u64, b: [8]u64): Ordering {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr8FillU64(val: u64): [8]u64 {
    let out: [8]u64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = val; i += 1; }
    return out;
}
pub fn arr8FromFnU64(f: fn(usize): u64): [8]u64 {
    let out: [8]u64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr8MapU64(a: [8]u64, f: fn(u64): u64): [8]u64 {
    let out: [8]u64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr8ReverseU64(a: [8]u64): [8]u64 {
    let out: [8]u64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = a[8 - 1 - i]; i += 1; }
    return out;
}
pub fn arr8SumU64(a: [8]u64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 8) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr8MinU64(a: [8]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr8MaxU64(a: [8]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [16]u64 ---
pub fn arr16EqU64(a: [16]u64, b: [16]u64): bool {
    let i: usize = 0;
    while (i < 16) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr16CmpU64(a: [16]u64, b: [16]u64): Ordering {
    let i: usize = 0;
    while (i < 16) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr16FillU64(val: u64): [16]u64 {
    let out: [16]u64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = val; i += 1; }
    return out;
}
pub fn arr16FromFnU64(f: fn(usize): u64): [16]u64 {
    let out: [16]u64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr16MapU64(a: [16]u64, f: fn(u64): u64): [16]u64 {
    let out: [16]u64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr16ReverseU64(a: [16]u64): [16]u64 {
    let out: [16]u64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = a[16 - 1 - i]; i += 1; }
    return out;
}
pub fn arr16SumU64(a: [16]u64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 16) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr16MinU64(a: [16]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr16MaxU64(a: [16]u64): u64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [2]usize ---
pub fn arr2EqUsize(a: [2]usize, b: [2]usize): bool {
    let i: usize = 0;
    while (i < 2) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr2CmpUsize(a: [2]usize, b: [2]usize): Ordering {
    let i: usize = 0;
    while (i < 2) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr2FillUsize(val: usize): [2]usize {
    let out: [2]usize = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = val; i += 1; }
    return out;
}
pub fn arr2FromFnUsize(f: fn(usize): usize): [2]usize {
    let out: [2]usize = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr2MapUsize(a: [2]usize, f: fn(usize): usize): [2]usize {
    let out: [2]usize = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr2ReverseUsize(a: [2]usize): [2]usize {
    let out: [2]usize = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = a[2 - 1 - i]; i += 1; }
    return out;
}
pub fn arr2SumUsize(a: [2]usize): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 2) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr2MinUsize(a: [2]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr2MaxUsize(a: [2]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [4]usize ---
pub fn arr4EqUsize(a: [4]usize, b: [4]usize): bool {
    let i: usize = 0;
    while (i < 4) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr4CmpUsize(a: [4]usize, b: [4]usize): Ordering {
    let i: usize = 0;
    while (i < 4) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr4FillUsize(val: usize): [4]usize {
    let out: [4]usize = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = val; i += 1; }
    return out;
}
pub fn arr4FromFnUsize(f: fn(usize): usize): [4]usize {
    let out: [4]usize = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr4MapUsize(a: [4]usize, f: fn(usize): usize): [4]usize {
    let out: [4]usize = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr4ReverseUsize(a: [4]usize): [4]usize {
    let out: [4]usize = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = a[4 - 1 - i]; i += 1; }
    return out;
}
pub fn arr4SumUsize(a: [4]usize): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 4) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr4MinUsize(a: [4]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr4MaxUsize(a: [4]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [8]usize ---
pub fn arr8EqUsize(a: [8]usize, b: [8]usize): bool {
    let i: usize = 0;
    while (i < 8) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr8CmpUsize(a: [8]usize, b: [8]usize): Ordering {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr8FillUsize(val: usize): [8]usize {
    let out: [8]usize = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = val; i += 1; }
    return out;
}
pub fn arr8FromFnUsize(f: fn(usize): usize): [8]usize {
    let out: [8]usize = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr8MapUsize(a: [8]usize, f: fn(usize): usize): [8]usize {
    let out: [8]usize = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr8ReverseUsize(a: [8]usize): [8]usize {
    let out: [8]usize = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = a[8 - 1 - i]; i += 1; }
    return out;
}
pub fn arr8SumUsize(a: [8]usize): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 8) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr8MinUsize(a: [8]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr8MaxUsize(a: [8]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [16]usize ---
pub fn arr16EqUsize(a: [16]usize, b: [16]usize): bool {
    let i: usize = 0;
    while (i < 16) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr16CmpUsize(a: [16]usize, b: [16]usize): Ordering {
    let i: usize = 0;
    while (i < 16) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr16FillUsize(val: usize): [16]usize {
    let out: [16]usize = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = val; i += 1; }
    return out;
}
pub fn arr16FromFnUsize(f: fn(usize): usize): [16]usize {
    let out: [16]usize = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr16MapUsize(a: [16]usize, f: fn(usize): usize): [16]usize {
    let out: [16]usize = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr16ReverseUsize(a: [16]usize): [16]usize {
    let out: [16]usize = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = a[16 - 1 - i]; i += 1; }
    return out;
}
pub fn arr16SumUsize(a: [16]usize): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 16) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr16MinUsize(a: [16]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr16MaxUsize(a: [16]usize): usize {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [2]i32 ---
pub fn arr2EqI32(a: [2]i32, b: [2]i32): bool {
    let i: usize = 0;
    while (i < 2) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr2CmpI32(a: [2]i32, b: [2]i32): Ordering {
    let i: usize = 0;
    while (i < 2) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr2FillI32(val: i32): [2]i32 {
    let out: [2]i32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = val; i += 1; }
    return out;
}
pub fn arr2FromFnI32(f: fn(usize): i32): [2]i32 {
    let out: [2]i32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr2MapI32(a: [2]i32, f: fn(i32): i32): [2]i32 {
    let out: [2]i32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr2ReverseI32(a: [2]i32): [2]i32 {
    let out: [2]i32 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = a[2 - 1 - i]; i += 1; }
    return out;
}
pub fn arr2SumI32(a: [2]i32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 2) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr2MinI32(a: [2]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr2MaxI32(a: [2]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [4]i32 ---
pub fn arr4EqI32(a: [4]i32, b: [4]i32): bool {
    let i: usize = 0;
    while (i < 4) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr4CmpI32(a: [4]i32, b: [4]i32): Ordering {
    let i: usize = 0;
    while (i < 4) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr4FillI32(val: i32): [4]i32 {
    let out: [4]i32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = val; i += 1; }
    return out;
}
pub fn arr4FromFnI32(f: fn(usize): i32): [4]i32 {
    let out: [4]i32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr4MapI32(a: [4]i32, f: fn(i32): i32): [4]i32 {
    let out: [4]i32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr4ReverseI32(a: [4]i32): [4]i32 {
    let out: [4]i32 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = a[4 - 1 - i]; i += 1; }
    return out;
}
pub fn arr4SumI32(a: [4]i32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 4) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr4MinI32(a: [4]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr4MaxI32(a: [4]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [8]i32 ---
pub fn arr8EqI32(a: [8]i32, b: [8]i32): bool {
    let i: usize = 0;
    while (i < 8) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr8CmpI32(a: [8]i32, b: [8]i32): Ordering {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr8FillI32(val: i32): [8]i32 {
    let out: [8]i32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = val; i += 1; }
    return out;
}
pub fn arr8FromFnI32(f: fn(usize): i32): [8]i32 {
    let out: [8]i32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr8MapI32(a: [8]i32, f: fn(i32): i32): [8]i32 {
    let out: [8]i32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr8ReverseI32(a: [8]i32): [8]i32 {
    let out: [8]i32 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = a[8 - 1 - i]; i += 1; }
    return out;
}
pub fn arr8SumI32(a: [8]i32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 8) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr8MinI32(a: [8]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr8MaxI32(a: [8]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [16]i32 ---
pub fn arr16EqI32(a: [16]i32, b: [16]i32): bool {
    let i: usize = 0;
    while (i < 16) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr16CmpI32(a: [16]i32, b: [16]i32): Ordering {
    let i: usize = 0;
    while (i < 16) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr16FillI32(val: i32): [16]i32 {
    let out: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = val; i += 1; }
    return out;
}
pub fn arr16FromFnI32(f: fn(usize): i32): [16]i32 {
    let out: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr16MapI32(a: [16]i32, f: fn(i32): i32): [16]i32 {
    let out: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr16ReverseI32(a: [16]i32): [16]i32 {
    let out: [16]i32 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = a[16 - 1 - i]; i += 1; }
    return out;
}
pub fn arr16SumI32(a: [16]i32): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 16) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr16MinI32(a: [16]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr16MaxI32(a: [16]i32): i32 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [2]i64 ---
pub fn arr2EqI64(a: [2]i64, b: [2]i64): bool {
    let i: usize = 0;
    while (i < 2) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr2CmpI64(a: [2]i64, b: [2]i64): Ordering {
    let i: usize = 0;
    while (i < 2) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr2FillI64(val: i64): [2]i64 {
    let out: [2]i64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = val; i += 1; }
    return out;
}
pub fn arr2FromFnI64(f: fn(usize): i64): [2]i64 {
    let out: [2]i64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr2MapI64(a: [2]i64, f: fn(i64): i64): [2]i64 {
    let out: [2]i64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr2ReverseI64(a: [2]i64): [2]i64 {
    let out: [2]i64 = [0; 2];
    let i: usize = 0;
    while (i < 2) { out[i] = a[2 - 1 - i]; i += 1; }
    return out;
}
pub fn arr2SumI64(a: [2]i64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 2) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr2MinI64(a: [2]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr2MaxI64(a: [2]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 2) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [4]i64 ---
pub fn arr4EqI64(a: [4]i64, b: [4]i64): bool {
    let i: usize = 0;
    while (i < 4) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr4CmpI64(a: [4]i64, b: [4]i64): Ordering {
    let i: usize = 0;
    while (i < 4) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr4FillI64(val: i64): [4]i64 {
    let out: [4]i64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = val; i += 1; }
    return out;
}
pub fn arr4FromFnI64(f: fn(usize): i64): [4]i64 {
    let out: [4]i64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr4MapI64(a: [4]i64, f: fn(i64): i64): [4]i64 {
    let out: [4]i64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr4ReverseI64(a: [4]i64): [4]i64 {
    let out: [4]i64 = [0; 4];
    let i: usize = 0;
    while (i < 4) { out[i] = a[4 - 1 - i]; i += 1; }
    return out;
}
pub fn arr4SumI64(a: [4]i64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 4) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr4MinI64(a: [4]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr4MaxI64(a: [4]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 4) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [8]i64 ---
pub fn arr8EqI64(a: [8]i64, b: [8]i64): bool {
    let i: usize = 0;
    while (i < 8) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr8CmpI64(a: [8]i64, b: [8]i64): Ordering {
    let i: usize = 0;
    while (i < 8) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr8FillI64(val: i64): [8]i64 {
    let out: [8]i64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = val; i += 1; }
    return out;
}
pub fn arr8FromFnI64(f: fn(usize): i64): [8]i64 {
    let out: [8]i64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr8MapI64(a: [8]i64, f: fn(i64): i64): [8]i64 {
    let out: [8]i64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr8ReverseI64(a: [8]i64): [8]i64 {
    let out: [8]i64 = [0; 8];
    let i: usize = 0;
    while (i < 8) { out[i] = a[8 - 1 - i]; i += 1; }
    return out;
}
pub fn arr8SumI64(a: [8]i64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 8) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr8MinI64(a: [8]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr8MaxI64(a: [8]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 8) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

// --- [16]i64 ---
pub fn arr16EqI64(a: [16]i64, b: [16]i64): bool {
    let i: usize = 0;
    while (i < 16) { if (a[i] != b[i]) { return false; } i += 1; }
    return true;
}
pub fn arr16CmpI64(a: [16]i64, b: [16]i64): Ordering {
    let i: usize = 0;
    while (i < 16) {
        if (a[i] < b[i]) { return Ordering.Less; }
        if (a[i] > b[i]) { return Ordering.Greater; }
        i += 1;
    }
    return Ordering.Equal;
}
pub fn arr16FillI64(val: i64): [16]i64 {
    let out: [16]i64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = val; i += 1; }
    return out;
}
pub fn arr16FromFnI64(f: fn(usize): i64): [16]i64 {
    let out: [16]i64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(i); i += 1; }
    return out;
}
pub fn arr16MapI64(a: [16]i64, f: fn(i64): i64): [16]i64 {
    let out: [16]i64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = f(a[i]); i += 1; }
    return out;
}
pub fn arr16ReverseI64(a: [16]i64): [16]i64 {
    let out: [16]i64 = [0; 16];
    let i: usize = 0;
    while (i < 16) { out[i] = a[16 - 1 - i]; i += 1; }
    return out;
}
pub fn arr16SumI64(a: [16]i64): i64 {
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < 16) { acc += i64(a[i]); i += 1; }
    return acc;
}
pub fn arr16MinI64(a: [16]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] < m) { m = a[i]; } i += 1; }
    return m;
}
pub fn arr16MaxI64(a: [16]i64): i64 {
    let m = a[0];
    let i: usize = 1;
    while (i < 16) { if (a[i] > m) { m = a[i]; } i += 1; }
    return m;
}

