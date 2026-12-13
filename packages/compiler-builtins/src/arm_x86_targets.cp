// packages/compiler-builtins/src/arm_x86_targets.cp — ARM AEABI, AArch64 LSE Atomics, x86 Complex & Probestack

const std = @import("std");
import { udivmoddi4, divmoddi4, DivRemU64, DivRemI64 } from "./int_ops.cp";
import { cbMemcpy, cbMemmove, cbMemset } from "./mem_ops.cp";

pub struct ComplexF32 {
    pub re: f32;
    pub im: f32;

    pub static fn init(re: f32, im: f32): ComplexF32 { return ComplexF32 { re: re, im: im }; }
}

pub struct ComplexF64 {
    pub re: f64;
    pub im: f64;

    pub static fn init(re: f64, im: f64): ComplexF64 { return ComplexF64 { re: re, im: im }; }
}

// __mulsc3 / __muldc3 / __divsc3 / __divdc3 (C99 Annex G complex arithmetic)
pub fn mulsc3(a: f32, b: f32, c: f32, d: f32): ComplexF32 {
    return ComplexF32 { re: a * c - b * d, im: a * d + b * c };
}

pub fn muldc3(a: f64, b: f64, c: f64, d: f64): ComplexF64 {
    return ComplexF64 { re: a * c - b * d, im: a * d + b * c };
}

pub fn divsc3(a: f32, b: f32, c: f32, d: f32): ComplexF32 {
    let denom = c * c + d * d;
    return ComplexF32 { re: (a * c + b * d) / denom, im: (b * c - a * d) / denom };
}

pub fn divdc3(a: f64, b: f64, c: f64, d: f64): ComplexF64 {
    let denom = c * c + d * d;
    return ComplexF64 { re: (a * c + b * d) / denom, im: (b * c - a * d) / denom };
}

// ARM AEABI wrappers
pub fn aeabiUldivmod(n: u64, d: u64): DivRemU64 { return udivmoddi4(n, d); }
pub fn aeabiLdivmod(n: i64, d: i64): DivRemI64 { return divmoddi4(n, d); }
pub fn aeabiMemcpy(dst: []u8, src: []const u8, n: usize): usize { return cbMemcpy(dst, src, n); }
pub fn aeabiMemmove(buf: []u8, dst_off: usize, src_off: usize, n: usize): usize { return cbMemmove(buf, dst_off, src_off, n); }
pub fn aeabiMemset(dst: []u8, n: usize, c: u8): usize { return cbMemset(dst, c, n); }
pub fn aeabiMemclr(dst: []u8, n: usize): usize { return cbMemset(dst, 0, n); }

// AArch64 LSE outline atomic helpers
pub fn aarch64Cas8(target: *u64, expected: u64, desired: u64): u64 {
    let old = target.*;
    if (old == expected) { target.* = desired; }
    return old;
}

pub fn aarch64Swp8(target: *u64, val: u64): u64 {
    let old = target.*;
    target.* = val;
    return old;
}

pub fn aarch64Ldadd8(target: *u64, delta: u64): u64 {
    let old = target.*;
    target.* = old +% delta;
    return old;
}

pub fn aarch64Ldclr8(target: *u64, mask: u64): u64 {
    let old = target.*;
    target.* = old & ~mask;
    return old;
}

pub fn aarch64Ldeor8(target: *u64, mask: u64): u64 {
    let old = target.*;
    target.* = old ^ mask;
    return old;
}

pub fn aarch64Ldset8(target: *u64, mask: u64): u64 {
    let old = target.*;
    target.* = old | mask;
    return old;
}

// Stack probing simulation (__rust_probestack / __chkstk)
pub struct ProbeStackState {
    pub page_size: usize;
    pub pages_probed: usize;
    pub total_bytes_probed: usize;

    pub static fn init(page_size: usize): ProbeStackState {
        return ProbeStackState {
            page_size: if (page_size == 0) 4096 else page_size,
            pages_probed: 0,
            total_bytes_probed: 0,
        };
    }

    pub fn probe(*_, alloc_bytes: usize): usize {
        let pages = (alloc_bytes + _.page_size - 1) / _.page_size;
        _.pages_probed += pages;
        _.total_bytes_probed += alloc_bytes;
        return pages;
    }
}
