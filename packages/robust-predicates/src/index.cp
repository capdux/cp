// Source: npm/robust-predicates@3.0.3 (https://github.com/mourner/robust-predicates, Unlicense) | Upstream LOC: 2317 -> CP LOC: 2641 (114.0%)

// ============================================================================
// Adaptive floating-point expansion arithmetic (from esm/util.js)
// ============================================================================

pub const epsilon: f64 = 1.1102230246251565e-16;
pub const splitter: f64 = 134217729.0;
pub const resulterrbound: f64 = (3.0 + 8.0 * epsilon) * epsilon;

fn fabs(x: f64) -> f64 {
    if (x < 0.0) {
        return -x;
    }
    return x;
}

struct FinPair {
    cur: []f64,
    alt: []f64,
}

fn finadd(pair: *FinPair, finlen: usize, alen: usize, a: []const f64) -> usize {
    const nextLen = sum(finlen, pair.cur, alen, a, pair.alt);
    const tmp = pair.cur;
    pair.cur = pair.alt;
    pair.alt = tmp;
    return nextLen;
}

/// Shewchuk's `fast_expansion_sum_zeroelim` routine.
/// Sums two non-overlapping expansions `e[0..elen]` and `f[0..flen]` into `h`,
/// eliminating zero components and returning the length of `h`.
pub fn sum(elen: usize, e: []const f64, flen: usize, f: []const f64, h: []f64) -> usize {
    let Q: f64 = 0.0;
    let Qnew: f64 = 0.0;
    let hh: f64 = 0.0;
    let bvirt: f64 = 0.0;
    let enow: f64 = e[0];
    let fnow: f64 = f[0];
    let eindex: usize = 0;
    let findex: usize = 0;

    if ((fnow > enow) == (fnow > -enow)) {
        Q = enow;
        eindex += 1;
        if (eindex < elen) {
            enow = e[eindex];
        }
    } else {
        Q = fnow;
        findex += 1;
        if (findex < flen) {
            fnow = f[findex];
        }
    }

    let hindex: usize = 0;
    if (eindex < elen && findex < flen) {
        if ((fnow > enow) == (fnow > -enow)) {
            Qnew = enow + Q;
            hh = Q - (Qnew - enow);
            eindex += 1;
            if (eindex < elen) {
                enow = e[eindex];
            }
        } else {
            Qnew = fnow + Q;
            hh = Q - (Qnew - fnow);
            findex += 1;
            if (findex < flen) {
                fnow = f[findex];
            }
        }
        Q = Qnew;
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }
        while (eindex < elen && findex < flen) {
            if ((fnow > enow) == (fnow > -enow)) {
                Qnew = Q + enow;
                bvirt = Qnew - Q;
                hh = Q - (Qnew - bvirt) + (enow - bvirt);
                eindex += 1;
                if (eindex < elen) {
                    enow = e[eindex];
                }
            } else {
                Qnew = Q + fnow;
                bvirt = Qnew - Q;
                hh = Q - (Qnew - bvirt) + (fnow - bvirt);
                findex += 1;
                if (findex < flen) {
                    fnow = f[findex];
                }
            }
            Q = Qnew;
            if (hh != 0.0) {
                h[hindex] = hh;
                hindex += 1;
            }
        }
    }
    while (eindex < elen) {
        Qnew = Q + enow;
        bvirt = Qnew - Q;
        hh = Q - (Qnew - bvirt) + (enow - bvirt);
        eindex += 1;
        if (eindex < elen) {
            enow = e[eindex];
        }
        Q = Qnew;
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }
    }
    while (findex < flen) {
        Qnew = Q + fnow;
        bvirt = Qnew - Q;
        hh = Q - (Qnew - bvirt) + (fnow - bvirt);
        findex += 1;
        if (findex < flen) {
            fnow = f[findex];
        }
        Q = Qnew;
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }
    }
    if (Q != 0.0 || hindex == 0) {
        h[hindex] = Q;
        hindex += 1;
    }
    return hindex;
}

/// Sums three expansions `a`, `b`, `c` using `tmp` as scratch buffer into `out`.
pub fn sumThree(
    alen: usize, a: []const f64,
    blen: usize, b: []const f64,
    clen: usize, c: []const f64,
    tmp: []f64, out: []f64,
) -> usize {
    return sum(sum(alen, a, blen, b, tmp), tmp, clen, c, out);
}

/// Shewchuk's `scale_expansion_zeroelim` routine.
/// Multiplies an expansion `e[0..elen]` by a scalar `b`, eliminating zero components.
pub fn scale(elen: usize, e: []const f64, b: f64, h: []f64) -> usize {
    let Q: f64 = 0.0;
    let sum_val: f64 = 0.0;
    let hh: f64 = 0.0;
    let product1: f64 = 0.0;
    let product0: f64 = 0.0;
    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;

    c = splitter * b;
    bhi = c - (c - b);
    blo = b - bhi;
    let enow: f64 = e[0];
    Q = enow * b;
    c = splitter * enow;
    ahi = c - (c - enow);
    alo = enow - ahi;
    hh = alo * blo - (Q - ahi * bhi - alo * bhi - ahi * blo);
    let hindex: usize = 0;
    if (hh != 0.0) {
        h[hindex] = hh;
        hindex += 1;
    }
    let i: usize = 1;
    while (i < elen) {
        enow = e[i];
        product1 = enow * b;
        c = splitter * enow;
        ahi = c - (c - enow);
        alo = enow - ahi;
        product0 = alo * blo - (product1 - ahi * bhi - alo * bhi - ahi * blo);
        sum_val = Q + product0;
        bvirt = sum_val - Q;
        hh = Q - (sum_val - bvirt) + (product0 - bvirt);
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }
        Q = product1 + sum_val;
        hh = sum_val - (Q - product1);
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }
        i += 1;
    }
    if (Q != 0.0 || hindex == 0) {
        h[hindex] = Q;
        hindex += 1;
    }
    return hindex;
}

/// Negates all components of expansion `e[0..elen]` in place and returns `elen`.
pub fn negate(elen: usize, e: []f64) -> usize {
    let i: usize = 0;
    while (i < elen) {
        e[i] = -e[i];
        i += 1;
    }
    return elen;
}

/// Produces a one-word estimate of an expansion's value.
pub fn estimate(elen: usize, e: []const f64) -> f64 {
    let Q: f64 = e[0];
    let i: usize = 1;
    while (i < elen) {
        Q += e[i];
        i += 1;
    }
    return Q;
}

// ============================================================================
// orient2d & orient2dfast (from esm/orient2d.js)
// ============================================================================

const ccwerrboundA: f64 = (3.0 + 16.0 * epsilon) * epsilon;
const ccwerrboundB: f64 = (2.0 + 12.0 * epsilon) * epsilon;
const ccwerrboundC: f64 = (9.0 + 64.0 * epsilon) * epsilon * epsilon;

