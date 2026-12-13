// Verification suite for packages/pulp (crates.io/pulp@0.22.3)
import { test, expect } from "cap:test";
import {
    M32,
    M64,
    C32,
    C64,
    F32x4,
    F64x2,
    F32x8,
    F64x4,
    F32x16,
    F64x8,
    I32x4,
    I32x8,
    I32x16,
    U8x16,
    U32x4,
    C64x2,
    Arch,
    ArchKind,
    Scalar,
    X86V1Float,
    X86V3Float,
    X86V3Int,
    X86V4Float,
    X86V4Int,
    NeonFloat,
    WasmSimd128Float,
    SseArch,
    AvxArch,
    Avx2ExtArch,
    Avx512Arch,
    Avx512BwDqArch,
    Avx512MathArch,
    NeonArch,
    NeonAdvArch,
    WasmSimd128Arch,
    SimdShuffle,
    SimdConvert,
    X86ShiftArch,
    X86CmpArch,
    dotF64,
    dotF32,
    axpyF64,
    scaleF64,
    normL2F64,
    complexConjDotC64,
    addSlicesF64,
    sumF64,
    absMaxF64,
    reluF64,
    sumI32,
} from "pulp";

pub fn main() {
    test("Arch runtime detection, Scalar & vector register ops (V1/V3/V4/NEON/WASM128)", () => {
        let host = Arch.new();
        expect(host.registerBytes() >= 8).toBe(true);
        expect(host.f64Lanes() >= 1).toBe(true);

        let sc = Scalar.new();
        expect(sc.mulAdd_f64s(2.0, 3.0, 4.0) == 10.0).toBe(true);

        // AVX2 256-bit float ops
        let v3 = X86V3Float.tryNew();
        let a4_arr: [4]f64 = [1.0, 2.0, 3.0, 4.0];
        let b4_arr: [4]f64 = [10.0, 20.0, 30.0, 40.0];
        let a4 = F64x4.fromArray(a4_arr);
        let b4 = F64x4.fromArray(b4_arr);
        let c4 = F64x4.splat(1.0);
        let fma4 = v3.mulAdd_f64s(a4, b4, c4);
        expect(v3.reduceSum_f64s(fma4) == 304.0).toBe(true);

        let mask4 = v3.greaterThan_f64s(a4, F64x4.splat(2.0));
        let sel4 = v3.select_f64s(mask4, b4, a4);
        expect(sel4.v[0] == 1.0 && sel4.v[1] == 2.0 && sel4.v[2] == 30.0 && sel4.v[3] == 40.0).toBe(true);

        // AVX-512 512-bit integer ops
        let v4i = X86V4Int.tryNew();
        let ia = I32x16.splat(5);
        let ib = I32x16.splat(3);
        let prod = v4i.wrappingMul_i32s(ia, ib);
        expect(v4i.reduceSum_i32s(prod) == 240).toBe(true);

        // Complex C64x2 conjMulAdd
        let za_arr: [2]C64 = [C64.new(1.0, 2.0), C64.new(3.0, 4.0)];
        let zb_arr: [2]C64 = [C64.new(1.0, 2.0), C64.new(3.0, 4.0)];
        let za = C64x2.fromArray(za_arr);
        let zb = C64x2.fromArray(zb_arr);
        let zsum = v3.reduceSum_c64s(v3.conjMul_c64s(za, zb));
        // |1+2i|^2 + |3+4i|^2 = 5 + 25 = 30
        expect(zsum.re == 30.0 && zsum.im == 0.0).toBe(true);

        // NEON & WASM128 128-bit float ops
        let neon = NeonFloat.tryNew();
        let w128 = WasmSimd128Float.tryNew();
        let n1_arr: [2]f64 = [1.5, 2.5];
        let n2_arr: [2]f64 = [3.5, 4.5];
        let n_res = neon.add_f64s(F64x2.fromArray(n1_arr), F64x2.fromArray(n2_arr));
        let w_res = w128.add_f64s(F64x2.fromArray(n1_arr), F64x2.fromArray(n2_arr));
        expect(n_res.eq(w_res)).toBe(true);
        expect(n_res.v[0] == 5.0 && n_res.v[1] == 7.0).toBe(true);
    });

    test("core_arch intrinsics: SSE, AVX, AVX-512 masked, NEON dotprod, WASM, Shuffle & Convert", () => {
        let sse = SseArch.tryNew();
        let avx = AvxArch.tryNew();
        let avx2e = Avx2ExtArch.tryNew();
        let avx512 = Avx512Arch.tryNew();
        let avx512m = Avx512MathArch.tryNew();
        let bwdq = Avx512BwDqArch.tryNew();
        let neon_adv = NeonAdvArch.tryNew();
        let shuf = SimdShuffle.new();
        let conv = SimdConvert.new();
        let cmp = X86CmpArch.tryNew();

        let s_add = sse._mm_add_ps(F32x4.splat(2.0), F32x4.splat(3.0));
        expect(s_add.v[0] == 5.0 && s_add.v[3] == 5.0).toBe(true);

        let a_fma = avx._mm256_fmadd_pd(F64x4.splat(2.0), F64x4.splat(4.0), F64x4.splat(1.0));
        expect(a_fma.v[0] == 9.0 && a_fma.v[3] == 9.0).toBe(true);

        // AVX-512 masked add (only lanes 0 and 2 active: mask 0b0101 = 5)
        let m_add = avx512._mm512_maskz_add_pd(5, F64x8.splat(10.0), F64x8.splat(20.0));
        expect(m_add.v[0] == 30.0 && m_add.v[1] == 0.0 && m_add.v[2] == 30.0).toBe(true);
        expect(avx512m._mm512_reduce_add_pd(m_add) == 60.0).toBe(true);

        let eq_mask = bwdq._mm512_cmpeq_epi32_mask(I32x16.splat(7), I32x16.splat(7));
        expect(eq_mask == 0xFFFF).toBe(true);

        // NEON UDOT: 4 groups of [1,1,1,1] dot [2,2,2,2] = [8,8,8,8]
        let dot_u = neon_adv.vdotq_u32(U32x4.zero(), U8x16.splat(1), U8x16.splat(2));
        expect(dot_u.v[0] == 8 && dot_u.v[3] == 8).toBe(true);

        // Shuffle, reverse, convert, movemask, gather
        let rev_in: [4]f64 = [1.0, 2.0, 3.0, 4.0];
        let rev = shuf.reverse_f64x4(F64x4.fromArray(rev_in));
        expect(rev.v[0] == 4.0 && rev.v[3] == 1.0).toBe(true);

        let flt_in: [4]i32 = [1, -2, 3, 4];
        let flt = conv._mm_cvtepi32_ps(I32x4.fromArray(flt_in));
        expect(flt.v[1] == -2.0).toBe(true);

        let mm_mask = cmp._mm_movemask_ps(cmp._mm_cmpgt_ps(flt, F32x4.zero()));
        // lanes 0, 2, 3 are > 0 -> 0b1101 = 13
        expect(mm_mask == 13).toBe(true);

        let tbl: [6]f64 = [10.0, 20.0, 30.0, 40.0, 50.0, 60.0];
        let g_idx: [4]usize = [5, 3, 1, 0];
        let gathered = avx2e._mm256_gather_pd(&tbl, g_idx);
        expect(gathered.v[0] == 60.0 && gathered.v[3] == 10.0).toBe(true);
    });

    test("Cross-tier SIMD kernels equivalence (Scalar == V1 == V3 == V4)", () => {
        let x: [19]f64 = [1.0, -2.0, 3.0, -4.0, 5.0, -6.0, 7.0, -8.0, 9.0, -10.0, 11.0, -12.0, 13.0, -14.0, 15.0, -16.0, 17.0, -18.0, 19.0];
        let y: [19]f64 = [2.0; 19];

        let a_sc = Arch.fromKind(ArchKind.Scalar);
        let a_v1 = Arch.fromKind(ArchKind.X86V1);
        let a_v3 = Arch.fromKind(ArchKind.X86V3);
        let a_v4 = Arch.fromKind(ArchKind.X86V4);

        let d_sc = dotF64(a_sc, &x, &y);
        let d_v1 = dotF64(a_v1, &x, &y);
        let d_v3 = dotF64(a_v3, &x, &y);
        let d_v4 = dotF64(a_v4, &x, &y);
        expect(d_sc == 20.0 && d_v1 == d_sc && d_v3 == d_sc && d_v4 == d_sc).toBe(true);

        expect(sumF64(a_v4, &x) == 10.0).toBe(true);
        expect(absMaxF64(a_v4, &x) == 19.0).toBe(true);

        let out_y: [19]f64 = [1.0; 19];
        axpyF64(a_v4, 2.0, &x, &out_y);
        expect(out_y[0] == 3.0 && out_y[18] == 39.0).toBe(true);

        let relu_buf: [19]f64 = x;
        reluF64(a_v4, &relu_buf);
        expect(relu_buf[1] == 0.0 && relu_buf[18] == 19.0).toBe(true);

        let ints: [17]i32 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17];
        expect(sumI32(a_v4, &ints) == 153).toBe(true);
        expect(sumI32(a_v3, &ints) == 153).toBe(true);

        let ca: [5]C64 = [C64.new(1.0, 1.0); 5];
        let cb: [5]C64 = [C64.new(1.0, 1.0); 5];
        let cdot = complexConjDotC64(a_v4, &ca, &cb);
        expect(cdot.re == 10.0 && cdot.im == 0.0).toBe(true);
    });
}
