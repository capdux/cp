// Tests for dasp-sample (crates.io/dasp_sample@0.11.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    I24,
    U24,
    I48,
    U48,
    equilibrium,
    toSample,
    fromSample,
    toSignedSample,
    toFloatSample,
    addAmp,
    mulAmp,
    amplify,
    sampleSqrt,
    convertSlice,
    amplifySlice,
    rmsAmplitude,
} from "dasp-sample";

test("dasp-sample: equilibrium and core PCM conversions", () => {
    expect(equilibrium(f32) == 0.0).toBe(true);
    expect(equilibrium(i32) == 0).toBe(true);
    expect(equilibrium(u8) == 128).toBe(true);
    expect(equilibrium(u16) == 32768).toBe(true);
    expect(equilibrium(u32) == 2147483648).toBe(true);

    expect(toSample(u8, @as(f32, -1.0)) == 0).toBe(true);
    expect(toSample(u8, @as(f32, 0.0)) == 128).toBe(true);
    expect(toSample(u32, @as(i32, 0)) == 2147483648).toBe(true);
    expect(fromSample(f32, @as(u8, 128)) == 0.0).toBe(true);
    expect(fromSample(i8, @as(f32, -1.0)) == -128).toBe(true);
    expect(toSignedSample(@as(u8, 128)) == 0).toBe(true);
    expect(toFloatSample(@as(u8, 128)) == 0.0).toBe(true);

    // 16-bit <-> float roundtrip
    expect(toSample(f32, @as(i16, -32768)) == -1.0).toBe(true);
    expect(toSample(f32, @as(i16, 0)) == 0.0).toBe(true);
    expect(toSample(i16, @as(f32, 0.5)) == 16384).toBe(true);
    expect(toSample(u16, @as(i16, 0)) == 32768).toBe(true);
});

test("dasp-sample: I24, U24, I48, U48 custom sample types", () => {
    const s24 = I24.new(0) ?? unreachable;
    expect(s24.eql(fromSample(I24, @as(f32, 0.0)))).toBe(true);
    expect(I24.new(8388608) == null).toBe(true);
    expect(I24.new(-8388609) == null).toBe(true);

    const neg24 = I24.new(-1000) ?? unreachable;
    const packed_le = neg24.toLeBytes();
    const unpacked = I24.fromLeBytes(packed_le);
    expect(unpacked.eql(neg24)).toBe(true);

    const u24_eq = toSample(U24, s24);
    expect(u24_eq.eql(U24.equilibrium())).toBe(true);

    const s48 = I48.new(0) ?? unreachable;
    expect(toSample(U48, s48).eql(U48.equilibrium())).toBe(true);
});

test("dasp-sample: addAmp, mulAmp, amplify, and slice operations", () => {
    expect(addAmp(@as(f32, 0.25), 0.5) == 0.75).toBe(true);
    expect(addAmp(@as(u8, 192), -128) == 64).toBe(true);

    expect(mulAmp(@as(i8, 64), 0.5) == 32).toBe(true);
    expect(mulAmp(@as(f32, 0.5), -2.0) == -1.0).toBe(true);
    expect(mulAmp(@as(u8, 64), 0.0) == 128).toBe(true);
    expect(amplify(@as(i16, 10000), 0.5) == 5000).toBe(true);
    expect(sampleSqrt(@as(f64, 9.0)) == 3.0).toBe(true);

    const src_f32: [4]f32 = [-1.0, -0.5, 0.0, 0.5];
    let dst_i16: [4]i16 = [0, 0, 0, 0];
    convertSlice(f32, i16, &src_f32, &dst_i16);
    expect(dst_i16[0] == -32768).toBe(true);
    expect(dst_i16[1] == -16384).toBe(true);
    expect(dst_i16[2] == 0).toBe(true);
    expect(dst_i16[3] == 16384).toBe(true);

    amplifySlice(i16, &dst_i16, 0.5);
    expect(dst_i16[1] == -8192).toBe(true);

    const rms = rmsAmplitude(f32, &src_f32);
    expect(rms > 0.6 && rms < 0.62).toBe(true);
});
