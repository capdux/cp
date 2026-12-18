// cap/test/testPkgArkPoly.cp — Core verification suite for ark-poly@0.6.0
import { test, expect } from "cap:test";
import {
    U256,
    FpConfig,
    Fp,
    Radix2EvaluationDomain,
    MixedRadixEvaluationDomain,
    GeneralEvaluationDomain,
    DensePolynomial,
    SparseTerm,
    SparsePolynomial,
    Evaluations,
    extendedGcd,
    BarycentricWeights,
    foldEvenOdd,
    kzgQuotientPoly,
    openSinglePoint,
    friFoldEvaluations,
    NewtonPoly,
    berlekampMassey,
    reedSolomonEncode,
    reedSolomonRecoverFromErasures,
    VarPower,
    SparseTermMV,
    MVTerm,
    SparsePolynomialMV,
    DenseMultilinearExtension,
    SparseMleEntry,
    SparseMultilinearExtension,
    sumcheckProductRound,
    mleInnerProduct,
    Goldilocks,
    goldilocksPolyMul,
    radix4FftInPlace,
    radix4IfftInPlace,
    chirpZTransform,
    polyResultant,
} from "ark-poly";

const std = @import("std");

test("ark-poly: Radix2 FFT/IFFT, Coset FFT, Lagrange basis & Mixed-Radix domain", () => {
    const alloc = std.testing.allocator;
    // BN254 Fr (two_adicity = 28, also divisible by 3^2 = 9)
    let bn_r = U256.fromLimbs(0x43E1F593F0000001, 0x2833E84879B97091, 0xB85045B68181585D, 0x30644E72E131A029);
    let fr = FpConfig.init(bn_r, 5);

    let dom = try Radix2EvaluationDomain.new(&fr, 8);
    expect(dom.domainSize()).toBe(@as(usize, 8));

    const coeffs = [
        Fp.fromU64(&fr, 3),
        Fp.fromU64(&fr, 1),
        Fp.fromU64(&fr, 4),
        Fp.fromU64(&fr, 1),
        Fp.fromU64(&fr, 5),
    ];
    let poly = try DensePolynomial.fromCoefficientsSlice(alloc, &fr, coeffs[0..5]);
    defer poly.deinit(alloc);

    let evals = try dom.fft(alloc, coeffs[0..5]);
    defer alloc.free(evals);

    // Check FFT matches direct Horner evaluation at every domain element
    let i: usize = 0;
    while (i < 8) {
        let pt = dom.element(i);
        expect(evals[i].eq(poly.evaluate(pt))).toBe(true);
        i += 1;
    }

    // IFFT roundtrip
    let back = try dom.ifft(alloc, evals);
    defer alloc.free(back);
    i = 0;
    while (i < 5) {
        expect(back[i].eq(coeffs[i])).toBe(true);
        i += 1;
    }
    expect(back[5].isZero()).toBe(true);

    // Lagrange basis evaluation at arbitrary tau = 12345
    let tau = Fp.fromU64(&fr, 12345);
    let ev_obj = try Evaluations.fromSliceAndDomain(alloc, evals, dom);
    defer ev_obj.deinit(alloc);
    let lag_val = try ev_obj.evaluateAt(alloc, tau);
    expect(lag_val.eq(poly.evaluate(tau))).toBe(true);

    // Coset domain roundtrip
    let coset = try dom.getCoset(Fp.fromU64(&fr, 7));
    let cevals = try coset.fft(alloc, coeffs[0..5]);
    defer alloc.free(cevals);
    expect(cevals[0].eq(poly.evaluate(coset.element(0)))).toBe(true);
    let cback = try coset.ifft(alloc, cevals);
    defer alloc.free(cback);
    expect(cback[4].eq(coeffs[4])).toBe(true);

    // Mixed-radix domain of size 6 (= 2 * 3)
    let mdom = try MixedRadixEvaluationDomain.new(&fr, 6, 2);
    expect(mdom.domainSize()).toBe(@as(usize, 6));
    let mevals = try mdom.fft(alloc, coeffs[0..5]);
    defer alloc.free(mevals);
    expect(mevals[1].eq(poly.evaluate(mdom.element(1)))).toBe(true);
    let mback = try mdom.ifft(alloc, mevals);
    defer alloc.free(mback);
    expect(mback[2].eq(coeffs[2])).toBe(true);
});

