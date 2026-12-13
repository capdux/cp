// Pure CP port of robust expansion arithmetic & types (crates.io/robust@1.2.0)
//
// Jonathan Richard Shewchuk's exact adaptive floating-point expansion arithmetic
// (Two-Sum, Two-Diff, Dekker Split, Two-Product, Scale-Expansion, Fast-Expansion-Sum).

/// A two-dimensional Cartesian coordinate `(x, y)`.
pub struct Coord {
    x: f64;
    y: f64;

    /// Creates a 2D coordinate from `f64` values.
    pub static fn new(x: f64, y: f64): Coord {
        return Coord { x: x, y: y };
    }

    /// Creates a 2D coordinate from `f32` values (exact IEEE 754 widening).
    pub static fn fromF32(x: f32, y: f32): Coord {
        return Coord { x: x as f64, y: y as f64 };
    }
}

/// A three-dimensional Cartesian coordinate `(x, y, z)`.
pub struct Coord3D {
    x: f64;
    y: f64;
    z: f64;

    /// Creates a 3D coordinate from `f64` values.
    pub static fn new(x: f64, y: f64, z: f64): Coord3D {
        return Coord3D { x: x, y: y, z: z };
    }

    /// Creates a 3D coordinate from `f32` values (exact IEEE 754 widening).
    pub static fn fromF32(x: f32, y: f32, z: f32): Coord3D {
        return Coord3D { x: x as f64, y: y as f64, z: z as f64 };
    }
}

/// 2-component exact floating-point expansion `(a, b)`.
pub struct F2 {
    a: f64;
    b: f64;
}

/// 3-component exact floating-point expansion `(a, b, c)`.
pub struct F3 {
    a: f64;
    b: f64;
    c: f64;
}

/// 4-component exact floating-point expansion `(a, b, c, d)`.
pub struct F4 {
    a: f64;
    b: f64;
    c: f64;
    d: f64;
}

// Precomputed Shewchuk exactinit constants for IEEE 754 binary64 (f64).
pub const SPLITTER: f64 = 134217729.0;
pub const EPSILON: f64 = 0.00000000000000011102230246251565;
pub const RESULTERRBOUND: f64 = (3.0 + 8.0 * EPSILON) * EPSILON;
pub const CCWERRBOUND_B: f64 = (2.0 + 12.0 * EPSILON) * EPSILON;
pub const CCWERRBOUND_C: f64 = (9.0 + 64.0 * EPSILON) * EPSILON * EPSILON;
pub const O3DERRBOUND_A: f64 = (7.0 + 56.0 * EPSILON) * EPSILON;
pub const O3DERRBOUND_B: f64 = (3.0 + 28.0 * EPSILON) * EPSILON;
pub const O3DERRBOUND_C: f64 = (26.0 + 288.0 * EPSILON) * EPSILON * EPSILON;
pub const ICCERRBOUND_A: f64 = (10.0 + 96.0 * EPSILON) * EPSILON;
pub const ICCERRBOUND_B: f64 = (4.0 + 48.0 * EPSILON) * EPSILON;
pub const ICCERRBOUND_C: f64 = (44.0 + 576.0 * EPSILON) * EPSILON * EPSILON;
pub const ISPERRBOUND_A: f64 = (16.0 + 224.0 * EPSILON) * EPSILON;
pub const ISPERRBOUND_B: f64 = (5.0 + 72.0 * EPSILON) * EPSILON;
pub const ISPERRBOUND_C: f64 = (71.0 + 1408.0 * EPSILON) * EPSILON * EPSILON;

/// Returns `|x|`.
pub fn absF64(x: f64): f64 {
    return @abs(x);
}

/// Dekker split of an `f64` into `(hi, lo)` with `a = hi + lo`.
pub fn split(a: f64): F2 {
    const c = SPLITTER * a;
    const abig = c - a;
    const ahi = c - abig;
    const alo = a - ahi;
    return F2 { a: ahi, b: alo };
}

/// Computes the exact rounding tail of `x = a * b`.
pub fn twoProductTail(a: f64, b: f64, x: f64): f64 {
    const sa = split(a);
    const sb = split(b);
    const err1 = x - (sa.a * sb.a);
    const err2 = err1 - (sa.b * sb.a);
    const err3 = err2 - (sa.a * sb.b);
    return (sa.b * sb.b) - err3;
}

