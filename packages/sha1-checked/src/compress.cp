// Direct translation of sha1collisiondetection sha1.c / crates.io/sha1-checked@0.10.0
// SHA-1 forward/backward compression, state-58/65 recompression, and collision mitigation.
const std = @import("std");
import { Testt, SHA1_DVS, ubcCheck } from "./ubc_check.cp";

pub const BLOCK_SIZE: usize = 64;
const K: [4]u32 = [0x5A827999, 0x6ED9EBA1, 0x8F1BBCDC, 0xCA62C1D6];

/// Internal state used for SHA-1 collision detection.
pub struct DetectionState {
    pub safe_hash: bool = true,
    pub ubc_check: bool = true,
    pub reduced_round_collision: bool = false,
    pub found_collision: bool = false,
    pub ihv1: [5]u32 = [0, 0, 0, 0, 0],
    pub ihv2: [5]u32 = [0, 0, 0, 0, 0],
    pub m1: [80]u32 = std.mem.zeroes([80]u32),
    pub m2: [80]u32 = std.mem.zeroes([80]u32),
    pub state_58: [5]u32 = [0, 0, 0, 0, 0],
    pub state_65: [5]u32 = [0, 0, 0, 0, 0],

    /// Reset transient state while preserving configuration flags.
    pub fn reset(*_) {
        _.found_collision = false;
        _.ihv1 = [0, 0, 0, 0, 0];
        _.ihv2 = [0, 0, 0, 0, 0];
        _.m1 = std.mem.zeroes([80]u32);
        _.m2 = std.mem.zeroes([80]u32);
        _.state_58 = [0, 0, 0, 0, 0];
        _.state_65 = [0, 0, 0, 0, 0];
    }

    /// Securely zeroize internal buffers.
    pub fn zeroize(*_) {
        std.crypto.secureZero(u32, &_.ihv1);
        std.crypto.secureZero(u32, &_.ihv2);
        std.crypto.secureZero(u32, &_.m1);
        std.crypto.secureZero(u32, &_.m2);
        std.crypto.secureZero(u32, &_.state_58);
        std.crypto.secureZero(u32, &_.state_65);
    }
}

fn rotl(x: u32, n: u5): u32 {
    return std.math.rotl(u32, x, n);
}

fn rotr(x: u32, n: u5): u32 {
    return std.math.rotr(u32, x, n);
}

fn mix(w: *const [80]u32, t: usize): u32 {
    return rotl(w[t - 3] ^ w[t - 8] ^ w[t - 14] ^ w[t - 16], 1);
}

fn f1(b: u32, c: u32, d: u32): u32 {
    return d ^ (b & (c ^ d));
}

fn f2(b: u32, c: u32, d: u32): u32 {
    return b ^ c ^ d;
}

fn f3(b: u32, c: u32, d: u32): u32 {
    return (b & c) +% (d & (b ^ c));
}

fn f4(b: u32, c: u32, d: u32): u32 {
    return b ^ c ^ d;
}

fn round3Step(a: u32, b: *u32, c: u32, d: u32, e: *u32, mt: u32) {
    e.* = e.* +% (rotl(a, 5) +% f3(b.*, c, d) +% K[2] +% mt);
    b.* = rotl(b.*, 30);
}

fn round4Step(a: u32, b: *u32, c: u32, d: u32, e: *u32, mt: u32) {
    e.* = e.* +% (rotl(a, 5) +% f4(b.*, c, d) +% K[3] +% mt);
    b.* = rotl(b.*, 30);
}

fn round1StepBw(a: u32, b: *u32, c: u32, d: u32, e: *u32, mt: u32) {
    b.* = rotr(b.*, 30);
    e.* = e.* -% (rotl(a, 5) +% f1(b.*, c, d) +% K[0] +% mt);
}

fn round2StepBw(a: u32, b: *u32, c: u32, d: u32, e: *u32, mt: u32) {
    b.* = rotr(b.*, 30);
    e.* = e.* -% (rotl(a, 5) +% f2(b.*, c, d) +% K[1] +% mt);
}

fn round3StepBw(a: u32, b: *u32, c: u32, d: u32, e: *u32, mt: u32) {
    b.* = rotr(b.*, 30);
    e.* = e.* -% (rotl(a, 5) +% f3(b.*, c, d) +% K[2] +% mt);
}

fn round4StepBw(a: u32, b: *u32, c: u32, d: u32, e: *u32, mt: u32) {
    b.* = rotr(b.*, 30);
    e.* = e.* -% (rotl(a, 5) +% f4(b.*, c, d) +% K[3] +% mt);
}