test("ark-poly: Dense/Sparse Univariate, DivRem, ExtendedGCD, KZG, FRI, Reed-Solomon & Goldilocks NTT", () => {
    const alloc = std.testing.allocator;
    let bn_r = U256.fromLimbs(0x43E1F593F0000001, 0x2833E84879B97091, 0xB85045B68181585D, 0x30644E72E131A029);
    let fr = FpConfig.init(bn_r, 5);

    const a_c = [Fp.fromU64(&fr, 2), Fp.fromU64(&fr, 3), Fp.fromU64(&fr, 5), Fp.fromU64(&fr, 7)];
    const b_c = [Fp.fromU64(&fr, 1), Fp.fromU64(&fr, 2)];
    let pa = try DensePolynomial.fromCoefficientsSlice(alloc, &fr, a_c[0..4]);
    defer pa.deinit(alloc);
    let pb = try DensePolynomial.fromCoefficientsSlice(alloc, &fr, b_c[0..2]);
    defer pb.deinit(alloc);

    let prod_naive = try pa.mulNaive(alloc, pb);
    defer prod_naive.deinit(alloc);
    let prod_fft = try pa.mulFft(alloc, pb);
    defer prod_fft.deinit(alloc);
    expect(prod_naive.eq(prod_fft)).toBe(true);

    // DivRem check: prod = pa * pb => prod / pb == (pa, 0)
    let dr = try prod_naive.divRem(alloc, pb);
    defer dr.deinit(alloc);
    expect(dr.quotient.eq(pa)).toBe(true);
    expect(dr.remainder.isZero()).toBe(true);

    // Extended GCD: a*s + b*t == gcd
    let eg = try extendedGcd(alloc, pa, pb);
    defer eg.deinit(alloc);
    let as_p = try pa.mul(alloc, eg.s);
    defer as_p.deinit(alloc);
    let bt_p = try pb.mul(alloc, eg.t);
    defer bt_p.deinit(alloc);
    let sum_ab = try as_p.add(alloc, bt_p);
    defer sum_ab.deinit(alloc);
    expect(sum_ab.eq(eg.gcd)).toBe(true);

    // KZG single-point opening identity
    let z = Fp.fromU64(&fr, 17);
    let open = try openSinglePoint(alloc, pa, z);
    defer open.deinit(alloc);
    expect(open.verifyAtChallenge(pa, Fp.fromU64(&fr, 99))).toBe(true);

    // FRI evaluation folding matches polynomial folding
    let dom = try Radix2EvaluationDomain.new(&fr, 8);
    let alpha = Fp.fromU64(&fr, 13);
    let pa_evals = try dom.fft(alloc, pa.coeffs);
    defer alloc.free(pa_evals);
    let folded_evals = try friFoldEvaluations(alloc, pa_evals, dom, alpha);
    defer alloc.free(folded_evals);
    let folded_poly = try foldEvenOdd(alloc, pa, alpha);
    defer folded_poly.deinit(alloc);
    expect(folded_evals[1].eq(folded_poly.evaluate(dom.element(1).square()))).toBe(true);

    // Reed-Solomon encode & erasure recovery
    let cw = try reedSolomonEncode(alloc, a_c[0..4], dom);
    defer alloc.free(cw);
    let known_idx: [4]usize = [0, 2, 5, 7];
    const known_val = [cw[0], cw[2], cw[5], cw[7]];
    let recovered = try reedSolomonRecoverFromErasures(alloc, dom, known_idx[0..4], known_val[0..4]);
    defer recovered.deinit(alloc);
    expect(recovered.eq(pa)).toBe(true);

    // Goldilocks fast NTT multiplication: (1 + 2x) * (3 + 4x) = 3 + 10x + 8x^2
    const ga = [Goldilocks.fromU64(1), Goldilocks.fromU64(2)];
    const gb = [Goldilocks.fromU64(3), Goldilocks.fromU64(4)];
    let gp = try goldilocksPolyMul(alloc, ga[0..2], gb[0..2]);
    defer alloc.free(gp);
    expect(gp[0].eq(Goldilocks.fromU64(3))).toBe(true);
    expect(gp[1].eq(Goldilocks.fromU64(10))).toBe(true);
    expect(gp[2].eq(Goldilocks.fromU64(8))).toBe(true);
});