/// Exact product `a * b = x + y` returned as `F2 { a: x, b: y }`.
pub fn twoProduct(a: f64, b: f64): F2 {
    const x = a * b;
    return F2 { a: x, b: twoProductTail(a, b, x) };
}

/// Exact product `a * b` using pre-split `(bhi, blo)`.
pub fn twoProductPresplit(a: f64, b: f64, bhi: f64, blo: f64): F2 {
    const x = a * b;
    const sa = split(a);
    const err1 = x - sa.a * bhi;
    const err2 = err1 - sa.b * bhi;
    const err3 = err2 - sa.a * blo;
    const y = sa.b * blo - err3;
    return F2 { a: x, b: y };
}

/// Exact rounding tail of `x = a - b`.
pub fn twoDiffTail(a: f64, b: f64, x: f64): f64 {
    const bvirt = a - x;
    const avirt = x + bvirt;
    const bround = bvirt - b;
    const around = a - avirt;
    return around + bround;
}

/// Exact difference `a - b = x + y` returned as `F2 { a: x, b: y }`.
pub fn twoDiff(a: f64, b: f64): F2 {
    const x = a - b;
    return F2 { a: x, b: twoDiffTail(a, b, x) };
}

/// Exact rounding tail of `x = a + b`.
pub fn twoSumTail(a: f64, b: f64, x: f64): f64 {
    const bvirt = x - a;
    const avirt = x - bvirt;
    const bround = b - bvirt;
    const around = a - avirt;
    return around + bround;
}

/// Exact sum `a + b = x + y` returned as `F2 { a: x, b: y }`.
pub fn twoSum(a: f64, b: f64): F2 {
    const x = a + b;
    return F2 { a: x, b: twoSumTail(a, b, x) };
}

/// Fast exact rounding tail of `x = a + b` assuming `|a| >= |b|`.
pub fn fastTwoSumTail(a: f64, b: f64, x: f64): f64 {
    const bvirt = x - a;
    return b - bvirt;
}

/// Fast exact sum `a + b = x + y` assuming `|a| >= |b|`.
pub fn fastTwoSum(a: f64, b: f64): F2 {
    const x = a + b;
    return F2 { a: x, b: fastTwoSumTail(a, b, x) };
}

/// Exact rounding tail of `x = a * a`.
pub fn squareTail(a: f64, x: f64): f64 {
    const sa = split(a);
    const err1 = x - sa.a * sa.a;
    const err3 = err1 - (sa.a + sa.a) * sa.b;
    return sa.b * sa.b - err3;
}

/// Exact square `a * a = x + y`.
pub fn square(a: f64): F2 {
    const x = a * a;
    return F2 { a: x, b: squareTail(a, x) };
}

/// Computes `(a1 + a0) - b` as a 3-component expansion `(x2, x1, x0)`.
pub fn twoOneDiff(a1: f64, a0: f64, b: f64): F3 {
    const d0 = twoDiff(a0, b);
    const s1 = twoSum(a1, d0.a);
    return F3 { a: s1.a, b: s1.b, c: d0.b };
}

/// Computes `(a1 + a0) - (b1 + b0)` as a 4-component expansion `(x3, x2, x1, x0)`.
pub fn twoTwoDiff(a1: f64, a0: f64, b1: f64, b0: f64): F4 {
    const r0 = twoOneDiff(a1, a0, b0);
    const r1 = twoOneDiff(r0.a, r0.b, b1);
    return F4 { a: r1.a, b: r1.b, c: r1.c, d: r0.c };
}

/// Computes `(a1 + a0) + b` as a 3-component expansion `(x2, x1, x0)`.
pub fn twoOneSum(a1: f64, a0: f64, b: f64): F3 {
    const s0 = twoSum(a0, b);
    const s1 = twoSum(a1, s0.a);
    return F3 { a: s1.a, b: s1.b, c: s0.b };
}

/// Computes `(a1 + a0) + (b1 + b0)` as a 4-component expansion `(x3, x2, x1, x0)`.
pub fn twoTwoSum(a1: f64, a0: f64, b1: f64, b0: f64): F4 {
    const r0 = twoOneSum(a1, a0, b0);
    const r1 = twoOneSum(r0.a, r0.b, b1);
    return F4 { a: r1.a, b: r1.b, c: r1.c, d: r0.c };
}