fn fullRound3Step(a: u32, b: *u32, c: u32, d: u32, e: *u32, w: *[80]u32, t: usize) {
    w[t] = mix(w, t);
    e.* = e.* +% (w[t] +% rotl(a, 5) +% f3(b.*, c, d) +% K[2]);
    b.* = rotl(b.*, 30);
}

fn fullRound4Step(a: u32, b: *u32, c: u32, d: u32, e: *u32, w: *[80]u32, t: usize) {
    w[t] = mix(w, t);
    e.* = e.* +% (w[t] +% rotl(a, 5) +% f4(b.*, c, d) +% K[3]);
    b.* = rotl(b.*, 30);
}

fn round1Step4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *const [80]u32,
    t: usize,
) {
    // 1
    e.* = e.* +% (w[t] +% rotl(a.*, 5) +% f1(b.*, c.*, d.*) +% K[0]);
    b.* = rotl(b.*, 30);
    // 2
    d.* = d.* +% (w[t + 1] +% rotl(e.*, 5) +% f1(a.*, b.*, c.*) +% K[0]);
    a.* = rotl(a.*, 30);
    // 3
    c.* = c.* +% (w[t + 2] +% rotl(d.*, 5) +% f1(e.*, a.*, b.*) +% K[0]);
    e.* = rotl(e.*, 30);
    // 4
    b.* = b.* +% (w[t + 3] +% rotl(c.*, 5) +% f1(d.*, e.*, a.*) +% K[0]);
    d.* = rotl(d.*, 30);
}

fn round2Step4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *const [80]u32,
    t: usize,
) {
    // 1
    e.* = e.* +% (w[t] +% rotl(a.*, 5) +% f2(b.*, c.*, d.*) +% K[1]);
    b.* = rotl(b.*, 30);
    // 2
    d.* = d.* +% (w[t + 1] +% rotl(e.*, 5) +% f2(a.*, b.*, c.*) +% K[1]);
    a.* = rotl(a.*, 30);
    // 3
    c.* = c.* +% (w[t + 2] +% rotl(d.*, 5) +% f2(e.*, a.*, b.*) +% K[1]);
    e.* = rotl(e.*, 30);
    // 4
    b.* = b.* +% (w[t + 3] +% rotl(c.*, 5) +% f2(d.*, e.*, a.*) +% K[1]);
    d.* = rotl(d.*, 30);
}

fn round3Step4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *const [80]u32,
    t: usize,
) {
    // 1
    e.* = e.* +% (w[t] +% rotl(a.*, 5) +% f3(b.*, c.*, d.*) +% K[2]);
    b.* = rotl(b.*, 30);
    // 2
    d.* = d.* +% (w[t + 1] +% rotl(e.*, 5) +% f3(a.*, b.*, c.*) +% K[2]);
    a.* = rotl(a.*, 30);
    // 3
    c.* = c.* +% (w[t + 2] +% rotl(d.*, 5) +% f3(e.*, a.*, b.*) +% K[2]);
    e.* = rotl(e.*, 30);
    // 4
    b.* = b.* +% (w[t + 3] +% rotl(c.*, 5) +% f3(d.*, e.*, a.*) +% K[2]);
    d.* = rotl(d.*, 30);
}

fn round4Step4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *const [80]u32,
    t: usize,
) {
    // 1
    e.* = e.* +% (w[t] +% rotl(a.*, 5) +% f4(b.*, c.*, d.*) +% K[3]);
    b.* = rotl(b.*, 30);
    // 2
    d.* = d.* +% (w[t + 1] +% rotl(e.*, 5) +% f4(a.*, b.*, c.*) +% K[3]);
    a.* = rotl(a.*, 30);
    // 3
    c.* = c.* +% (w[t + 2] +% rotl(d.*, 5) +% f4(e.*, a.*, b.*) +% K[3]);
    e.* = rotl(e.*, 30);
    // 4
    b.* = b.* +% (w[t + 3] +% rotl(c.*, 5) +% f4(d.*, e.*, a.*) +% K[3]);
    d.* = rotl(d.*, 30);
}

fn fullRound1StepLoad4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    m: *const [16]u32,
    w: *[80]u32,
    t: usize,
) {
    w[t] = m[t];
    w[t + 1] = m[t + 1];
    w[t + 2] = m[t + 2];
    w[t + 3] = m[t + 3];
    round1Step4(a, b, c, d, e, w, t);
}