fn orient2dadapt(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64, detsum: f64) -> f64 {
    let B: [4]f64 = [0.0; 4];
    let C1: [8]f64 = [0.0; 8];
    let C2: [12]f64 = [0.0; 12];
    let D: [16]f64 = [0.0; 16];
    let u: [4]f64 = [0.0; 4];

    let acxtail: f64 = 0.0;
    let acytail: f64 = 0.0;
    let bcxtail: f64 = 0.0;
    let bcytail: f64 = 0.0;
    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;
    let _i: f64 = 0.0;
    let _j: f64 = 0.0;
    let _0: f64 = 0.0;
    let s1: f64 = 0.0;
    let s0: f64 = 0.0;
    let t1: f64 = 0.0;
    let t0: f64 = 0.0;
    let u3_val: f64 = 0.0;

    const acx = ax - cx;
    const bcx = bx - cx;
    const acy = ay - cy;
    const bcy = by - cy;

    s1 = acx * bcy;
    c = splitter * acx;
    ahi = c - (c - acx);
    alo = acx - ahi;
    c = splitter * bcy;
    bhi = c - (c - bcy);
    blo = bcy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = acy * bcx;
    c = splitter * acy;
    ahi = c - (c - acy);
    alo = acy - ahi;
    c = splitter * bcx;
    bhi = c - (c - bcx);
    blo = bcx - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    B[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    B[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    B[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    B[3] = u3_val;

    let det = estimate(4, B[0..4]);
    let errbound = ccwerrboundB * detsum;
    if (det >= errbound || -det >= errbound) {
        return det;
    }

    bvirt = ax - acx;
    acxtail = ax - (acx + bvirt) + (bvirt - cx);
    bvirt = bx - bcx;
    bcxtail = bx - (bcx + bvirt) + (bvirt - cx);
    bvirt = ay - acy;
    acytail = ay - (acy + bvirt) + (bvirt - cy);
    bvirt = by - bcy;
    bcytail = by - (bcy + bvirt) + (bvirt - cy);

    if (acxtail == 0 && acytail == 0 && bcxtail == 0 && bcytail == 0) {
        return det;
    }

    errbound = ccwerrboundC * detsum + resulterrbound * fabs(det);
    det += (acx * bcytail + bcy * acxtail) - (acy * bcxtail + bcx * acytail);
    if (det >= errbound || -det >= errbound) {
        return det;
    }

    s1 = acxtail * bcy;
    c = splitter * acxtail;
    ahi = c - (c - acxtail);
    alo = acxtail - ahi;
    c = splitter * bcy;
    bhi = c - (c - bcy);
    blo = bcy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = acytail * bcx;
    c = splitter * acytail;
    ahi = c - (c - acytail);
    alo = acytail - ahi;
    c = splitter * bcx;
    bhi = c - (c - bcx);
    blo = bcx - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    u[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    u[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    u[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    u[3] = u3_val;
    const C1len = sum(4, B[0..4], 4, u[0..4], C1[0..8]);

    s1 = acx * bcytail;
    c = splitter * acx;
    ahi = c - (c - acx);
    alo = acx - ahi;
    c = splitter * bcytail;
    bhi = c - (c - bcytail);
    blo = bcytail - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = acy * bcxtail;
    c = splitter * acy;
    ahi = c - (c - acy);
    alo = acy - ahi;
    c = splitter * bcxtail;
    bhi = c - (c - bcxtail);
    blo = bcxtail - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    u[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    u[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    u[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    u[3] = u3_val;
    const C2len = sum(C1len, C1[0..8], 4, u[0..4], C2[0..12]);

    s1 = acxtail * bcytail;
    c = splitter * acxtail;
    ahi = c - (c - acxtail);
    alo = acxtail - ahi;
    c = splitter * bcytail;
    bhi = c - (c - bcytail);
    blo = bcytail - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = acytail * bcxtail;
    c = splitter * acytail;
    ahi = c - (c - acytail);
    alo = acytail - ahi;
    c = splitter * bcxtail;
    bhi = c - (c - bcxtail);
    blo = bcxtail - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    u[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    u[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    u[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    u[3] = u3_val;
    const Dlen = sum(C2len, C2[0..12], 4, u[0..4], D[0..16]);

    return D[Dlen - 1];
}

/// Adaptive exact 2D orientation test.
///
/// Returns a positive value if the points `a`, `b`, and `c` occur in counterclockwise order
/// (`c` lies to the left of the directed line defined by points `a` and `b`),
/// a negative value if they occur in clockwise order, or zero if they are collinear.
pub fn orient2d(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64) -> f64 {
    const detleft = (ay - cy) * (bx - cx);
    const detright = (ax - cx) * (by - cy);
    const det = detleft - detright;

    const detsum = fabs(detleft + detright);
    if (fabs(det) >= ccwerrboundA * detsum) {
        return det;
    }

    return -orient2dadapt(ax, ay, bx, by, cx, cy, detsum);
}

/// Approximate (fast, non-robust) 2D orientation test.
pub fn orient2dfast(ax: f64, ay: f64, bx: f64, by: f64, cx: f64, cy: f64) -> f64 {
    return (ay - cy) * (bx - cx) - (ax - cx) * (by - cy);
}

// ============================================================================
// orient3d & orient3dfast (from esm/orient3d.js)
// ============================================================================

const o3derrboundA: f64 = (7.0 + 56.0 * epsilon) * epsilon;
const o3derrboundB: f64 = (3.0 + 28.0 * epsilon) * epsilon;
const o3derrboundC: f64 = (26.0 + 288.0 * epsilon) * epsilon * epsilon;

fn tailinit(xtail: f64, ytail: f64, ax: f64, ay: f64, bx: f64, by: f64, a: []f64, b: []f64) -> usize {
    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;
    let _i: f64 = 0.0;
    let _j: f64 = 0.0;
    let _k: f64 = 0.0;
    let _0: f64 = 0.0;
    let s1: f64 = 0.0;
    let s0: f64 = 0.0;
    let t1: f64 = 0.0;
    let t0: f64 = 0.0;
    let u3_val: f64 = 0.0;
    let neg_val: f64 = 0.0;
    if (xtail == 0) {
        if (ytail == 0) {
            a[0] = 0;
            b[0] = 0;
            return 1;
        }
        neg_val = -ytail;
        s1 = neg_val * ax;
        c = splitter * neg_val;
        ahi = c - (c - neg_val);
        alo = neg_val - ahi;
        c = splitter * ax;
        bhi = c - (c - ax);
        blo = ax - bhi;
        a[0] = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
        a[1] = s1;
        s1 = ytail * bx;
        c = splitter * ytail;
        ahi = c - (c - ytail);
        alo = ytail - ahi;
        c = splitter * bx;
        bhi = c - (c - bx);
        blo = bx - bhi;
        b[0] = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
        b[1] = s1;
        return 2;
    }
    if (ytail == 0) {
        s1 = xtail * ay;
        c = splitter * xtail;
        ahi = c - (c - xtail);
        alo = xtail - ahi;
        c = splitter * ay;
        bhi = c - (c - ay);
        blo = ay - bhi;
        a[0] = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
        a[1] = s1;
        neg_val = -xtail;
        s1 = neg_val * by;
        c = splitter * neg_val;
        ahi = c - (c - neg_val);
        alo = neg_val - ahi;
        c = splitter * by;
        bhi = c - (c - by);
        blo = by - bhi;
        b[0] = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
        b[1] = s1;
        return 2;
    }
    s1 = xtail * ay;
    c = splitter * xtail;
    ahi = c - (c - xtail);
    alo = xtail - ahi;
    c = splitter * ay;
    bhi = c - (c - ay);
    blo = ay - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = ytail * ax;
    c = splitter * ytail;
    ahi = c - (c - ytail);
    alo = ytail - ahi;
    c = splitter * ax;
    bhi = c - (c - ax);
    blo = ax - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    a[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    a[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    a[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    a[3] = u3_val;
    s1 = ytail * bx;
    c = splitter * ytail;
    ahi = c - (c - ytail);
    alo = ytail - ahi;
    c = splitter * bx;
    bhi = c - (c - bx);
    blo = bx - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = xtail * by;
    c = splitter * xtail;
    ahi = c - (c - xtail);
    alo = xtail - ahi;
    c = splitter * by;
    bhi = c - (c - by);
    blo = by - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    b[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    b[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    b[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    b[3] = u3_val;
    return 4;
}

fn tailadd(pair: *FinPair, finlen_in: usize, a: f64, b: f64, k: f64, z: f64) -> usize {
    let finlen: usize = finlen_in;
    let u: [4]f64 = [0.0; 4];
    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;
    let _i: f64 = 0.0;
    let _j: f64 = 0.0;
    let _k: f64 = 0.0;
    let _0: f64 = 0.0;
    let s1: f64 = 0.0;
    let s0: f64 = 0.0;
    let u3_val: f64 = 0.0;
    s1 = a * b;
    c = splitter * a;
    ahi = c - (c - a);
    alo = a - ahi;
    c = splitter * b;
    bhi = c - (c - b);
    blo = b - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    c = splitter * k;
    bhi = c - (c - k);
    blo = k - bhi;
    _i = s0 * k;
    c = splitter * s0;
    ahi = c - (c - s0);
    alo = s0 - ahi;
    u[0] = alo * blo - (_i - ahi * bhi - alo * bhi - ahi * blo);
    _j = s1 * k;
    c = splitter * s1;
    ahi = c - (c - s1);
    alo = s1 - ahi;
    _0 = alo * blo - (_j - ahi * bhi - alo * bhi - ahi * blo);
    _k = _i + _0;
    bvirt = _k - _i;
    u[1] = _i - (_k - bvirt) + (_0 - bvirt);
    u3_val = _j + _k;
    u[2] = _k - (u3_val - _j);
    u[3] = u3_val;
    finlen = finadd(pair, finlen, 4, u[0..4]);
    if (z != 0) {
        c = splitter * z;
        bhi = c - (c - z);
        blo = z - bhi;
        _i = s0 * z;
        c = splitter * s0;
        ahi = c - (c - s0);
        alo = s0 - ahi;
        u[0] = alo * blo - (_i - ahi * bhi - alo * bhi - ahi * blo);
        _j = s1 * z;
        c = splitter * s1;
        ahi = c - (c - s1);
        alo = s1 - ahi;
        _0 = alo * blo - (_j - ahi * bhi - alo * bhi - ahi * blo);
        _k = _i + _0;
        bvirt = _k - _i;
        u[1] = _i - (_k - bvirt) + (_0 - bvirt);
        u3_val = _j + _k;
        u[2] = _k - (u3_val - _j);
        u[3] = u3_val;
        finlen = finadd(pair, finlen, 4, u[0..4]);
    }
    return finlen;
}

fn orient3dadapt(
    ax: f64, ay: f64, az: f64,
    bx: f64, by: f64, bz: f64,
    cx: f64, cy: f64, cz: f64,
    dx: f64, dy: f64, dz: f64,
    permanent: f64,
) -> f64 {
    let bc: [4]f64 = [0.0; 4];
    let ca: [4]f64 = [0.0; 4];
    let ab: [4]f64 = [0.0; 4];
    let at_b: [4]f64 = [0.0; 4];
    let at_c: [4]f64 = [0.0; 4];
    let bt_c: [4]f64 = [0.0; 4];
    let bt_a: [4]f64 = [0.0; 4];
    let ct_a: [4]f64 = [0.0; 4];
    let ct_b: [4]f64 = [0.0; 4];
    let bct: [8]f64 = [0.0; 8];
    let cat: [8]f64 = [0.0; 8];
    let abt: [8]f64 = [0.0; 8];
    let _8: [8]f64 = [0.0; 8];
    let _8b: [8]f64 = [0.0; 8];
    let _16: [16]f64 = [0.0; 16];
    let _12: [12]f64 = [0.0; 12];
    let fin_buf: [192]f64 = [0.0; 192];
    let fin2_buf: [192]f64 = [0.0; 192];
    let pair = FinPair { cur: fin_buf[0..192], alt: fin2_buf[0..192] };

    let finlen: usize = 0;
    let adxtail: f64 = 0.0;
    let bdxtail: f64 = 0.0;
    let cdxtail: f64 = 0.0;
    let adytail: f64 = 0.0;
    let bdytail: f64 = 0.0;
    let cdytail: f64 = 0.0;
    let adztail: f64 = 0.0;
    let bdztail: f64 = 0.0;
    let cdztail: f64 = 0.0;
    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;
    let _i: f64 = 0.0;
    let _j: f64 = 0.0;
    let _k: f64 = 0.0;
    let _0: f64 = 0.0;
    let s1: f64 = 0.0;
    let s0: f64 = 0.0;
    let t1: f64 = 0.0;
    let t0: f64 = 0.0;
    let u3_val: f64 = 0.0;

    const adx = ax - dx;
    const bdx = bx - dx;
    const cdx = cx - dx;
    const ady = ay - dy;
    const bdy = by - dy;
    const cdy = cy - dy;
    const adz = az - dz;
    const bdz = bz - dz;
    const cdz = cz - dz;

    s1 = bdx * cdy;
    c = splitter * bdx;
    ahi = c - (c - bdx);
    alo = bdx - ahi;
    c = splitter * cdy;
    bhi = c - (c - cdy);
    blo = cdy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = cdx * bdy;
    c = splitter * cdx;
    ahi = c - (c - cdx);
    alo = cdx - ahi;
    c = splitter * bdy;
    bhi = c - (c - bdy);
    blo = bdy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    bc[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    bc[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    bc[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    bc[3] = u3_val;
    s1 = cdx * ady;
    c = splitter * cdx;
    ahi = c - (c - cdx);
    alo = cdx - ahi;
    c = splitter * ady;
    bhi = c - (c - ady);
    blo = ady - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = adx * cdy;
    c = splitter * adx;
    ahi = c - (c - adx);
    alo = adx - ahi;
    c = splitter * cdy;
    bhi = c - (c - cdy);
    blo = cdy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ca[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ca[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ca[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ca[3] = u3_val;
    s1 = adx * bdy;
    c = splitter * adx;
    ahi = c - (c - adx);
    alo = adx - ahi;
    c = splitter * bdy;
    bhi = c - (c - bdy);
    blo = bdy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = bdx * ady;
    c = splitter * bdx;
    ahi = c - (c - bdx);
    alo = bdx - ahi;
    c = splitter * ady;
    bhi = c - (c - ady);
    blo = ady - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ab[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ab[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ab[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ab[3] = u3_val;

    finlen = sum(
        sum(
            scale(4, bc[0..4], adz, _8[0..8]), _8[0..8],
            scale(4, ca[0..4], bdz, _8b[0..8]), _8b[0..8], _16[0..16]), _16[0..16],
        scale(4, ab[0..4], cdz, _8[0..8]), _8[0..8], pair.cur);

    let det = estimate(finlen, pair.cur);
    let errbound = o3derrboundB * permanent;
    if (det >= errbound || -det >= errbound) {
        return det;
    }

    bvirt = ax - adx;
    adxtail = ax - (adx + bvirt) + (bvirt - dx);
    bvirt = bx - bdx;
    bdxtail = bx - (bdx + bvirt) + (bvirt - dx);
    bvirt = cx - cdx;
    cdxtail = cx - (cdx + bvirt) + (bvirt - dx);
    bvirt = ay - ady;
    adytail = ay - (ady + bvirt) + (bvirt - dy);
    bvirt = by - bdy;
    bdytail = by - (bdy + bvirt) + (bvirt - dy);
    bvirt = cy - cdy;
    cdytail = cy - (cdy + bvirt) + (bvirt - dy);
    bvirt = az - adz;
    adztail = az - (adz + bvirt) + (bvirt - dz);
    bvirt = bz - bdz;
    bdztail = bz - (bdz + bvirt) + (bvirt - dz);
    bvirt = cz - cdz;
    cdztail = cz - (cdz + bvirt) + (bvirt - dz);

    if (adxtail == 0 && bdxtail == 0 && cdxtail == 0 &&
        adytail == 0 && bdytail == 0 && cdytail == 0 &&
        adztail == 0 && bdztail == 0 && cdztail == 0) {
        return det;
    }

    errbound = o3derrboundC * permanent + resulterrbound * fabs(det);
    det +=
        adz * (bdx * cdytail + cdy * bdxtail - (bdy * cdxtail + cdx * bdytail)) + adztail * (bdx * cdy - bdy * cdx) +
        bdz * (cdx * adytail + ady * cdxtail - (cdy * adxtail + adx * cdytail)) + bdztail * (cdx * ady - cdy * adx) +
        cdz * (adx * bdytail + bdy * adxtail - (ady * bdxtail + bdx * adytail)) + cdztail * (adx * bdy - ady * bdx);
    if (det >= errbound || -det >= errbound) {
        return det;
    }

    const at_len = tailinit(adxtail, adytail, bdx, bdy, cdx, cdy, at_b[0..4], at_c[0..4]);
    const bt_len = tailinit(bdxtail, bdytail, cdx, cdy, adx, ady, bt_c[0..4], bt_a[0..4]);
    const ct_len = tailinit(cdxtail, cdytail, adx, ady, bdx, bdy, ct_a[0..4], ct_b[0..4]);

    const bctlen = sum(bt_len, bt_c[0..4], ct_len, ct_b[0..4], bct[0..8]);
    finlen = finadd(&pair, finlen, scale(bctlen, bct[0..8], adz, _16[0..16]), _16[0..16]);

    const catlen = sum(ct_len, ct_a[0..4], at_len, at_c[0..4], cat[0..8]);
    finlen = finadd(&pair, finlen, scale(catlen, cat[0..8], bdz, _16[0..16]), _16[0..16]);

    const abtlen = sum(at_len, at_b[0..4], bt_len, bt_a[0..4], abt[0..8]);
    finlen = finadd(&pair, finlen, scale(abtlen, abt[0..8], cdz, _16[0..16]), _16[0..16]);

    if (adztail != 0) {
        finlen = finadd(&pair, finlen, scale(4, bc[0..4], adztail, _12[0..12]), _12[0..12]);
        finlen = finadd(&pair, finlen, scale(bctlen, bct[0..8], adztail, _16[0..16]), _16[0..16]);
    }
    if (bdztail != 0) {
        finlen = finadd(&pair, finlen, scale(4, ca[0..4], bdztail, _12[0..12]), _12[0..12]);
        finlen = finadd(&pair, finlen, scale(catlen, cat[0..8], bdztail, _16[0..16]), _16[0..16]);
    }
    if (cdztail != 0) {
        finlen = finadd(&pair, finlen, scale(4, ab[0..4], cdztail, _12[0..12]), _12[0..12]);
        finlen = finadd(&pair, finlen, scale(abtlen, abt[0..8], cdztail, _16[0..16]), _16[0..16]);
    }

    if (adxtail != 0) {
        if (bdytail != 0) {
            finlen = tailadd(&pair, finlen, adxtail, bdytail, cdz, cdztail);
        }
        if (cdytail != 0) {
            finlen = tailadd(&pair, finlen, -adxtail, cdytail, bdz, bdztail);
        }
    }
    if (bdxtail != 0) {
        if (cdytail != 0) {
            finlen = tailadd(&pair, finlen, bdxtail, cdytail, adz, adztail);
        }
        if (adytail != 0) {
            finlen = tailadd(&pair, finlen, -bdxtail, adytail, cdz, cdztail);
        }
    }
    if (cdxtail != 0) {
        if (adytail != 0) {
            finlen = tailadd(&pair, finlen, cdxtail, adytail, bdz, bdztail);
        }
        if (bdytail != 0) {
            finlen = tailadd(&pair, finlen, -cdxtail, bdytail, adz, adztail);
        }
    }

    return pair.cur[finlen - 1];
}

/// Adaptive exact 3D orientation test.
///
/// Returns a positive value if point `d` lies below the plane passing through `a`, `b`, and `c`
/// (viewed from above so `a`, `b`, `c` appear counterclockwise), a negative value if `d` lies above,
/// or zero if the four points are coplanar.
pub fn orient3d(
    ax: f64, ay: f64, az: f64,
    bx: f64, by: f64, bz: f64,
    cx: f64, cy: f64, cz: f64,
    dx: f64, dy: f64, dz: f64,
) -> f64 {
    const adx = ax - dx;
    const bdx = bx - dx;
    const cdx = cx - dx;
    const ady = ay - dy;
    const bdy = by - dy;
    const cdy = cy - dy;
    const adz = az - dz;
    const bdz = bz - dz;
    const cdz = cz - dz;

    const bdxcdy = bdx * cdy;
    const cdxbdy = cdx * bdy;

    const cdxady = cdx * ady;
    const adxcdy = adx * cdy;

    const adxbdy = adx * bdy;
    const bdxady = bdx * ady;

    const det =
        adz * (bdxcdy - cdxbdy) +
        bdz * (cdxady - adxcdy) +
        cdz * (adxbdy - bdxady);

    const permanent =
        (fabs(bdxcdy) + fabs(cdxbdy)) * fabs(adz) +
        (fabs(cdxady) + fabs(adxcdy)) * fabs(bdz) +
        (fabs(adxbdy) + fabs(bdxady)) * fabs(cdz);

    const errbound = o3derrboundA * permanent;
    if (det > errbound || -det > errbound) {
        return det;
    }

    return orient3dadapt(ax, ay, az, bx, by, bz, cx, cy, cz, dx, dy, dz, permanent);
}

/// Approximate (fast, non-robust) 3D orientation test.
pub fn orient3dfast(
    ax: f64, ay: f64, az: f64,
    bx: f64, by: f64, bz: f64,
    cx: f64, cy: f64, cz: f64,
    dx: f64, dy: f64, dz: f64,
) -> f64 {
    const adx = ax - dx;
    const bdx = bx - dx;
    const cdx = cx - dx;
    const ady = ay - dy;
    const bdy = by - dy;
    const cdy = cy - dy;
    const adz = az - dz;
    const bdz = bz - dz;
    const cdz = cz - dz;

    return adx * (bdy * cdz - bdz * cdy) +
        bdx * (cdy * adz - cdz * ady) +
        cdx * (ady * bdz - adz * bdy);
}

// ============================================================================
// incircle & incirclefast (from esm/incircle.js)
// ============================================================================

const iccerrboundA: f64 = (10.0 + 96.0 * epsilon) * epsilon;
const iccerrboundB: f64 = (4.0 + 48.0 * epsilon) * epsilon;
const iccerrboundC: f64 = (44.0 + 576.0 * epsilon) * epsilon * epsilon;

fn incircleadapt(
    ax: f64, ay: f64,
    bx: f64, by: f64,
    cx: f64, cy: f64,
    dx: f64, dy: f64,
    permanent: f64,
) -> f64 {
    let bc: [4]f64 = [0.0; 4];
    let ca: [4]f64 = [0.0; 4];
    let ab: [4]f64 = [0.0; 4];
    let aa: [4]f64 = [0.0; 4];
    let bb: [4]f64 = [0.0; 4];
    let cc: [4]f64 = [0.0; 4];
    let u: [4]f64 = [0.0; 4];
    let v: [4]f64 = [0.0; 4];
    let axtbc: [8]f64 = [0.0; 8];
    let aytbc: [8]f64 = [0.0; 8];
    let bxtca: [8]f64 = [0.0; 8];
    let bytca: [8]f64 = [0.0; 8];
    let cxtab: [8]f64 = [0.0; 8];
    let cytab: [8]f64 = [0.0; 8];
    let abt: [8]f64 = [0.0; 8];
    let bct: [8]f64 = [0.0; 8];
    let cat: [8]f64 = [0.0; 8];
    let abtt: [4]f64 = [0.0; 4];
    let bctt: [4]f64 = [0.0; 4];
    let catt: [4]f64 = [0.0; 4];
    let _8: [8]f64 = [0.0; 8];
    let _16: [16]f64 = [0.0; 16];
    let _16b: [16]f64 = [0.0; 16];
    let _16c: [16]f64 = [0.0; 16];
    let _32: [32]f64 = [0.0; 32];
    let _32b: [32]f64 = [0.0; 32];
    let _48: [48]f64 = [0.0; 48];
    let _64: [64]f64 = [0.0; 64];
    let fin_buf: [1152]f64 = [0.0; 1152];
    let fin2_buf: [1152]f64 = [0.0; 1152];
    let pair = FinPair { cur: fin_buf[0..1152], alt: fin2_buf[0..1152] };

    let finlen: usize = 0;
    let adxtail: f64 = 0.0;
    let bdxtail: f64 = 0.0;
    let cdxtail: f64 = 0.0;
    let adytail: f64 = 0.0;
    let bdytail: f64 = 0.0;
    let cdytail: f64 = 0.0;
    let axtbclen: usize = 0;
    let aytbclen: usize = 0;
    let bxtcalen: usize = 0;
    let bytcalen: usize = 0;
    let cxtablen: usize = 0;
    let cytablen: usize = 0;
    let abtlen: usize = 0;
    let bctlen: usize = 0;
    let catlen: usize = 0;
    let abttlen: usize = 0;
    let bcttlen: usize = 0;
    let cattlen: usize = 0;
    let n1: f64 = 0.0;
    let n0: f64 = 0.0;

    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;
    let _i: f64 = 0.0;
    let _j: f64 = 0.0;
    let _0: f64 = 0.0;
    let s1: f64 = 0.0;
    let s0: f64 = 0.0;
    let t1: f64 = 0.0;
    let t0: f64 = 0.0;
    let u3_val: f64 = 0.0;

    const adx = ax - dx;
    const bdx = bx - dx;
    const cdx = cx - dx;
    const ady = ay - dy;
    const bdy = by - dy;
    const cdy = cy - dy;

    s1 = bdx * cdy;
    c = splitter * bdx;
    ahi = c - (c - bdx);
    alo = bdx - ahi;
    c = splitter * cdy;
    bhi = c - (c - cdy);
    blo = cdy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = cdx * bdy;
    c = splitter * cdx;
    ahi = c - (c - cdx);
    alo = cdx - ahi;
    c = splitter * bdy;
    bhi = c - (c - bdy);
    blo = bdy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    bc[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    bc[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    bc[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    bc[3] = u3_val;
    s1 = cdx * ady;
    c = splitter * cdx;
    ahi = c - (c - cdx);
    alo = cdx - ahi;
    c = splitter * ady;
    bhi = c - (c - ady);
    blo = ady - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = adx * cdy;
    c = splitter * adx;
    ahi = c - (c - adx);
    alo = adx - ahi;
    c = splitter * cdy;
    bhi = c - (c - cdy);
    blo = cdy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ca[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ca[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ca[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ca[3] = u3_val;
    s1 = adx * bdy;
    c = splitter * adx;
    ahi = c - (c - adx);
    alo = adx - ahi;
    c = splitter * bdy;
    bhi = c - (c - bdy);
    blo = bdy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = bdx * ady;
    c = splitter * bdx;
    ahi = c - (c - bdx);
    alo = bdx - ahi;
    c = splitter * ady;
    bhi = c - (c - ady);
    blo = ady - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ab[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ab[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ab[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ab[3] = u3_val;

    finlen = sum(
        sum(
            sum(
                scale(scale(4, bc[0..4], adx, _8[0..8]), _8[0..8], adx, _16[0..16]), _16[0..16],
                scale(scale(4, bc[0..4], ady, _8[0..8]), _8[0..8], ady, _16b[0..16]), _16b[0..16], _32[0..32]), _32[0..32],
            sum(
                scale(scale(4, ca[0..4], bdx, _8[0..8]), _8[0..8], bdx, _16[0..16]), _16[0..16],
                scale(scale(4, ca[0..4], bdy, _8[0..8]), _8[0..8], bdy, _16b[0..16]), _16b[0..16], _32b[0..32]), _32b[0..32], _64[0..64]), _64[0..64],
        sum(
            scale(scale(4, ab[0..4], cdx, _8[0..8]), _8[0..8], cdx, _16[0..16]), _16[0..16],
            scale(scale(4, ab[0..4], cdy, _8[0..8]), _8[0..8], cdy, _16b[0..16]), _16b[0..16], _32[0..32]), _32[0..32], pair.cur);

    let det = estimate(finlen, pair.cur);
    let errbound = iccerrboundB * permanent;
    if (det >= errbound || -det >= errbound) {
        return det;
    }

    bvirt = ax - adx;
    adxtail = ax - (adx + bvirt) + (bvirt - dx);
    bvirt = ay - ady;
    adytail = ay - (ady + bvirt) + (bvirt - dy);
    bvirt = bx - bdx;
    bdxtail = bx - (bdx + bvirt) + (bvirt - dx);
    bvirt = by - bdy;
    bdytail = by - (bdy + bvirt) + (bvirt - dy);
    bvirt = cx - cdx;
    cdxtail = cx - (cdx + bvirt) + (bvirt - dx);
    bvirt = cy - cdy;
    cdytail = cy - (cdy + bvirt) + (bvirt - dy);
    if (adxtail == 0 && bdxtail == 0 && cdxtail == 0 && adytail == 0 && bdytail == 0 && cdytail == 0) {
        return det;
    }

    errbound = iccerrboundC * permanent + resulterrbound * fabs(det);
    det += ((adx * adx + ady * ady) * ((bdx * cdytail + cdy * bdxtail) - (bdy * cdxtail + cdx * bdytail)) +
        2 * (adx * adxtail + ady * adytail) * (bdx * cdy - bdy * cdx)) +
        ((bdx * bdx + bdy * bdy) * ((cdx * adytail + ady * cdxtail) - (cdy * adxtail + adx * cdytail)) +
        2 * (bdx * bdxtail + bdy * bdytail) * (cdx * ady - cdy * adx)) +
        ((cdx * cdx + cdy * cdy) * ((adx * bdytail + bdy * adxtail) - (ady * bdxtail + bdx * adytail)) +
        2 * (cdx * cdxtail + cdy * cdytail) * (adx * bdy - ady * bdx));

    if (det >= errbound || -det >= errbound) {
        return det;
    }

    if (bdxtail != 0 || bdytail != 0 || cdxtail != 0 || cdytail != 0) {
        s1 = adx * adx;
        c = splitter * adx;
        ahi = c - (c - adx);
        alo = adx - ahi;
        s0 = alo * alo - (s1 - ahi * ahi - (ahi + ahi) * alo);
        t1 = ady * ady;
        c = splitter * ady;
        ahi = c - (c - ady);
        alo = ady - ahi;
        t0 = alo * alo - (t1 - ahi * ahi - (ahi + ahi) * alo);
        _i = s0 + t0;
        bvirt = _i - s0;
        aa[0] = s0 - (_i - bvirt) + (t0 - bvirt);
        _j = s1 + _i;
        bvirt = _j - s1;
        _0 = s1 - (_j - bvirt) + (_i - bvirt);
        _i = _0 + t1;
        bvirt = _i - _0;
        aa[1] = _0 - (_i - bvirt) + (t1 - bvirt);
        u3_val = _j + _i;
        bvirt = u3_val - _j;
        aa[2] = _j - (u3_val - bvirt) + (_i - bvirt);
        aa[3] = u3_val;
    }
    if (cdxtail != 0 || cdytail != 0 || adxtail != 0 || adytail != 0) {
        s1 = bdx * bdx;
        c = splitter * bdx;
        ahi = c - (c - bdx);
        alo = bdx - ahi;
        s0 = alo * alo - (s1 - ahi * ahi - (ahi + ahi) * alo);
        t1 = bdy * bdy;
        c = splitter * bdy;
        ahi = c - (c - bdy);
        alo = bdy - ahi;
        t0 = alo * alo - (t1 - ahi * ahi - (ahi + ahi) * alo);
        _i = s0 + t0;
        bvirt = _i - s0;
        bb[0] = s0 - (_i - bvirt) + (t0 - bvirt);
        _j = s1 + _i;
        bvirt = _j - s1;
        _0 = s1 - (_j - bvirt) + (_i - bvirt);
        _i = _0 + t1;
        bvirt = _i - _0;
        bb[1] = _0 - (_i - bvirt) + (t1 - bvirt);
        u3_val = _j + _i;
        bvirt = u3_val - _j;
        bb[2] = _j - (u3_val - bvirt) + (_i - bvirt);
        bb[3] = u3_val;
    }
    if (adxtail != 0 || adytail != 0 || bdxtail != 0 || bdytail != 0) {
        s1 = cdx * cdx;
        c = splitter * cdx;
        ahi = c - (c - cdx);
        alo = cdx - ahi;
        s0 = alo * alo - (s1 - ahi * ahi - (ahi + ahi) * alo);
        t1 = cdy * cdy;
        c = splitter * cdy;
        ahi = c - (c - cdy);
        alo = cdy - ahi;
        t0 = alo * alo - (t1 - ahi * ahi - (ahi + ahi) * alo);
        _i = s0 + t0;
        bvirt = _i - s0;
        cc[0] = s0 - (_i - bvirt) + (t0 - bvirt);
        _j = s1 + _i;
        bvirt = _j - s1;
        _0 = s1 - (_j - bvirt) + (_i - bvirt);
        _i = _0 + t1;
        bvirt = _i - _0;
        cc[1] = _0 - (_i - bvirt) + (t1 - bvirt);
        u3_val = _j + _i;
        bvirt = u3_val - _j;
        cc[2] = _j - (u3_val - bvirt) + (_i - bvirt);
        cc[3] = u3_val;
    }

    if (adxtail != 0) {
        axtbclen = scale(4, bc[0..4], adxtail, axtbc[0..8]);
        finlen = finadd(&pair, finlen, sumThree(
            scale(axtbclen, axtbc[0..8], 2 * adx, _16[0..16]), _16[0..16],
            scale(scale(4, cc[0..4], adxtail, _8[0..8]), _8[0..8], bdy, _16b[0..16]), _16b[0..16],
            scale(scale(4, bb[0..4], adxtail, _8[0..8]), _8[0..8], -cdy, _16c[0..16]), _16c[0..16], _32[0..32], _48[0..48]), _48[0..48]);
    }
    if (adytail != 0) {
        aytbclen = scale(4, bc[0..4], adytail, aytbc[0..8]);
        finlen = finadd(&pair, finlen, sumThree(
            scale(aytbclen, aytbc[0..8], 2 * ady, _16[0..16]), _16[0..16],
            scale(scale(4, bb[0..4], adytail, _8[0..8]), _8[0..8], cdx, _16b[0..16]), _16b[0..16],
            scale(scale(4, cc[0..4], adytail, _8[0..8]), _8[0..8], -bdx, _16c[0..16]), _16c[0..16], _32[0..32], _48[0..48]), _48[0..48]);
    }
    if (bdxtail != 0) {
        bxtcalen = scale(4, ca[0..4], bdxtail, bxtca[0..8]);
        finlen = finadd(&pair, finlen, sumThree(
            scale(bxtcalen, bxtca[0..8], 2 * bdx, _16[0..16]), _16[0..16],
            scale(scale(4, aa[0..4], bdxtail, _8[0..8]), _8[0..8], cdy, _16b[0..16]), _16b[0..16],
            scale(scale(4, cc[0..4], bdxtail, _8[0..8]), _8[0..8], -ady, _16c[0..16]), _16c[0..16], _32[0..32], _48[0..48]), _48[0..48]);
    }
    if (bdytail != 0) {
        bytcalen = scale(4, ca[0..4], bdytail, bytca[0..8]);
        finlen = finadd(&pair, finlen, sumThree(
            scale(bytcalen, bytca[0..8], 2 * bdy, _16[0..16]), _16[0..16],
            scale(scale(4, cc[0..4], bdytail, _8[0..8]), _8[0..8], adx, _16b[0..16]), _16b[0..16],
            scale(scale(4, aa[0..4], bdytail, _8[0..8]), _8[0..8], -cdx, _16c[0..16]), _16c[0..16], _32[0..32], _48[0..48]), _48[0..48]);
    }
    if (cdxtail != 0) {
        cxtablen = scale(4, ab[0..4], cdxtail, cxtab[0..8]);
        finlen = finadd(&pair, finlen, sumThree(
            scale(cxtablen, cxtab[0..8], 2 * cdx, _16[0..16]), _16[0..16],
            scale(scale(4, bb[0..4], cdxtail, _8[0..8]), _8[0..8], ady, _16b[0..16]), _16b[0..16],
            scale(scale(4, aa[0..4], cdxtail, _8[0..8]), _8[0..8], -bdy, _16c[0..16]), _16c[0..16], _32[0..32], _48[0..48]), _48[0..48]);
    }
    if (cdytail != 0) {
        cytablen = scale(4, ab[0..4], cdytail, cytab[0..8]);
        finlen = finadd(&pair, finlen, sumThree(
            scale(cytablen, cytab[0..8], 2 * cdy, _16[0..16]), _16[0..16],
            scale(scale(4, aa[0..4], cdytail, _8[0..8]), _8[0..8], bdx, _16b[0..16]), _16b[0..16],
            scale(scale(4, bb[0..4], cdytail, _8[0..8]), _8[0..8], -adx, _16c[0..16]), _16c[0..16], _32[0..32], _48[0..48]), _48[0..48]);
    }

    if (adxtail != 0 || adytail != 0) {
        if (bdxtail != 0 || bdytail != 0 || cdxtail != 0 || cdytail != 0) {
            s1 = bdxtail * cdy;
            c = splitter * bdxtail;
            ahi = c - (c - bdxtail);
            alo = bdxtail - ahi;
            c = splitter * cdy;
            bhi = c - (c - cdy);
            blo = cdy - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = bdx * cdytail;
            c = splitter * bdx;
            ahi = c - (c - bdx);
            alo = bdx - ahi;
            c = splitter * cdytail;
            bhi = c - (c - cdytail);
            blo = cdytail - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 + t0;
            bvirt = _i - s0;
            u[0] = s0 - (_i - bvirt) + (t0 - bvirt);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 + t1;
            bvirt = _i - _0;
            u[1] = _0 - (_i - bvirt) + (t1 - bvirt);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            u[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            u[3] = u3_val;
            s1 = cdxtail * -bdy;
            c = splitter * cdxtail;
            ahi = c - (c - cdxtail);
            alo = cdxtail - ahi;
            c = splitter * -bdy;
            bhi = c - (c - -bdy);
            blo = -bdy - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = cdx * -bdytail;
            c = splitter * cdx;
            ahi = c - (c - cdx);
            alo = cdx - ahi;
            c = splitter * -bdytail;
            bhi = c - (c - -bdytail);
            blo = -bdytail - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 + t0;
            bvirt = _i - s0;
            v[0] = s0 - (_i - bvirt) + (t0 - bvirt);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 + t1;
            bvirt = _i - _0;
            v[1] = _0 - (_i - bvirt) + (t1 - bvirt);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            v[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            v[3] = u3_val;
            bctlen = sum(4, u[0..4], 4, v[0..4], bct[0..8]);
            s1 = bdxtail * cdytail;
            c = splitter * bdxtail;
            ahi = c - (c - bdxtail);
            alo = bdxtail - ahi;
            c = splitter * cdytail;
            bhi = c - (c - cdytail);
            blo = cdytail - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = cdxtail * bdytail;
            c = splitter * cdxtail;
            ahi = c - (c - cdxtail);
            alo = cdxtail - ahi;
            c = splitter * bdytail;
            bhi = c - (c - bdytail);
            blo = bdytail - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 - t0;
            bvirt = s0 - _i;
            bctt[0] = s0 - (_i + bvirt) + (bvirt - t0);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 - t1;
            bvirt = _0 - _i;
            bctt[1] = _0 - (_i + bvirt) + (bvirt - t1);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            bctt[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            bctt[3] = u3_val;
            bcttlen = 4;
        } else {
            bct[0] = 0;
            bctlen = 1;
            bctt[0] = 0;
            bcttlen = 1;
        }
        if (adxtail != 0) {
            const len = scale(bctlen, bct[0..8], adxtail, _16c[0..16]);
            finlen = finadd(&pair, finlen, sum(
                scale(axtbclen, axtbc[0..8], adxtail, _16[0..16]), _16[0..16],
                scale(len, _16c[0..16], 2 * adx, _32[0..32]), _32[0..32], _48[0..48]), _48[0..48]);

            const len2 = scale(bcttlen, bctt[0..4], adxtail, _8[0..8]);
            finlen = finadd(&pair, finlen, sumThree(
                scale(len2, _8[0..8], 2 * adx, _16[0..16]), _16[0..16],
                scale(len2, _8[0..8], adxtail, _16b[0..16]), _16b[0..16],
                scale(len, _16c[0..16], adxtail, _32[0..32]), _32[0..32], _32b[0..32], _64[0..64]), _64[0..64]);

            if (bdytail != 0) {
                finlen = finadd(&pair, finlen, scale(scale(4, cc[0..4], adxtail, _8[0..8]), _8[0..8], bdytail, _16[0..16]), _16[0..16]);
            }
            if (cdytail != 0) {
                finlen = finadd(&pair, finlen, scale(scale(4, bb[0..4], -adxtail, _8[0..8]), _8[0..8], cdytail, _16[0..16]), _16[0..16]);
            }
        }
        if (adytail != 0) {
            const len = scale(bctlen, bct[0..8], adytail, _16c[0..16]);
            finlen = finadd(&pair, finlen, sum(
                scale(aytbclen, aytbc[0..8], adytail, _16[0..16]), _16[0..16],
                scale(len, _16c[0..16], 2 * ady, _32[0..32]), _32[0..32], _48[0..48]), _48[0..48]);

            const len2 = scale(bcttlen, bctt[0..4], adytail, _8[0..8]);
            finlen = finadd(&pair, finlen, sumThree(
                scale(len2, _8[0..8], 2 * ady, _16[0..16]), _16[0..16],
                scale(len2, _8[0..8], adytail, _16b[0..16]), _16b[0..16],
                scale(len, _16c[0..16], adytail, _32[0..32]), _32[0..32], _32b[0..32], _64[0..64]), _64[0..64]);
        }
    }
    if (bdxtail != 0 || bdytail != 0) {
        if (cdxtail != 0 || cdytail != 0 || adxtail != 0 || adytail != 0) {
            s1 = cdxtail * ady;
            c = splitter * cdxtail;
            ahi = c - (c - cdxtail);
            alo = cdxtail - ahi;
            c = splitter * ady;
            bhi = c - (c - ady);
            blo = ady - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = cdx * adytail;
            c = splitter * cdx;
            ahi = c - (c - cdx);
            alo = cdx - ahi;
            c = splitter * adytail;
            bhi = c - (c - adytail);
            blo = adytail - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 + t0;
            bvirt = _i - s0;
            u[0] = s0 - (_i - bvirt) + (t0 - bvirt);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 + t1;
            bvirt = _i - _0;
            u[1] = _0 - (_i - bvirt) + (t1 - bvirt);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            u[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            u[3] = u3_val;
            n1 = -cdy;
            n0 = -cdytail;
            s1 = adxtail * n1;
            c = splitter * adxtail;
            ahi = c - (c - adxtail);
            alo = adxtail - ahi;
            c = splitter * n1;
            bhi = c - (c - n1);
            blo = n1 - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = adx * n0;
            c = splitter * adx;
            ahi = c - (c - adx);
            alo = adx - ahi;
            c = splitter * n0;
            bhi = c - (c - n0);
            blo = n0 - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 + t0;
            bvirt = _i - s0;
            v[0] = s0 - (_i - bvirt) + (t0 - bvirt);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 + t1;
            bvirt = _i - _0;
            v[1] = _0 - (_i - bvirt) + (t1 - bvirt);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            v[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            v[3] = u3_val;
            catlen = sum(4, u[0..4], 4, v[0..4], cat[0..8]);
            s1 = cdxtail * adytail;
            c = splitter * cdxtail;
            ahi = c - (c - cdxtail);
            alo = cdxtail - ahi;
            c = splitter * adytail;
            bhi = c - (c - adytail);
            blo = adytail - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = adxtail * cdytail;
            c = splitter * adxtail;
            ahi = c - (c - adxtail);
            alo = adxtail - ahi;
            c = splitter * cdytail;
            bhi = c - (c - cdytail);
            blo = cdytail - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 - t0;
            bvirt = s0 - _i;
            catt[0] = s0 - (_i + bvirt) + (bvirt - t0);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 - t1;
            bvirt = _0 - _i;
            catt[1] = _0 - (_i + bvirt) + (bvirt - t1);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            catt[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            catt[3] = u3_val;
            cattlen = 4;
        } else {
            cat[0] = 0;
            catlen = 1;
            catt[0] = 0;
            cattlen = 1;
        }
        if (bdxtail != 0) {
            const len = scale(catlen, cat[0..8], bdxtail, _16c[0..16]);
            finlen = finadd(&pair, finlen, sum(
                scale(bxtcalen, bxtca[0..8], bdxtail, _16[0..16]), _16[0..16],
                scale(len, _16c[0..16], 2 * bdx, _32[0..32]), _32[0..32], _48[0..48]), _48[0..48]);

            const len2 = scale(cattlen, catt[0..4], bdxtail, _8[0..8]);
            finlen = finadd(&pair, finlen, sumThree(
                scale(len2, _8[0..8], 2 * bdx, _16[0..16]), _16[0..16],
                scale(len2, _8[0..8], bdxtail, _16b[0..16]), _16b[0..16],
                scale(len, _16c[0..16], bdxtail, _32[0..32]), _32[0..32], _32b[0..32], _64[0..64]), _64[0..64]);

            if (cdytail != 0) {
                finlen = finadd(&pair, finlen, scale(scale(4, aa[0..4], bdxtail, _8[0..8]), _8[0..8], cdytail, _16[0..16]), _16[0..16]);
            }
            if (adytail != 0) {
                finlen = finadd(&pair, finlen, scale(scale(4, cc[0..4], -bdxtail, _8[0..8]), _8[0..8], adytail, _16[0..16]), _16[0..16]);
            }
        }
        if (bdytail != 0) {
            const len = scale(catlen, cat[0..8], bdytail, _16c[0..16]);
            finlen = finadd(&pair, finlen, sum(
                scale(bytcalen, bytca[0..8], bdytail, _16[0..16]), _16[0..16],
                scale(len, _16c[0..16], 2 * bdy, _32[0..32]), _32[0..32], _48[0..48]), _48[0..48]);

            const len2 = scale(cattlen, catt[0..4], bdytail, _8[0..8]);
            finlen = finadd(&pair, finlen, sumThree(
                scale(len2, _8[0..8], 2 * bdy, _16[0..16]), _16[0..16],
                scale(len2, _8[0..8], bdytail, _16b[0..16]), _16b[0..16],
                scale(len, _16c[0..16], bdytail, _32[0..32]), _32[0..32],  _32b[0..32], _64[0..64]), _64[0..64]);
        }
    }
    if (cdxtail != 0 || cdytail != 0) {
        if (adxtail != 0 || adytail != 0 || bdxtail != 0 || bdytail != 0) {
            s1 = adxtail * bdy;
            c = splitter * adxtail;
            ahi = c - (c - adxtail);
            alo = adxtail - ahi;
            c = splitter * bdy;
            bhi = c - (c - bdy);
            blo = bdy - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = adx * bdytail;
            c = splitter * adx;
            ahi = c - (c - adx);
            alo = adx - ahi;
            c = splitter * bdytail;
            bhi = c - (c - bdytail);
            blo = bdytail - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 + t0;
            bvirt = _i - s0;
            u[0] = s0 - (_i - bvirt) + (t0 - bvirt);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 + t1;
            bvirt = _i - _0;
            u[1] = _0 - (_i - bvirt) + (t1 - bvirt);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            u[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            u[3] = u3_val;
            n1 = -ady;
            n0 = -adytail;
            s1 = bdxtail * n1;
            c = splitter * bdxtail;
            ahi = c - (c - bdxtail);
            alo = bdxtail - ahi;
            c = splitter * n1;
            bhi = c - (c - n1);
            blo = n1 - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = bdx * n0;
            c = splitter * bdx;
            ahi = c - (c - bdx);
            alo = bdx - ahi;
            c = splitter * n0;
            bhi = c - (c - n0);
            blo = n0 - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 + t0;
            bvirt = _i - s0;
            v[0] = s0 - (_i - bvirt) + (t0 - bvirt);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 + t1;
            bvirt = _i - _0;
            v[1] = _0 - (_i - bvirt) + (t1 - bvirt);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            v[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            v[3] = u3_val;
            abtlen = sum(4, u[0..4], 4, v[0..4], abt[0..8]);
            s1 = adxtail * bdytail;
            c = splitter * adxtail;
            ahi = c - (c - adxtail);
            alo = adxtail - ahi;
            c = splitter * bdytail;
            bhi = c - (c - bdytail);
            blo = bdytail - bhi;
            s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
            t1 = bdxtail * adytail;
            c = splitter * bdxtail;
            ahi = c - (c - bdxtail);
            alo = bdxtail - ahi;
            c = splitter * adytail;
            bhi = c - (c - adytail);
            blo = adytail - bhi;
            t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
            _i = s0 - t0;
            bvirt = s0 - _i;
            abtt[0] = s0 - (_i + bvirt) + (bvirt - t0);
            _j = s1 + _i;
            bvirt = _j - s1;
            _0 = s1 - (_j - bvirt) + (_i - bvirt);
            _i = _0 - t1;
            bvirt = _0 - _i;
            abtt[1] = _0 - (_i + bvirt) + (bvirt - t1);
            u3_val = _j + _i;
            bvirt = u3_val - _j;
            abtt[2] = _j - (u3_val - bvirt) + (_i - bvirt);
            abtt[3] = u3_val;
            abttlen = 4;
        } else {
            abt[0] = 0;
            abtlen = 1;
            abtt[0] = 0;
            abttlen = 1;
        }
        if (cdxtail != 0) {
            const len = scale(abtlen, abt[0..8], cdxtail, _16c[0..16]);
            finlen = finadd(&pair, finlen, sum(
                scale(cxtablen, cxtab[0..8], cdxtail, _16[0..16]), _16[0..16],
                scale(len, _16c[0..16], 2 * cdx, _32[0..32]), _32[0..32], _48[0..48]), _48[0..48]);

            const len2 = scale(abttlen, abtt[0..4], cdxtail, _8[0..8]);
            finlen = finadd(&pair, finlen, sumThree(
                scale(len2, _8[0..8], 2 * cdx, _16[0..16]), _16[0..16],
                scale(len2, _8[0..8], cdxtail, _16b[0..16]), _16b[0..16],
                scale(len, _16c[0..16], cdxtail, _32[0..32]), _32[0..32], _32b[0..32], _64[0..64]), _64[0..64]);

            if (adytail != 0) {
                finlen = finadd(&pair, finlen, scale(scale(4, bb[0..4], cdxtail, _8[0..8]), _8[0..8], adytail, _16[0..16]), _16[0..16]);
            }
            if (bdytail != 0) {
                finlen = finadd(&pair, finlen, scale(scale(4, aa[0..4], -cdxtail, _8[0..8]), _8[0..8], bdytail, _16[0..16]), _16[0..16]);
            }
        }
        if (cdytail != 0) {
            const len = scale(abtlen, abt[0..8], cdytail, _16c[0..16]);
            finlen = finadd(&pair, finlen, sum(
                scale(cytablen, cytab[0..8], cdytail, _16[0..16]), _16[0..16],
                scale(len, _16c[0..16], 2 * cdy, _32[0..32]), _32[0..32], _48[0..48]), _48[0..48]);

            const len2 = scale(abttlen, abtt[0..4], cdytail, _8[0..8]);
            finlen = finadd(&pair, finlen, sumThree(
                scale(len2, _8[0..8], 2 * cdy, _16[0..16]), _16[0..16],
                scale(len2, _8[0..8], cdytail, _16b[0..16]), _16b[0..16],
                scale(len, _16c[0..16], cdytail, _32[0..32]), _32[0..32], _32b[0..32], _64[0..64]), _64[0..64]);
        }
    }

    return pair.cur[finlen - 1];
}

/// Adaptive exact 2D incircle test.
///
/// Returns a positive value if point `d` lies inside the circle passing through `a`, `b`, and `c`
/// (assuming `a`, `b`, `c` are in counterclockwise order), a negative value if `d` lies outside,
/// or zero if the four points are cocircular.
pub fn incircle(
    ax: f64, ay: f64,
    bx: f64, by: f64,
    cx: f64, cy: f64,
    dx: f64, dy: f64,
) -> f64 {
    const adx = ax - dx;
    const bdx = bx - dx;
    const cdx = cx - dx;
    const ady = ay - dy;
    const bdy = by - dy;
    const cdy = cy - dy;

    const bdxcdy = bdx * cdy;
    const cdxbdy = cdx * bdy;
    const alift = adx * adx + ady * ady;

    const cdxady = cdx * ady;
    const adxcdy = adx * cdy;
    const blift = bdx * bdx + bdy * bdy;

    const adxbdy = adx * bdy;
    const bdxady = bdx * ady;
    const clift = cdx * cdx + cdy * cdy;

    const det =
        alift * (bdxcdy - cdxbdy) +
        blift * (cdxady - adxcdy) +
        clift * (adxbdy - bdxady);

    const permanent =
        (fabs(bdxcdy) + fabs(cdxbdy)) * alift +
        (fabs(cdxady) + fabs(adxcdy)) * blift +
        (fabs(adxbdy) + fabs(bdxady)) * clift;

    const errbound = iccerrboundA * permanent;
    if (det > errbound || -det > errbound) {
        return det;
    }
    return incircleadapt(ax, ay, bx, by, cx, cy, dx, dy, permanent);
}

/// Approximate (fast, non-robust) 2D incircle test.
pub fn incirclefast(
    ax: f64, ay: f64,
    bx: f64, by: f64,
    cx: f64, cy: f64,
    dx: f64, dy: f64,
) -> f64 {
    const adx = ax - dx;
    const ady = ay - dy;
    const bdx = bx - dx;
    const bdy = by - dy;
    const cdx = cx - dx;
    const cdy = cy - dy;

    const abdet = adx * bdy - bdx * ady;
    const bcdet = bdx * cdy - cdx * bdy;
    const cadet = cdx * ady - adx * cdy;
    const alift = adx * adx + ady * ady;
    const blift = bdx * bdx + bdy * bdy;
    const clift = cdx * cdx + cdy * cdy;

    return alift * bcdet + blift * cadet + clift * abdet;
}

// ============================================================================
// insphere & inspherefast (from esm/insphere.js)
// ============================================================================

const isperrboundA: f64 = (16.0 + 224.0 * epsilon) * epsilon;
const isperrboundB: f64 = (5.0 + 72.0 * epsilon) * epsilon;
const isperrboundC: f64 = (71.0 + 1408.0 * epsilon) * epsilon * epsilon;

fn sumThreeScale(a: []const f64, b: []const f64, c: []const f64, az: f64, bz: f64, cz: f64, out: []f64) -> usize {
    let _8: [8]f64 = [0.0; 8];
    let _8b: [8]f64 = [0.0; 8];
    let _8c: [8]f64 = [0.0; 8];
    let _16: [16]f64 = [0.0; 16];
    return sumThree(
        scale(4, a, az, _8[0..8]), _8[0..8],
        scale(4, b, bz, _8b[0..8]), _8b[0..8],
        scale(4, c, cz, _8c[0..8]), _8c[0..8], _16[0..16], out);
}

fn liftexact(
    alen: usize, a: []const f64,
    blen: usize, b: []const f64,
    clen: usize, c: []const f64,
    dlen: usize, d: []const f64,
    x: f64, y: f64, z: f64,
    out: []f64,
) -> usize {
    let _48: [48]f64 = [0.0; 48];
    let _48b: [48]f64 = [0.0; 48];
    let _96: [96]f64 = [0.0; 96];
    let _192: [192]f64 = [0.0; 192];
    let _384x: [384]f64 = [0.0; 384];
    let _384y: [384]f64 = [0.0; 384];
    let _384z: [384]f64 = [0.0; 384];
    let _768: [768]f64 = [0.0; 768];

    const len = sum(
        sum(alen, a, blen, b, _48[0..48]), _48[0..48],
        negate(sum(clen, c, dlen, d, _48b[0..48]), _48b[0..48]), _48b[0..48], _96[0..96]);

    return sumThree(
        scale(scale(len, _96[0..96], x, _192[0..192]), _192[0..192], x, _384x[0..384]), _384x[0..384],
        scale(scale(len, _96[0..96], y, _192[0..192]), _192[0..192], y, _384y[0..384]), _384y[0..384],
        scale(scale(len, _96[0..96], z, _192[0..192]), _192[0..192], z, _384z[0..384]), _384z[0..384], _768[0..768], out);
}

fn insphereexact(
    ax: f64, ay: f64, az: f64,
    bx: f64, by: f64, bz: f64,
    cx: f64, cy: f64, cz: f64,
    dx: f64, dy: f64, dz: f64,
    ex: f64, ey: f64, ez: f64,
) -> f64 {
    let ab: [4]f64 = [0.0; 4];
    let bc: [4]f64 = [0.0; 4];
    let cd: [4]f64 = [0.0; 4];
    let de: [4]f64 = [0.0; 4];
    let ea: [4]f64 = [0.0; 4];
    let ac: [4]f64 = [0.0; 4];
    let bd: [4]f64 = [0.0; 4];
    let ce: [4]f64 = [0.0; 4];
    let da: [4]f64 = [0.0; 4];
    let eb: [4]f64 = [0.0; 4];
    let abc: [24]f64 = [0.0; 24];
    let bcd: [24]f64 = [0.0; 24];
    let cde: [24]f64 = [0.0; 24];
    let dea: [24]f64 = [0.0; 24];
    let eab: [24]f64 = [0.0; 24];
    let abd: [24]f64 = [0.0; 24];
    let bce: [24]f64 = [0.0; 24];
    let cda: [24]f64 = [0.0; 24];
    let deb: [24]f64 = [0.0; 24];
    let eac: [24]f64 = [0.0; 24];
    let adet: [1152]f64 = [0.0; 1152];
    let bdet: [1152]f64 = [0.0; 1152];
    let cdet: [1152]f64 = [0.0; 1152];
    let ddet: [1152]f64 = [0.0; 1152];
    let edet: [1152]f64 = [0.0; 1152];
    let abdet: [2304]f64 = [0.0; 2304];
    let cddet: [2304]f64 = [0.0; 2304];
    let cdedet: [3456]f64 = [0.0; 3456];
    let deter: [5760]f64 = [0.0; 5760];

    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;
    let _i: f64 = 0.0;
    let _j: f64 = 0.0;
    let _0: f64 = 0.0;
    let s1: f64 = 0.0;
    let s0: f64 = 0.0;
    let t1: f64 = 0.0;
    let t0: f64 = 0.0;
    let u3_val: f64 = 0.0;

    s1 = ax * by;
    c = splitter * ax;
    ahi = c - (c - ax);
    alo = ax - ahi;
    c = splitter * by;
    bhi = c - (c - by);
    blo = by - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = bx * ay;
    c = splitter * bx;
    ahi = c - (c - bx);
    alo = bx - ahi;
    c = splitter * ay;
    bhi = c - (c - ay);
    blo = ay - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ab[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ab[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ab[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ab[3] = u3_val;
    s1 = bx * cy;
    c = splitter * bx;
    ahi = c - (c - bx);
    alo = bx - ahi;
    c = splitter * cy;
    bhi = c - (c - cy);
    blo = cy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = cx * by;
    c = splitter * cx;
    ahi = c - (c - cx);
    alo = cx - ahi;
    c = splitter * by;
    bhi = c - (c - by);
    blo = by - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    bc[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    bc[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    bc[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    bc[3] = u3_val;
    s1 = cx * dy;
    c = splitter * cx;
    ahi = c - (c - cx);
    alo = cx - ahi;
    c = splitter * dy;
    bhi = c - (c - dy);
    blo = dy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = dx * cy;
    c = splitter * dx;
    ahi = c - (c - dx);
    alo = dx - ahi;
    c = splitter * cy;
    bhi = c - (c - cy);
    blo = cy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    cd[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    cd[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    cd[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    cd[3] = u3_val;
    s1 = dx * ey;
    c = splitter * dx;
    ahi = c - (c - dx);
    alo = dx - ahi;
    c = splitter * ey;
    bhi = c - (c - ey);
    blo = ey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = ex * dy;
    c = splitter * ex;
    ahi = c - (c - ex);
    alo = ex - ahi;
    c = splitter * dy;
    bhi = c - (c - dy);
    blo = dy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    de[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    de[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    de[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    de[3] = u3_val;
    s1 = ex * ay;
    c = splitter * ex;
    ahi = c - (c - ex);
    alo = ex - ahi;
    c = splitter * ay;
    bhi = c - (c - ay);
    blo = ay - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = ax * ey;
    c = splitter * ax;
    ahi = c - (c - ax);
    alo = ax - ahi;
    c = splitter * ey;
    bhi = c - (c - ey);
    blo = ey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ea[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ea[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ea[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ea[3] = u3_val;
    s1 = ax * cy;
    c = splitter * ax;
    ahi = c - (c - ax);
    alo = ax - ahi;
    c = splitter * cy;
    bhi = c - (c - cy);
    blo = cy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = cx * ay;
    c = splitter * cx;
    ahi = c - (c - cx);
    alo = cx - ahi;
    c = splitter * ay;
    bhi = c - (c - ay);
    blo = ay - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ac[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ac[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ac[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ac[3] = u3_val;
    s1 = bx * dy;
    c = splitter * bx;
    ahi = c - (c - bx);
    alo = bx - ahi;
    c = splitter * dy;
    bhi = c - (c - dy);
    blo = dy - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = dx * by;
    c = splitter * dx;
    ahi = c - (c - dx);
    alo = dx - ahi;
    c = splitter * by;
    bhi = c - (c - by);
    blo = by - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    bd[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    bd[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    bd[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    bd[3] = u3_val;
    s1 = cx * ey;
    c = splitter * cx;
    ahi = c - (c - cx);
    alo = cx - ahi;
    c = splitter * ey;
    bhi = c - (c - ey);
    blo = ey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = ex * cy;
    c = splitter * ex;
    ahi = c - (c - ex);
    alo = ex - ahi;
    c = splitter * cy;
    bhi = c - (c - cy);
    blo = cy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ce[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ce[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    ce[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    ce[3] = u3_val;
    s1 = dx * ay;
    c = splitter * dx;
    ahi = c - (c - dx);
    alo = dx - ahi;
    c = splitter * ay;
    bhi = c - (c - ay);
    blo = ay - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = ax * dy;
    c = splitter * ax;
    ahi = c - (c - ax);
    alo = ax - ahi;
    c = splitter * dy;
    bhi = c - (c - dy);
    blo = dy - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    da[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    da[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    da[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    da[3] = u3_val;
    s1 = ex * by;
    c = splitter * ex;
    ahi = c - (c - ex);
    alo = ex - ahi;
    c = splitter * by;
    bhi = c - (c - by);
    blo = by - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = bx * ey;
    c = splitter * bx;
    ahi = c - (c - bx);
    alo = bx - ahi;
    c = splitter * ey;
    bhi = c - (c - ey);
    blo = ey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    eb[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    eb[1] = _0 - (_i + bvirt) + (bvirt - t1);
    u3_val = _j + _i;
    bvirt = u3_val - _j;
    eb[2] = _j - (u3_val - bvirt) + (_i - bvirt);
    eb[3] = u3_val;

    const abclen = sumThreeScale(ab[0..4], bc[0..4], ac[0..4], cz, az, -bz, abc[0..24]);
    const bcdlen = sumThreeScale(bc[0..4], cd[0..4], bd[0..4], dz, bz, -cz, bcd[0..24]);
    const cdelen = sumThreeScale(cd[0..4], de[0..4], ce[0..4], ez, cz, -dz, cde[0..24]);
    const dealen = sumThreeScale(de[0..4], ea[0..4], da[0..4], az, dz, -ez, dea[0..24]);
    const eablen = sumThreeScale(ea[0..4], ab[0..4], eb[0..4], bz, ez, -az, eab[0..24]);
    const abdlen = sumThreeScale(ab[0..4], bd[0..4], da[0..4], dz, az, bz, abd[0..24]);
    const bcelen = sumThreeScale(bc[0..4], ce[0..4], eb[0..4], ez, bz, cz, bce[0..24]);
    const cdalen = sumThreeScale(cd[0..4], da[0..4], ac[0..4], az, cz, dz, cda[0..24]);
    const deblen = sumThreeScale(de[0..4], eb[0..4], bd[0..4], bz, dz, ez, deb[0..24]);
    const eaclen = sumThreeScale(ea[0..4], ac[0..4], ce[0..4], cz, ez, az, eac[0..24]);

    const deterlen = sumThree(
        liftexact(cdelen, cde[0..24], bcelen, bce[0..24], deblen, deb[0..24], bcdlen, bcd[0..24], ax, ay, az, adet[0..1152]), adet[0..1152],
        liftexact(dealen, dea[0..24], cdalen, cda[0..24], eaclen, eac[0..24], cdelen, cde[0..24], bx, by, bz, bdet[0..1152]), bdet[0..1152],
        sumThree(
            liftexact(eablen, eab[0..24], deblen, deb[0..24], abdlen, abd[0..24], dealen, dea[0..24], cx, cy, cz, cdet[0..1152]), cdet[0..1152],
            liftexact(abclen, abc[0..24], eaclen, eac[0..24], bcelen, bce[0..24], eablen, eab[0..24], dx, dy, dz, ddet[0..1152]), ddet[0..1152],
            liftexact(bcdlen, bcd[0..24], abdlen, abd[0..24], cdalen, cda[0..24], abclen, abc[0..24], ex, ey, ez, edet[0..1152]), edet[0..1152], cddet[0..2304], cdedet[0..3456]), cdedet[0..3456], abdet[0..2304], deter[0..5760]);

    return deter[deterlen - 1];
}

fn liftadapt(
    a: []const f64, b: []const f64, c: []const f64,
    az: f64, bz: f64, cz: f64,
    x: f64, y: f64, z: f64,
    out: []f64,
) -> usize {
    let _24: [24]f64 = [0.0; 24];
    let _48: [48]f64 = [0.0; 48];
    let _192: [192]f64 = [0.0; 192];
    let xdet: [96]f64 = [0.0; 96];
    let ydet: [96]f64 = [0.0; 96];
    let zdet: [96]f64 = [0.0; 96];

    const len = sumThreeScale(a, b, c, az, bz, cz, _24[0..24]);
    return sumThree(
        scale(scale(len, _24[0..24], x, _48[0..48]), _48[0..48], x, xdet[0..96]), xdet[0..96],
        scale(scale(len, _24[0..24], y, _48[0..48]), _48[0..48], y, ydet[0..96]), ydet[0..96],
        scale(scale(len, _24[0..24], z, _48[0..48]), _48[0..48], z, zdet[0..96]), zdet[0..96], _192[0..192], out);
}

fn insphereadapt(
    ax: f64, ay: f64, az: f64,
    bx: f64, by: f64, bz: f64,
    cx: f64, cy: f64, cz: f64,
    dx: f64, dy: f64, dz: f64,
    ex: f64, ey: f64, ez: f64,
    permanent: f64,
) -> f64 {
    let ab: [4]f64 = [0.0; 4];
    let bc: [4]f64 = [0.0; 4];
    let cd: [4]f64 = [0.0; 4];
    let da: [4]f64 = [0.0; 4];
    let ac: [4]f64 = [0.0; 4];
    let bd: [4]f64 = [0.0; 4];
    let adet: [1152]f64 = [0.0; 1152];
    let bdet: [1152]f64 = [0.0; 1152];
    let cdet: [1152]f64 = [0.0; 1152];
    let ddet: [1152]f64 = [0.0; 1152];
    let abdet: [2304]f64 = [0.0; 2304];
    let cddet: [2304]f64 = [0.0; 2304];
    let fin: [1152]f64 = [0.0; 1152];

    let ab3: f64 = 0.0;
    let bc3: f64 = 0.0;
    let cd3: f64 = 0.0;
    let da3: f64 = 0.0;
    let ac3: f64 = 0.0;
    let bd3: f64 = 0.0;

    let aextail: f64 = 0.0;
    let bextail: f64 = 0.0;
    let cextail: f64 = 0.0;
    let dextail: f64 = 0.0;
    let aeytail: f64 = 0.0;
    let beytail: f64 = 0.0;
    let ceytail: f64 = 0.0;
    let deytail: f64 = 0.0;
    let aeztail: f64 = 0.0;
    let beztail: f64 = 0.0;
    let ceztail: f64 = 0.0;
    let deztail: f64 = 0.0;

    let bvirt: f64 = 0.0;
    let c: f64 = 0.0;
    let ahi: f64 = 0.0;
    let alo: f64 = 0.0;
    let bhi: f64 = 0.0;
    let blo: f64 = 0.0;
    let _i: f64 = 0.0;
    let _j: f64 = 0.0;
    let _0: f64 = 0.0;
    let s1: f64 = 0.0;
    let s0: f64 = 0.0;
    let t1: f64 = 0.0;
    let t0: f64 = 0.0;

    const aex = ax - ex;
    const bex = bx - ex;
    const cex = cx - ex;
    const dex = dx - ex;
    const aey = ay - ey;
    const bey = by - ey;
    const cey = cy - ey;
    const dey = dy - ey;
    const aez = az - ez;
    const bez = bz - ez;
    const cez = cz - ez;
    const dez = dz - ez;

    s1 = aex * bey;
    c = splitter * aex;
    ahi = c - (c - aex);
    alo = aex - ahi;
    c = splitter * bey;
    bhi = c - (c - bey);
    blo = bey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = bex * aey;
    c = splitter * bex;
    ahi = c - (c - bex);
    alo = bex - ahi;
    c = splitter * aey;
    bhi = c - (c - aey);
    blo = aey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ab[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ab[1] = _0 - (_i + bvirt) + (bvirt - t1);
    ab3 = _j + _i;
    bvirt = ab3 - _j;
    ab[2] = _j - (ab3 - bvirt) + (_i - bvirt);
    ab[3] = ab3;
    s1 = bex * cey;
    c = splitter * bex;
    ahi = c - (c - bex);
    alo = bex - ahi;
    c = splitter * cey;
    bhi = c - (c - cey);
    blo = cey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = cex * bey;
    c = splitter * cex;
    ahi = c - (c - cex);
    alo = cex - ahi;
    c = splitter * bey;
    bhi = c - (c - bey);
    blo = bey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    bc[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    bc[1] = _0 - (_i + bvirt) + (bvirt - t1);
    bc3 = _j + _i;
    bvirt = bc3 - _j;
    bc[2] = _j - (bc3 - bvirt) + (_i - bvirt);
    bc[3] = bc3;
    s1 = cex * dey;
    c = splitter * cex;
    ahi = c - (c - cex);
    alo = cex - ahi;
    c = splitter * dey;
    bhi = c - (c - dey);
    blo = dey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = dex * cey;
    c = splitter * dex;
    ahi = c - (c - dex);
    alo = dex - ahi;
    c = splitter * cey;
    bhi = c - (c - cey);
    blo = cey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    cd[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    cd[1] = _0 - (_i + bvirt) + (bvirt - t1);
    cd3 = _j + _i;
    bvirt = cd3 - _j;
    cd[2] = _j - (cd3 - bvirt) + (_i - bvirt);
    cd[3] = cd3;
    s1 = dex * aey;
    c = splitter * dex;
    ahi = c - (c - dex);
    alo = dex - ahi;
    c = splitter * aey;
    bhi = c - (c - aey);
    blo = aey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = aex * dey;
    c = splitter * aex;
    ahi = c - (c - aex);
    alo = aex - ahi;
    c = splitter * dey;
    bhi = c - (c - dey);
    blo = dey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    da[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    da[1] = _0 - (_i + bvirt) + (bvirt - t1);
    da3 = _j + _i;
    bvirt = da3 - _j;
    da[2] = _j - (da3 - bvirt) + (_i - bvirt);
    da[3] = da3;
    s1 = aex * cey;
    c = splitter * aex;
    ahi = c - (c - aex);
    alo = aex - ahi;
    c = splitter * cey;
    bhi = c - (c - cey);
    blo = cey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = cex * aey;
    c = splitter * cex;
    ahi = c - (c - cex);
    alo = cex - ahi;
    c = splitter * aey;
    bhi = c - (c - aey);
    blo = aey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    ac[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    ac[1] = _0 - (_i + bvirt) + (bvirt - t1);
    ac3 = _j + _i;
    bvirt = ac3 - _j;
    ac[2] = _j - (ac3 - bvirt) + (_i - bvirt);
    ac[3] = ac3;
    s1 = bex * dey;
    c = splitter * bex;
    ahi = c - (c - bex);
    alo = bex - ahi;
    c = splitter * dey;
    bhi = c - (c - dey);
    blo = dey - bhi;
    s0 = alo * blo - (s1 - ahi * bhi - alo * bhi - ahi * blo);
    t1 = dex * bey;
    c = splitter * dex;
    ahi = c - (c - dex);
    alo = dex - ahi;
    c = splitter * bey;
    bhi = c - (c - bey);
    blo = bey - bhi;
    t0 = alo * blo - (t1 - ahi * bhi - alo * bhi - ahi * blo);
    _i = s0 - t0;
    bvirt = s0 - _i;
    bd[0] = s0 - (_i + bvirt) + (bvirt - t0);
    _j = s1 + _i;
    bvirt = _j - s1;
    _0 = s1 - (_j - bvirt) + (_i - bvirt);
    _i = _0 - t1;
    bvirt = _0 - _i;
    bd[1] = _0 - (_i + bvirt) + (bvirt - t1);
    bd3 = _j + _i;
    bvirt = bd3 - _j;
    bd[2] = _j - (bd3 - bvirt) + (_i - bvirt);
    bd[3] = bd3;

    const finlen = sum(
        sum(
            negate(liftadapt(bc[0..4], cd[0..4], bd[0..4], dez, bez, -cez, aex, aey, aez, adet[0..1152]), adet[0..1152]), adet[0..1152],
            liftadapt(cd[0..4], da[0..4], ac[0..4], aez, cez, dez, bex, bey, bez, bdet[0..1152]), bdet[0..1152], abdet[0..2304]), abdet[0..2304],
        sum(
            negate(liftadapt(da[0..4], ab[0..4], bd[0..4], bez, dez, aez, cex, cey, cez, cdet[0..1152]), cdet[0..1152]), cdet[0..1152],
            liftadapt(ab[0..4], bc[0..4], ac[0..4], cez, aez, -bez, dex, dey, dez, ddet[0..1152]), ddet[0..1152], cddet[0..2304]), cddet[0..2304], fin[0..1152]);

    let det = estimate(finlen, fin[0..1152]);
    let errbound = isperrboundB * permanent;
    if (det >= errbound || -det >= errbound) {
        return det;
    }

    bvirt = ax - aex;
    aextail = ax - (aex + bvirt) + (bvirt - ex);
    bvirt = ay - aey;
    aeytail = ay - (aey + bvirt) + (bvirt - ey);
    bvirt = az - aez;
    aeztail = az - (aez + bvirt) + (bvirt - ez);
    bvirt = bx - bex;
    bextail = bx - (bex + bvirt) + (bvirt - ex);
    bvirt = by - bey;
    beytail = by - (bey + bvirt) + (bvirt - ey);
    bvirt = bz - bez;
    beztail = bz - (bez + bvirt) + (bvirt - ez);
    bvirt = cx - cex;
    cextail = cx - (cex + bvirt) + (bvirt - ex);
    bvirt = cy - cey;
    ceytail = cy - (cey + bvirt) + (bvirt - ey);
    bvirt = cz - cez;
    ceztail = cz - (cez + bvirt) + (bvirt - ez);
    bvirt = dx - dex;
    dextail = dx - (dex + bvirt) + (bvirt - ex);
    bvirt = dy - dey;
    deytail = dy - (dey + bvirt) + (bvirt - ey);
    bvirt = dz - dez;
    deztail = dz - (dez + bvirt) + (bvirt - ez);
    if (aextail == 0 && aeytail == 0 && aeztail == 0 &&
        bextail == 0 && beytail == 0 && beztail == 0 &&
        cextail == 0 && ceytail == 0 && ceztail == 0 &&
        dextail == 0 && deytail == 0 && deztail == 0) {
        return det;
    }

    errbound = isperrboundC * permanent + resulterrbound * fabs(det);

    const abeps = (aex * beytail + bey * aextail) - (aey * bextail + bex * aeytail);
    const bceps = (bex * ceytail + cey * bextail) - (bey * cextail + cex * beytail);
    const cdeps = (cex * deytail + dey * cextail) - (cey * dextail + dex * ceytail);
    const daeps = (dex * aeytail + aey * dextail) - (dey * aextail + aex * deytail);
    const aceps = (aex * ceytail + cey * aextail) - (aey * cextail + cex * aeytail);
    const bdeps = (bex * deytail + dey * bextail) - (bey * dextail + dex * beytail);
    det +=
        (((bex * bex + bey * bey + bez * bez) * ((cez * daeps + dez * aceps + aez * cdeps) +
        (ceztail * da3 + deztail * ac3 + aeztail * cd3)) + (dex * dex + dey * dey + dez * dez) *
        ((aez * bceps - bez * aceps + cez * abeps) + (aeztail * bc3 - beztail * ac3 + ceztail * ab3))) -
        ((aex * aex + aey * aey + aez * aez) * ((bez * cdeps - cez * bdeps + dez * bceps) +
        (beztail * cd3 - ceztail * bd3 + deztail * bc3)) + (cex * cex + cey * cey + cez * cez) *
        ((dez * abeps + aez * bdeps + bez * daeps) + (deztail * ab3 + aeztail * bd3 + beztail * da3)))) +
        2 * (((bex * bextail + bey * beytail + bez * beztail) * (cez * da3 + dez * ac3 + aez * cd3) +
        (dex * dextail + dey * deytail + dez * deztail) * (aez * bc3 - bez * ac3 + cez * ab3)) -
        ((aex * aextail + aey * aeytail + aez * aeztail) * (bez * cd3 - cez * bd3 + dez * bc3) +
        (cex * cextail + cey * ceytail + cez * ceztail) * (dez * ab3 + aez * bd3 + bez * da3)));

    if (det >= errbound || -det >= errbound) {
        return det;
    }

    return insphereexact(ax, ay, az, bx, by, bz, cx, cy, cz, dx, dy, dz, ex, ey, ez);
}

/// Adaptive exact 3D insphere test.
///
/// Returns a positive value if point `e` lies inside the sphere passing through `a`, `b`, `c`, and `d`
/// (assuming positive `orient3d(a, b, c, d)`), a negative value if `e` lies outside,
/// or zero if the five points are cospherical.
pub fn insphere(
    ax: f64, ay: f64, az: f64,
    bx: f64, by: f64, bz: f64,
    cx: f64, cy: f64, cz: f64,
    dx: f64, dy: f64, dz: f64,
    ex: f64, ey: f64, ez: f64,
) -> f64 {
    const aex = ax - ex;
    const bex = bx - ex;
    const cex = cx - ex;
    const dex = dx - ex;
    const aey = ay - ey;
    const bey = by - ey;
    const cey = cy - ey;
    const dey = dy - ey;
    const aez = az - ez;
    const bez = bz - ez;
    const cez = cz - ez;
    const dez = dz - ez;

    const aexbey = aex * bey;
    const bexaey = bex * aey;
    const ab = aexbey - bexaey;
    const bexcey = bex * cey;
    const cexbey = cex * bey;
    const bc = bexcey - cexbey;
    const cexdey = cex * dey;
    const dexcey = dex * cey;
    const cd = cexdey - dexcey;
    const dexaey = dex * aey;
    const aexdey = aex * dey;
    const da = dexaey - aexdey;
    const aexcey = aex * cey;
    const cexaey = cex * aey;
    const ac = aexcey - cexaey;
    const bexdey = bex * dey;
    const dexbey = dex * bey;
    const bd = bexdey - dexbey;

    const alift = aex * aex + aey * aey + aez * aez;
    const blift = bex * bex + bey * bey + bez * bez;
    const clift = cex * cex + cey * cey + cez * cez;
    const dlift = dex * dex + dey * dey + dez * dez;

    const det =
        (clift * (dez * ab + aez * bd + bez * da) - dlift * (aez * bc - bez * ac + cez * ab)) +
        (alift * (bez * cd - cez * bd + dez * bc) - blift * (cez * da + dez * ac + aez * cd));

    const aezplus = fabs(aez);
    const bezplus = fabs(bez);
    const cezplus = fabs(cez);
    const dezplus = fabs(dez);
    const aexbeyplus = fabs(aexbey) + fabs(bexaey);
    const bexceyplus = fabs(bexcey) + fabs(cexbey);
    const cexdeyplus = fabs(cexdey) + fabs(dexcey);
    const dexaeyplus = fabs(dexaey) + fabs(aexdey);
    const aexceyplus = fabs(aexcey) + fabs(cexaey);
    const bexdeyplus = fabs(bexdey) + fabs(dexbey);
    const permanent =
        (cexdeyplus * bezplus + bexdeyplus * cezplus + bexceyplus * dezplus) * alift +
        (dexaeyplus * cezplus + aexceyplus * dezplus + cexdeyplus * aezplus) * blift +
        (aexbeyplus * dezplus + bexdeyplus * aezplus + dexaeyplus * bezplus) * clift +
        (bexceyplus * aezplus + aexceyplus * bezplus + aexbeyplus * cezplus) * dlift;

    const errbound = isperrboundA * permanent;
    if (det > errbound || -det > errbound) {
        return det;
    }
    return -insphereadapt(ax, ay, az, bx, by, bz, cx, cy, cz, dx, dy, dz, ex, ey, ez, permanent);
}

/// Approximate (fast, non-robust) 3D insphere test.
pub fn inspherefast(
    ax: f64, ay: f64, az: f64,
    bx: f64, by: f64, bz: f64,
    cx: f64, cy: f64, cz: f64,
    dx: f64, dy: f64, dz: f64,
    ex: f64, ey: f64, ez: f64,
) -> f64 {
    const aex = ax - ex;
    const bex = bx - ex;
    const cex = cx - ex;
    const dex = dx - ex;
    const aey = ay - ey;
    const bey = by - ey;
    const cey = cy - ey;
    const dey = dy - ey;
    const aez = az - ez;
    const bez = bz - ez;
    const cez = cz - ez;
    const dez = dz - ez;

    const ab = aex * bey - bex * aey;
    const bc = bex * cey - cex * bey;
    const cd = cex * dey - dex * cey;
    const da = dex * aey - aex * dey;
    const ac = aex * cey - cex * aey;
    const bd = bex * dey - dex * bey;

    const abc = aez * bc - bez * ac + cez * ab;
    const bcd = bez * cd - cez * bd + dez * bc;
    const cda = cez * da + dez * ac + aez * cd;
    const dab = dez * ab + aez * bd + bez * da;

    const alift = aex * aex + aey * aey + aez * aez;
    const blift = bex * bex + bey * bey + bez * bez;
    const clift = cex * cex + cey * cey + cez * cez;
    const dlift = dex * dex + dey * dey + dez * dez;

    return (clift * dab - dlift * abc) + (alift * bcd - blift * cda);
}