test("ark-poly: Multivariate Sparse & Dense/Sparse Multilinear Extensions + Sumcheck", () => {
    const alloc = std.testing.allocator;
    let p97 = FpConfig.init(U256.fromU64(97), 5);

    // Multivariate polynomial f(x0, x1) = 3*x0^2*x1 + 5*x1 + 2
    const vp1 = [VarPower { var_idx: 0, power: 2 }, VarPower { var_idx: 1, power: 1 }];
    const vp2 = [VarPower { var_idx: 1, power: 1 }];
    let t1 = try SparseTermMV.fromSlice(alloc, vp1[0..2]);
    defer t1.deinit(alloc);
    let t2 = try SparseTermMV.fromSlice(alloc, vp2[0..1]);
    defer t2.deinit(alloc);
    let t3 = try SparseTermMV.constant(alloc);
    defer t3.deinit(alloc);

    const terms = [
        MVTerm { coeff: Fp.fromU64(&p97, 3), term: t1 },
        MVTerm { coeff: Fp.fromU64(&p97, 5), term: t2 },
        MVTerm { coeff: Fp.fromU64(&p97, 2), term: t3 },
    ];
    let mv = try SparsePolynomialMV.fromTermsSlice(alloc, &p97, 2, terms[0..3]);
    defer mv.deinit(alloc);
    expect(mv.degree()).toBe(@as(usize, 3));

    // Evaluate at (x0=2, x1=3): 3*4*3 + 5*3 + 2 = 36 + 15 + 2 = 53
    const pt = [Fp.fromU64(&p97, 2), Fp.fromU64(&p97, 3)];
    let mv_val = try mv.evaluate(pt[0..2]);
    expect(mv_val.eq(Fp.fromU64(&p97, 53))).toBe(true);

    // Dense & Sparse MLEs over {0, 1}^2
    const f_evals = [Fp.fromU64(&p97, 1), Fp.fromU64(&p97, 2), Fp.fromU64(&p97, 3), Fp.fromU64(&p97, 4)];
    const h_evals = [Fp.fromU64(&p97, 5), Fp.fromU64(&p97, 6), Fp.fromU64(&p97, 7), Fp.fromU64(&p97, 8)];
    let f_mle = try DenseMultilinearExtension.fromEvaluationsSlice(alloc, &p97, 2, f_evals[0..4]);
    defer f_mle.deinit(alloc);
    let h_mle = try DenseMultilinearExtension.fromEvaluationsSlice(alloc, &p97, 2, h_evals[0..4]);
    defer h_mle.deinit(alloc);

    // Sumcheck round 1: g(0) + g(1) == <f, h> = 1*5 + 2*6 + 3*7 + 4*8 = 5+12+21+32 = 70
    let ip = try mleInnerProduct(f_mle, h_mle);
    expect(ip.eq(Fp.fromU64(&p97, 70))).toBe(true);
    let round1 = try sumcheckProductRound(f_mle, h_mle);
    expect(round1.sum01().eq(ip)).toBe(true);

    // Sparse MLE matches Dense MLE at arbitrary point
    const sp_entries = [
        SparseMleEntry { index: 1, value: Fp.fromU64(&p97, 4) },
        SparseMleEntry { index: 3, value: Fp.fromU64(&p97, 9) },
    ];
    let sp_mle = try SparseMultilinearExtension.fromEvaluations(alloc, &p97, 2, sp_entries[0..2]);
    defer sp_mle.deinit(alloc);
    let sp_dense = try sp_mle.toDense(alloc);
    defer sp_dense.deinit(alloc);
    const eval_pt = [Fp.fromU64(&p97, 11), Fp.fromU64(&p97, 17)];
    let v_sp = try sp_mle.evaluate(eval_pt[0..2]);
    let v_dn = try sp_dense.evaluate(alloc, eval_pt[0..2]);
    expect(v_sp.eq(v_dn)).toBe(true);
});
