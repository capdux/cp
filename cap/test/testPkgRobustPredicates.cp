// Tests for robust-predicates (npm robust-predicates@3.0.3 1:1 Shewchuk adaptive port)

import { test, expect } from "cap:test";
import {
    epsilon,
    splitter,
    orient2d,
    orient2dfast,
    orient3d,
    orient3dfast,
    incircle,
    incirclefast,
    insphere,
    inspherefast,
    sum,
    scale,
    negate,
    estimate,
} from "../../packages/robust-predicates/src/index.cp";

test("1. robust-predicates — orient2d & orient2dfast (basic + Shewchuk near-collinear)", () => {
    expect(epsilon > 1.0e-16 && epsilon < 1.2e-16).toBe(true);
    expect(splitter).toEqual(134217729.0);

    // Collinear
    expect(orient2d(0.0, 0.0, 1.0, 1.0, 2.0, 2.0)).toEqual(0.0);
    expect(orient2dfast(0.0, 0.0, 1.0, 1.0, 2.0, 2.0)).toEqual(0.0);

    // Counterclockwise / clockwise (matches upstream robust-predicates sign convention)
    expect(orient2d(0.0, 0.0, 0.0, 1.0, 1.0, 0.0) > 0.0).toBe(true);
    expect(orient2d(0.0, 0.0, 1.0, 0.0, 0.0, 1.0) < 0.0).toBe(true);
    expect(orient2dfast(0.0, 0.0, 0.0, 1.0, 1.0, 0.0) > 0.0).toBe(true);
    expect(orient2dfast(0.0, 0.0, 1.0, 0.0, 0.0, 1.0) < 0.0).toBe(true);

    // Near-collinear catastrophic cancellation test (triggers orient2dadapt)
    // Note: ulp(2.0) = 2^-51 ≈ 4.44e-16, so 1e-16 rounds to 2.0 in IEEE 754 f64; use 1e-15 (~2 ulp).
    const p: f64 = 1.0e-15;
    expect(orient2d(0.0, 0.0, 1.0, 1.0, 2.0, 2.0 + p) < 0.0).toBe(true);
    expect(orient2d(0.0, 0.0, 1.0, 1.0, 2.0, 2.0 - p) > 0.0).toBe(true);
    expect(orient2d(0.5, 0.5, 12.0, 12.0, 24.0, 24.0)).toEqual(0.0);
});

test("2. robust-predicates — orient3d & orient3dfast (coplanar, above, below & adaptive)", () => {
    // Coplanar in z=0
    expect(orient3d(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 0.0)).toEqual(0.0);
    expect(orient3dfast(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 0.0)).toEqual(0.0);

    // Point d above vs below plane
    expect(orient3d(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0) < 0.0).toBe(true);
    expect(orient3d(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, -1.0) > 0.0).toBe(true);

    // Tiny perturbation triggering orient3dadapt
    const eps = 1.0e-16;
    expect(orient3d(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, eps) < 0.0).toBe(true);
    expect(orient3d(0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, -eps) > 0.0).toBe(true);
});

test("3. robust-predicates — incircle & incirclefast (inside, outside, cocircular & adaptive)", () => {
    // Unit circle points: (1,0), (0,1), (-1,0) in CCW order
    // Cocircular point: (0,-1)
    expect(incircle(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, -1.0)).toEqual(0.0);
    expect(incirclefast(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, -1.0)).toEqual(0.0);

    // Inside circle: (0, 0)
    expect(incircle(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0) > 0.0).toBe(true);
    expect(incirclefast(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0) > 0.0).toBe(true);

    // Outside circle: (2, 0)
    expect(incircle(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 2.0, 0.0) < 0.0).toBe(true);
    expect(incirclefast(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 2.0, 0.0) < 0.0).toBe(true);

    // Near-cocircular perturbation triggering incircleadapt
    expect(incircle(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, -1.0 + 1.0e-15) > 0.0).toBe(true);
    expect(incircle(1.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, -1.0 - 1.0e-15) < 0.0).toBe(true);
});

test("4. robust-predicates — insphere & inspherefast (inside, outside, cospherical & adaptive)", () => {
    // Unit sphere points: a=(1,0,0), b=(0,1,0), c=(0,0,1), d=(-1,0,0)
    // Cospherical point: e=(0,-1,0)
    expect(insphere(1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0, -1.0, 0.0)).toEqual(0.0);
    expect(inspherefast(1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0, -1.0, 0.0)).toEqual(0.0);

    // Origin (0,0,0) vs outside (3,0,0) have opposite signs
    const s_in = insphere(1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0, 0.0, 0.0);
    const s_out = insphere(1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 3.0, 0.0, 0.0);
    expect(s_in * s_out < 0.0).toBe(true);

    // Near-cospherical perturbation triggering insphereadapt
    const p_in = insphere(1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0, -1.0 + 1.0e-15, 0.0);
    const p_out = insphere(1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, -1.0, 0.0, 0.0, 0.0, -1.0 - 1.0e-15, 0.0);
    expect(p_in * p_out < 0.0).toBe(true);
});

test("5. robust-predicates — expansion arithmetic helpers (sum, scale, negate, estimate)", () => {
    const e: [1]f64 = [1.0];
    const f: [1]f64 = [1.0e-20];
    let h: [2]f64 = [0.0; 2];
    const hlen = sum(1, e[0..1], 1, f[0..1], h[0..2]);
    expect(hlen).toEqual(2);
    expect(estimate(hlen, h[0..2])).toEqual(1.0);

    let s: [4]f64 = [0.0; 4];
    const slen = scale(hlen, h[0..2], 2.0, s[0..4]);
    expect(estimate(slen, s[0..4])).toEqual(2.0);

    const nlen = negate(slen, s[0..4]);
    expect(estimate(nlen, s[0..4])).toEqual(-2.0);
});