fn fullRound1StepExpand4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *[80]u32,
    t: usize,
) {
    w[t] = mix(w, t);
    w[t + 1] = mix(w, t + 1);
    w[t + 2] = mix(w, t + 2);
    w[t + 3] = mix(w, t + 3);
    round1Step4(a, b, c, d, e, w, t);
}

fn fullRound2Step4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *[80]u32,
    t: usize,
) {
    w[t] = mix(w, t);
    w[t + 1] = mix(w, t + 1);
    w[t + 2] = mix(w, t + 2);
    w[t + 3] = mix(w, t + 3);
    round2Step4(a, b, c, d, e, w, t);
}

fn fullRound3Step4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *[80]u32,
    t: usize,
) {
    w[t] = mix(w, t);
    w[t + 1] = mix(w, t + 1);
    w[t + 2] = mix(w, t + 2);
    w[t + 3] = mix(w, t + 3);
    round3Step4(a, b, c, d, e, w, t);
}

fn fullRound4Step4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    w: *[80]u32,
    t: usize,
) {
    w[t] = mix(w, t);
    w[t + 1] = mix(w, t + 1);
    w[t + 2] = mix(w, t + 2);
    w[t + 3] = mix(w, t + 3);
    round4Step4(a, b, c, d, e, w, t);
}

fn round1StepBw4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    m: *const [80]u32,
    t: usize,
) {
    round1StepBw(a.*, b, c.*, d.*, e, m[t]);
    round1StepBw(b.*, c, d.*, e.*, a, m[t - 1]);
    round1StepBw(c.*, d, e.*, a.*, b, m[t - 2]);
    round1StepBw(d.*, e, a.*, b.*, c, m[t - 3]);
}

fn round2StepBw4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    m: *const [80]u32,
    t: usize,
) {
    round2StepBw(a.*, b, c.*, d.*, e, m[t]);
    round2StepBw(b.*, c, d.*, e.*, a, m[t - 1]);
    round2StepBw(c.*, d, e.*, a.*, b, m[t - 2]);
    round2StepBw(d.*, e, a.*, b.*, c, m[t - 3]);
}

fn round3StepBw4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    m: *const [80]u32,
    t: usize,
) {
    round3StepBw(a.*, b, c.*, d.*, e, m[t]);
    round3StepBw(b.*, c, d.*, e.*, a, m[t - 1]);
    round3StepBw(c.*, d, e.*, a.*, b, m[t - 2]);
    round3StepBw(d.*, e, a.*, b.*, c, m[t - 3]);
}

fn round4StepBw4(
    a: *u32,
    b: *u32,
    c: *u32,
    d: *u32,
    e: *u32,
    m: *const [80]u32,
    t: usize,
) {
    round4StepBw(a.*, b, c.*, d.*, e, m[t]);
    round4StepBw(b.*, c, d.*, e.*, a, m[t - 1]);
    round4StepBw(c.*, d, e.*, a.*, b, m[t - 2]);
    round4StepBw(d.*, e, a.*, b.*, c, m[t - 3]);
}

fn addAssign(left: *[5]u32, right: [5]u32) {
    left[0] = left[0] +% right[0];
    left[1] = left[1] +% right[1];
    left[2] = left[2] +% right[2];
    left[3] = left[3] +% right[3];
    left[4] = left[4] +% right[4];
}

fn compressionW(ihv: *[5]u32, w: *const [80]u32) {
    let a = ihv[0];
    let b = ihv[1];
    let c = ihv[2];
    let d = ihv[3];
    let e = ihv[4];

    round1Step4(&a, &b, &c, &d, &e, w, 0);
    round1Step4(&b, &c, &d, &e, &a, w, 4);
    round1Step4(&c, &d, &e, &a, &b, w, 8);
    round1Step4(&d, &e, &a, &b, &c, w, 12);
    round1Step4(&e, &a, &b, &c, &d, w, 16);

    round2Step4(&a, &b, &c, &d, &e, w, 20);
    round2Step4(&b, &c, &d, &e, &a, w, 24);
    round2Step4(&c, &d, &e, &a, &b, w, 28);
    round2Step4(&d, &e, &a, &b, &c, w, 32);
    round2Step4(&e, &a, &b, &c, &d, w, 36);

    round3Step4(&a, &b, &c, &d, &e, w, 40);
    round3Step4(&b, &c, &d, &e, &a, w, 44);
    round3Step4(&c, &d, &e, &a, &b, w, 48);
    round3Step4(&d, &e, &a, &b, &c, w, 52);
    round3Step4(&e, &a, &b, &c, &d, w, 56);

    round4Step4(&a, &b, &c, &d, &e, w, 60);
    round4Step4(&b, &c, &d, &e, &a, w, 64);
    round4Step4(&c, &d, &e, &a, &b, w, 68);
    round4Step4(&d, &e, &a, &b, &c, w, 72);
    round4Step4(&e, &a, &b, &c, &d, w, 76);

    addAssign(ihv, [a, b, c, d, e]);
}