/// Computes `(a1 + a0) * b` as a 4-component expansion `(x3, x2, x1, x0)`.
pub fn twoOneProduct(a1: f64, a0: f64, b: f64): F4 {
    const sb = split(b);
    const p0 = twoProductPresplit(a0, b, sb.a, sb.b);
    const p1 = twoProductPresplit(a1, b, sb.a, sb.b);
    const s1 = twoSum(p0.a, p1.b);
    const s2 = fastTwoSum(p1.a, s1.a);
    return F4 { a: s2.a, b: s2.b, c: s1.b, d: p0.b };
}

/// Approximates an expansion `e` by summing its components from smallest to largest.
pub fn estimate(e: []const f64): f64 {
    let q = e[0];
    let i: usize = 1;
    while (i < e.len) {
        q += e[i];
        i += 1;
    }
    return q;
}

/// Multiplies an expansion `e` by a scalar `b`, eliminating zero components into `h`.
pub fn scaleExpansionZeroelim(e: []const f64, b: f64, h: []f64): usize {
    const sb = split(b);
    const init_p = twoProductPresplit(e[0], b, sb.a, sb.b);
    let q_val = init_p.a;
    let hh = init_p.b;
    let hindex: usize = 0;
    if (hh != 0.0) {
        h[hindex] = hh;
        hindex += 1;
    }
    let eindex: usize = 1;
    while (eindex < e.len) {
        const enow = e[eindex];
        const prod = twoProductPresplit(enow, b, sb.a, sb.b);
        const s1 = twoSum(q_val, prod.b);
        if (s1.b != 0.0) {
            h[hindex] = s1.b;
            hindex += 1;
        }
        const s2 = fastTwoSum(prod.a, s1.a);
        q_val = s2.a;
        if (s2.b != 0.0) {
            h[hindex] = s2.b;
            hindex += 1;
        }
        eindex += 1;
    }
    if (q_val != 0.0 or hindex == 0) {
        h[hindex] = q_val;
        hindex += 1;
    }
    return hindex;
}

/// Sums two non-overlapping expansions `e` and `f`, eliminating zero components into `h`.
pub fn fastExpansionSumZeroelim(e: []const f64, f: []const f64, h: []f64): usize {
    let enow = e[0];
    let fnow = f[0];
    let eindex: usize = 0;
    let findex: usize = 0;
    let q_val: f64 = 0.0;
    let hh: f64 = 0.0;

    if ((fnow > enow) == (fnow > -enow)) {
        q_val = enow;
        eindex += 1;
    } else {
        q_val = fnow;
        findex += 1;
    }

    let hindex: usize = 0;
    if (eindex < e.len and findex < f.len) {
        enow = e[eindex];
        fnow = f[findex];
        if ((fnow > enow) == (fnow > -enow)) {
            const r = fastTwoSum(enow, q_val);
            q_val = r.a;
            hh = r.b;
            eindex += 1;
        } else {
            const r = fastTwoSum(fnow, q_val);
            q_val = r.a;
            hh = r.b;
            findex += 1;
        }
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }

        while (eindex < e.len and findex < f.len) {
            enow = e[eindex];
            fnow = f[findex];
            if ((fnow > enow) == (fnow > -enow)) {
                const r = twoSum(q_val, enow);
                q_val = r.a;
                hh = r.b;
                eindex += 1;
            } else {
                const r = twoSum(q_val, fnow);
                q_val = r.a;
                hh = r.b;
                findex += 1;
            }
            if (hh != 0.0) {
                h[hindex] = hh;
                hindex += 1;
            }
        }
    }

    while (eindex < e.len) {
        enow = e[eindex];
        const r = twoSum(q_val, enow);
        q_val = r.a;
        hh = r.b;
        eindex += 1;
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }
    }

    while (findex < f.len) {
        fnow = f[findex];
        const r = twoSum(q_val, fnow);
        q_val = r.a;
        hh = r.b;
        findex += 1;
        if (hh != 0.0) {
            h[hindex] = hh;
            hindex += 1;
        }
    }

    if (q_val != 0.0 or hindex == 0) {
        h[hindex] = q_val;
        hindex += 1;
    }
    return hindex;
}
