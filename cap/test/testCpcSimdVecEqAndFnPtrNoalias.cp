import { expect } from "cap:test";

type MapFn = *const fn ([]const f64, []f64) void;

fn doubleSlice(src: []const f64, dst: []f64) {
    let i: usize = 0;
    while (i < src.len && i < dst.len) {
        dst[i] = src[i] * 2.0;
        i += 1;
    }
}

fn addOneSlice(src: []const f64, dst: []f64) {
    let i: usize = 0;
    while (i < src.len && i < dst.len) {
        dst[i] = src[i] + 1.0;
        i += 1;
    }
}

fn applyMap(cb: MapFn, src: []const f64, dst: []f64) {
    cb(src, dst);
}

test("SIMD @Vector == / != lowers to native Zig vector comparison for vars, @select, @splat, @as, and vector binops", () => {
    const la: @Vector(16, u8) = @splat(@as(u8, 'A'));
    const lb: @Vector(16, u8) = @splat(@as(u8, 'A'));
    const lc: @Vector(16, u8) = @splat(@as(u8, 'a'));

    // Direct @Vector(16, u8) variable == and != with @bitCast to u16
    const mask_eq: u16 = @bitCast(la == lb);
    expect(mask_eq).toBe(0xFFFF);

    const mask_neq: u16 = @bitCast(la != lc);
    expect(mask_neq).toBe(0xFFFF);

    // Vector binary op with @as(@Vector(16, u8), @splat(0x20)) compared via ==
    const lowered_eq = (la | @as(@Vector(16, u8), @splat(0x20))) == lc;
    const lowered_mask: u16 = @bitCast(lowered_eq);
    expect(lowered_mask).toBe(0xFFFF);

    // Slice load into @Vector(16, u8) + @select inferred vector vars compared via ==
    const buf_a: []const u8 = "HelloWorld123456";
    const buf_b: []const u8 = "helloworld123456";
    const va: @Vector(16, u8) = buf_a[0..16].*;
    const vb: @Vector(16, u8) = buf_b[0..16].*;
    const v_A: @Vector(16, u8) = @splat(@as(u8, 'A'));
    const v_Z: @Vector(16, u8) = @splat(@as(u8, 'Z'));
    const v_32: @Vector(16, u8) = @splat(@as(u8, 32));

    const sel_a = @select(u8, (va >= v_A) & (va <= v_Z), va + v_32, va);
    const sel_b = @select(u8, (vb >= v_A) & (vb <= v_Z), vb + v_32, vb);
    const sel_mask: u16 = @bitCast(sel_a == sel_b);
    expect(sel_mask).toBe(0xFFFF);

    // Direct comparison with @splat on RHS
    const target_eq_mask: u16 = @bitCast((la | @as(@Vector(16, u8), @splat(0x20))) == @as(@Vector(16, u8), @splat('a')));
    expect(target_eq_mask).toBe(0xFFFF);
});

test("CP function with []const T and []T params is compatible with *const fn ([]const T, []T) void callback", () => {
    const src: [4]f64 = [1.5, 2.5, 3.0, -4.0];
    let dst: [4]f64 = [0.0, 0.0, 0.0, 0.0];

    const cb: MapFn = &doubleSlice;
    applyMap(cb, src[0..], dst[0..]);
    expect(dst[0]).toBe(3.0);
    expect(dst[1]).toBe(5.0);
    expect(dst[2]).toBe(6.0);
    expect(dst[3]).toBe(-8.0);

    applyMap(&addOneSlice, src[0..], dst[0..]);
    expect(dst[0]).toBe(2.5);
    expect(dst[1]).toBe(3.5);
    expect(dst[2]).toBe(4.0);
    expect(dst[3]).toBe(-3.0);
});