fn compressionStates(
    ihv: *[5]u32,
    m: *const [16]u32,
    w: *[80]u32,
    state_58: *[5]u32,
    state_65: *[5]u32,
) {
    let a = ihv[0];
    let b = ihv[1];
    let c = ihv[2];
    let d = ihv[3];
    let e = ihv[4];

    fullRound1StepLoad4(&a, &b, &c, &d, &e, m, w, 0);
    fullRound1StepLoad4(&b, &c, &d, &e, &a, m, w, 4);
    fullRound1StepLoad4(&c, &d, &e, &a, &b, m, w, 8);
    fullRound1StepLoad4(&d, &e, &a, &b, &c, m, w, 12);

    fullRound1StepExpand4(&e, &a, &b, &c, &d, w, 16);

    fullRound2Step4(&a, &b, &c, &d, &e, w, 20);
    fullRound2Step4(&b, &c, &d, &e, &a, w, 24);
    fullRound2Step4(&c, &d, &e, &a, &b, w, 28);
    fullRound2Step4(&d, &e, &a, &b, &c, w, 32);
    fullRound2Step4(&e, &a, &b, &c, &d, w, 36);

    fullRound3Step4(&a, &b, &c, &d, &e, w, 40);
    fullRound3Step4(&b, &c, &d, &e, &a, w, 44);
    fullRound3Step4(&c, &d, &e, &a, &b, w, 48);
    fullRound3Step4(&d, &e, &a, &b, &c, w, 52);

    fullRound3Step(e, &a, b, c, &d, w, 56);
    fullRound3Step(d, &e, a, b, &c, w, 57);

    // Store state at step 58
    state_58.* = [a, b, c, d, e];

    fullRound3Step(c, &d, e, a, &b, w, 58);
    fullRound3Step(b, &c, d, e, &a, w, 59);

    fullRound4Step4(&a, &b, &c, &d, &e, w, 60);
    fullRound4Step(b, &c, d, e, &a, w, 64);

    // Store state at step 65
    state_65.* = [a, b, c, d, e];

    fullRound4Step(a, &b, c, d, &e, w, 65);
    fullRound4Step(e, &a, b, c, &d, w, 66);
    fullRound4Step(d, &e, a, b, &c, w, 67);

    fullRound4Step4(&c, &d, &e, &a, &b, w, 68);
    fullRound4Step4(&d, &e, &a, &b, &c, w, 72);
    fullRound4Step4(&e, &a, &b, &c, &d, w, 76);

    addAssign(ihv, [a, b, c, d, e]);
}

fn recompressFast58(
    ihvin: *[5]u32,
    ihvout: *[5]u32,
    me2: *const [80]u32,
    state: *const [5]u32,
) {
    let a = state[0];
    let b = state[1];
    let c = state[2];
    let d = state[3];
    let e = state[4];

    round3StepBw(d, &e, a, b, &c, me2[57]);
    round3StepBw(e, &a, b, c, &d, me2[56]);

    round3StepBw4(&a, &b, &c, &d, &e, me2, 55);
    round3StepBw4(&e, &a, &b, &c, &d, me2, 51);
    round3StepBw4(&d, &e, &a, &b, &c, me2, 47);
    round3StepBw4(&c, &d, &e, &a, &b, me2, 43);

    round2StepBw4(&b, &c, &d, &e, &a, me2, 39);
    round2StepBw4(&a, &b, &c, &d, &e, me2, 35);
    round2StepBw4(&e, &a, &b, &c, &d, me2, 31);
    round2StepBw4(&d, &e, &a, &b, &c, me2, 27);
    round2StepBw4(&c, &d, &e, &a, &b, me2, 23);

    round1StepBw4(&b, &c, &d, &e, &a, me2, 19);
    round1StepBw4(&a, &b, &c, &d, &e, me2, 15);
    round1StepBw4(&e, &a, &b, &c, &d, me2, 11);
    round1StepBw4(&d, &e, &a, &b, &c, me2, 7);
    round1StepBw4(&c, &d, &e, &a, &b, me2, 3);

    ihvin.* = [a, b, c, d, e];
    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];

    round3Step(c, &d, e, a, &b, me2[58]);
    round3Step(b, &c, d, e, &a, me2[59]);

    round4Step4(&a, &b, &c, &d, &e, me2, 60);
    round4Step4(&b, &c, &d, &e, &a, me2, 64);
    round4Step4(&c, &d, &e, &a, &b, me2, 68);
    round4Step4(&d, &e, &a, &b, &c, me2, 72);
    round4Step4(&e, &a, &b, &c, &d, me2, 76);

    ihvout[0] = ihvin[0] +% a;
    ihvout[1] = ihvin[1] +% b;
    ihvout[2] = ihvin[2] +% c;
    ihvout[3] = ihvin[3] +% d;
    ihvout[4] = ihvin[4] +% e;
}

fn recompressFast65(
    ihvin: *[5]u32,
    ihvout: *[5]u32,
    me2: *const [80]u32,
    state: *const [5]u32,
) {
    let a = state[0];
    let b = state[1];
    let c = state[2];
    let d = state[3];
    let e = state[4];

    round4StepBw(b, &c, d, e, &a, me2[64]);
    round4StepBw4(&c, &d, &e, &a, &b, me2, 63);

    round3StepBw4(&b, &c, &d, &e, &a, me2, 59);
    round3StepBw4(&a, &b, &c, &d, &e, me2, 55);
    round3StepBw4(&e, &a, &b, &c, &d, me2, 51);
    round3StepBw4(&d, &e, &a, &b, &c, me2, 47);
    round3StepBw4(&c, &d, &e, &a, &b, me2, 43);

    round2StepBw4(&b, &c, &d, &e, &a, me2, 39);
    round2StepBw4(&a, &b, &c, &d, &e, me2, 35);
    round2StepBw4(&e, &a, &b, &c, &d, me2, 31);
    round2StepBw4(&d, &e, &a, &b, &c, me2, 27);
    round2StepBw4(&c, &d, &e, &a, &b, me2, 23);

    round1StepBw4(&b, &c, &d, &e, &a, me2, 19);
    round1StepBw4(&a, &b, &c, &d, &e, me2, 15);
    round1StepBw4(&e, &a, &b, &c, &d, me2, 11);
    round1StepBw4(&d, &e, &a, &b, &c, me2, 7);
    round1StepBw4(&c, &d, &e, &a, &b, me2, 3);

    ihvin.* = [a, b, c, d, e];
    a = state[0];
    b = state[1];
    c = state[2];
    d = state[3];
    e = state[4];

    round4Step(a, &b, c, d, &e, me2[65]);
    round4Step(e, &a, b, c, &d, me2[66]);
    round4Step(d, &e, a, b, &c, me2[67]);

    round4Step4(&c, &d, &e, &a, &b, me2, 68);
    round4Step4(&d, &e, &a, &b, &c, me2, 72);
    round4Step4(&e, &a, &b, &c, &d, me2, 76);

    ihvout[0] = ihvin[0] +% a;
    ihvout[1] = ihvin[1] +% b;
    ihvout[2] = ihvin[2] +% c;
    ihvout[3] = ihvin[3] +% d;
    ihvout[4] = ihvin[4] +% e;
}

fn recompressionStep(
    step: Testt,
    ihvin: *[5]u32,
    ihvout: *[5]u32,
    me2: *const [80]u32,
    state: *const [5]u32,
) {
    switch (step) {
        .t58 => recompressFast58(ihvin, ihvout, me2, state),
        .t65 => recompressFast65(ihvin, ihvout, me2, state),
    }
}

fn xorStates(a: *const [5]u32, b: *const [5]u32): u32 {
    return (a[0] ^ b[0]) | (a[1] ^ b[1]) | (a[2] ^ b[2]) | (a[3] ^ b[3]) | (a[4] ^ b[4]);
}

/// Standard unchecked SHA-1 single-block compression (used when collision detection is disabled).
pub fn compressPlainBlock(state: *[5]u32, block: *const [BLOCK_SIZE]u8) {
    let w: [80]u32 = undefined;
    for (i of 0..16) {
        w[i] = std.mem.readInt(u32, block[@as(usize, @intCast(i * 4))..][0..4], .big);
    }
    for (i of 16..80) {
        w[i] = mix(&w, @as(usize, @intCast(i)));
    }
    compressionW(state, &w);
}

/// Compress a slice of 64-byte blocks with SHA-1DC collision detection and optional mitigation.
pub fn compress(state: *[5]u32, ctx: *DetectionState, blocks: []const [BLOCK_SIZE]u8) {
    let block_u32: [16]u32 = std.mem.zeroes([16]u32);

    for (bi of 0..blocks.len) {
        const block = &blocks[bi];
        ctx.ihv1 = state.*;

        for (i of 0..16) {
            block_u32[i] = std.mem.readInt(u32, block[@as(usize, @intCast(i * 4))..][0..4], .big);
        }

        compressionStates(state, &block_u32, &ctx.m1, &ctx.state_58, &ctx.state_65);

        const ubc_mask: u32 = if (ctx.ubc_check) ubcCheck(&ctx.m1) else 0xFFFFFFFF;

        if (ubc_mask != 0) {
            let ihvtmp: [5]u32 = [0, 0, 0, 0, 0];
            for (dvi of 0..SHA1_DVS.len) {
                const dv = &SHA1_DVS[dvi];
                if ((ubc_mask & (@as(u32, 1) << dv.maskb)) != 0) {
                    for (j of 0..80) {
                        ctx.m2[j] = ctx.m1[j] ^ dv.dm[j];
                    }

                    const st_ptr: *const [5]u32 = switch (dv.testt) {
                        .t58 => &ctx.state_58,
                        .t65 => &ctx.state_65,
                    };
                    recompressionStep(dv.testt, &ctx.ihv2, &ihvtmp, &ctx.m2, st_ptr);

                    // Verify SHA-1 collision (and optional reduced-round collision check).
                    if (0 == xorStates(&ihvtmp, state) ||
                        (ctx.reduced_round_collision && 0 == xorStates(&ctx.ihv1, &ctx.ihv2)))
                    {
                        ctx.found_collision = true;

                        if (ctx.safe_hash) {
                            compressionW(state, &ctx.m1);
                            compressionW(state, &ctx.m1);
                        }
                        break;
                    }
                }
            }
        }
    }
}

const SHA1_PADDING: [64]u8 = [
    0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
];

/// Pad and compress the final partial block with collision detection.
pub fn finalize(state: *[5]u32, total_bytes: u64, last_block: []const u8, ctx: *DetectionState) {
    let total = total_bytes + @as(u64, last_block.len);
    const last = last_block.len;
    const needs_two_blocks = last >= 56;

    let buffer: [1][BLOCK_SIZE]u8 = std.mem.zeroes([1][BLOCK_SIZE]u8);
    @memcpy(buffer[0][0..last], last_block);
    const left = BLOCK_SIZE - last;

    if (needs_two_blocks) {
        const padn = 120 - last;
        @memcpy(buffer[0][last..BLOCK_SIZE], SHA1_PADDING[0..left]);
        compress(state, ctx, &buffer);
        const rem = padn - left;
        @memcpy(buffer[0][0..rem], SHA1_PADDING[left..padn]);
    } else {
        const padn = 56 - last;
        @memcpy(buffer[0][last..56], SHA1_PADDING[0..padn]);
    }

    total <<= 3;

    buffer[0][56] = @as(u8, @truncate(total >> 56));
    buffer[0][57] = @as(u8, @truncate(total >> 48));
    buffer[0][58] = @as(u8, @truncate(total >> 40));
    buffer[0][59] = @as(u8, @truncate(total >> 32));
    buffer[0][60] = @as(u8, @truncate(total >> 24));
    buffer[0][61] = @as(u8, @truncate(total >> 16));
    buffer[0][62] = @as(u8, @truncate(total >> 8));
    buffer[0][63] = @as(u8, @truncate(total));

    compress(state, ctx, &buffer);
}

/// Pad and compress the final partial block without collision detection.
pub fn finalizePlain(state: *[5]u32, total_bytes: u64, last_block: []const u8) {
    let total = total_bytes + @as(u64, last_block.len);
    const last = last_block.len;
    let buffer: [BLOCK_SIZE]u8 = std.mem.zeroes([BLOCK_SIZE]u8);
    @memcpy(buffer[0..last], last_block);
    buffer[last] = 0x80;
    if (last >= 56) {
        compressPlainBlock(state, &buffer);
        buffer = std.mem.zeroes([BLOCK_SIZE]u8);
    }
    total <<= 3;
    std.mem.writeInt(u64, buffer[56..64], total, .big);
    compressPlainBlock(state, &buffer);
}
