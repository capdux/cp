import { ManagedVec } from "cap:col";
// Secp256k1 ECMultContext & ECMultGenContext (wNAF scalar multiplication).
// 1:1 port of crates.io/libsecp256k1-core/src/ecmult.rs

import { Field } from "./field.cp";
import { Affine, AffineStorage, Jacobian, setTableGejVar, globalzSetTableGej } from "./group.cp";
import { Scalar } from "./scalar.cp";

pub const WINDOW_A: usize = 5;
pub const WINDOW_G: usize = 16;
pub const ECMULT_TABLE_SIZE_A: usize = 8;
pub const ECMULT_TABLE_SIZE_G: usize = 16384;
pub const WNAF_BITS: usize = 256;

/// Compute batch modular inverses of a slice of field elements using Montgomery's trick.
pub fn invAllVar(allocator: std.mem.Allocator, fields: []const Field): ![]Field {
    if (fields.len == 0) {
        return try unsafe { allocator.alloc(Field, 0) };
    }
    let ret = try unsafe { allocator.alloc(Field, fields.len) };
    ret[0] = fields[0];
    let i: usize = 1;
    while (i < fields.len) : (i += 1) {
        ret[i] = ret[i - 1].mul(fields[i]);
    }
    let u = ret[fields.len - 1].invVar();
    let j: usize = fields.len - 1;
    while (j > 0) : (j -= 1) {
        ret[j] = ret[j - 1].mul(u);
        u.mulAssign(fields[j]);
    }
    ret[0] = u;
    return ret;
}

/// Convert a batch of Jacobian points to Affine points using a single field inversion.
pub fn setAllGejVar(allocator: std.mem.Allocator, a: []const Jacobian): ![]Affine {
    let az = ManagedVec<Field>.init(allocator);
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!a[i].isInfinity()) {
            try az.push(a[i].z);
        }
    }
    let azi = try invAllVar(allocator, az.items);
    defer { unsafe { allocator.free(azi); } }

    let ret = try unsafe { allocator.alloc(Affine, a.len) };
    let count: usize = 0;
    i = 0;
    while (i < a.len) : (i += 1) {
        ret[i] = Affine.default();
        ret[i].infinity = a[i].infinity;
        if (!a[i].isInfinity()) {
            ret[i].setGejZinv(a[i], azi[count]);
            count += 1;
        }
    }
    return ret;
}

/// Compute odd multiples [1*a, 3*a, 5*a, ...] in Jacobian coordinates with Z-ratios.
pub fn oddMultiplesTable(prej: []Jacobian, zr: []Field, a: Jacobian) {
    let d = a.doubleVar(null);
    let d_ge = Affine {
        x: d.x,
        y: d.y,
        infinity: false,
    };

    let a_ge = Affine.default();
    a_ge.setGejZinv(a, d.z);
    prej[0] = Jacobian { x: a_ge.x, y: a_ge.y, z: a.z, infinity: false };

    zr[0] = d.z;
    let i: usize = 1;
    while (i < prej.len) : (i += 1) {
        prej[i] = prej[i - 1].addGeVar(d_ge, &zr[i]);
    }
    let last_idx: usize = prej.len - 1;
    let last_j = prej[last_idx];
    last_j.z = last_j.z.mul(d.z);
    prej[last_idx] = last_j;
}

fn oddMultiplesTableStorageVar(allocator: std.mem.Allocator, pre: []AffineStorage, a: Jacobian): !void {
    let prej = try unsafe { allocator.alloc(Jacobian, pre.len) };
    defer { unsafe { allocator.free(prej); } }
    let prea = try unsafe { allocator.alloc(Affine, pre.len) };
    defer { unsafe { allocator.free(prea); } }
    let zr = try unsafe { allocator.alloc(Field, pre.len) };
    defer { unsafe { allocator.free(zr); } }

    let i: usize = 0;
    while (i < pre.len) : (i += 1) {
        prej[i] = Jacobian.default();
        prea[i] = Affine.default();
        zr[i] = Field.default();
    }

    oddMultiplesTable(prej, zr, a);
    setTableGejVar(prea, prej, zr);

    i = 0;
    while (i < pre.len) : (i += 1) {
        pre[i] = prea[i].toStorage();
    }
}

fn oddMultiplesTableGlobalzWindowa(
    pre: *[ECMULT_TABLE_SIZE_A]Affine,
    globalz: *Field,
    a: Jacobian,
) {
    let prej: [ECMULT_TABLE_SIZE_A]Jacobian = [Jacobian.default(); ECMULT_TABLE_SIZE_A];
    let zr: [ECMULT_TABLE_SIZE_A]Field = [Field.default(); ECMULT_TABLE_SIZE_A];
    oddMultiplesTable(&prej, &zr, a);
    globalzSetTableGej(pre, globalz, &prej, &zr);
}

fn tableGetGe(r: *Affine, pre: []const Affine, n: i32) {
    if (n > 0) {
        let idx: usize = @as(usize, @intCast(@divTrunc(n - 1, 2)));
        r.* = pre[idx];
    } else {
        let idx: usize = @as(usize, @intCast(@divTrunc(-n - 1, 2)));
        r.* = pre[idx].neg();
    }
}

fn tableGetGeConst(r: *Affine, pre: []const Affine, n: i32) {
    let abs_n: i32 = if (n > 0) { n } else { -n };
    let idx_n: usize = @as(usize, @intCast(@divTrunc(abs_n, 2)));
    let m: usize = 0;
    while (m < pre.len) : (m += 1) {
        let flag: bool = (m == idx_n);
        r.x.cmov(pre[m].x, flag);
        r.y.cmov(pre[m].y, flag);
    }
    r.infinity = false;
    let neg_y = r.y.neg(1);
    r.y.cmov(neg_y, n != abs_n);
}

fn tableGetGeStorage(r: *Affine, pre: []const AffineStorage, n: i32) {
    if (n > 0) {
        let idx: usize = @as(usize, @intCast(@divTrunc(n - 1, 2)));
        r.* = pre[idx].toAffine();
    } else {
        let idx: usize = @as(usize, @intCast(@divTrunc(-n - 1, 2)));
        r.* = pre[idx].toAffine().neg();
    }
}

/// Convert scalar `a` to width-`w` non-adjacent form (wNAF). Returns active bit count.
pub fn ecmultWnaf(wnaf: []i32, a: Scalar, w: usize): i32 {
    let s = Scalar { d: a.d };
    let last_set_bit: i32 = -1;
    let bit: usize = 0;
    let sign: i32 = 1;
    let carry: i32 = 0;

    let i: usize = 0;
    while (i < wnaf.len) : (i += 1) {
        wnaf[i] = 0;
    }

    if (s.bits(255, 1) > 0) {
        s = s.neg();
        sign = -1;
    }

    while (bit < wnaf.len) {
        if (s.bits(bit, 1) == @as(u32, @intCast(carry))) {
            bit += 1;
            continue;
        }
        let now: usize = w;
        if (now > wnaf.len - bit) {
            now = wnaf.len - bit;
        }
        let word: i32 = @as(i32, @intCast(s.bitsVar(bit, now))) + carry;
        let w_m1: u5 = @as(u5, @truncate(w - 1));
        let w_u5: u5 = @as(u5, @truncate(w));
        carry = (word >> w_m1) & 1;
        word -= carry << w_u5;
        wnaf[bit] = sign * word;
        last_set_bit = @as(i32, @intCast(bit));
        bit += now;
    }
    return last_set_bit + 1;
}

/// Constant-time wNAF encoding returning skew (1 or 2).
pub fn ecmultWnafConst(wnaf: []i32, a: Scalar, w: usize): i32 {
    let s = Scalar { d: a.d };
    let word: usize = 0;
    let flip: bool = s.isHigh();
    let bit: bool = flip != !s.isEven();
    let neg_s = s.neg();
    let not_neg_one: bool = !neg_s.isOne();
    s.caddBit(if (bit) { @as(usize, 1) } else { @as(usize, 0) }, not_neg_one);

    let global_sign: i32 = if (flip) { -1 } else { 1 };
    s.condNegAssign(flip);
    if (!not_neg_one) {
        global_sign = -global_sign;
    }
    let skew: i32 = if (bit) { 2 } else { 1 };

    let u_last: i32 = @as(i32, @intCast(s.shrInt(w)));
    let u: i32 = 0;
    let w_u5: u5 = @as(u5, @truncate(w));
    while (word * w < WNAF_BITS) {
        u = @as(i32, @intCast(s.shrInt(w)));
        let even: bool = (u & 1) == 0;
        let sign: i32 = if (u_last > 0) { 1 } else { -1 };
        if (even) {
            u += sign;
            u_last -= sign * (@as(i32, 1) << w_u5);
        }
        wnaf[word] = u_last * global_sign;
        word += 1;
        u_last = u;
    }
    wnaf[word] = u * global_sign;
    return skew;
}

/// Context for accelerating `na * A + ng * G` and constant-time `scalar * A`.
pub struct ECMultContext {
    pub pre_g: []AffineStorage,
    pub window_g: usize,

    pub static fn initWithWindow(allocator: std.mem.Allocator, window_g: usize): !ECMultContext {
        let shift: u5 = @as(u5, @truncate(window_g - 2));
        let table_len: usize = @as(usize, 1) << shift;
        let pre_g = try unsafe { allocator.alloc(AffineStorage, table_len) };
        errdefer { unsafe { allocator.free(pre_g); } }
        let i: usize = 0;
        while (i < table_len) : (i += 1) {
            pre_g[i] = AffineStorage.default();
        }
        let gj = Jacobian.fromGe(Affine.generator());
        try oddMultiplesTableStorageVar(allocator, pre_g, gj);
        return ECMultContext {
            pre_g: pre_g,
            window_g: window_g,
        };
    }

    pub static fn newBoxed(allocator: std.mem.Allocator): !ECMultContext {
        return ECMultContext.initWithWindow(allocator, WINDOW_G);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.pre_g); }
    }

    /// Compute `r = na * a + ng * G`.
    pub fn ecmult(r: *Jacobian, a: Jacobian, na: Scalar, ng: Scalar) {
        let tmpa = Affine.default();
        let pre_a: [ECMULT_TABLE_SIZE_A]Affine = [Affine.default(); ECMULT_TABLE_SIZE_A];
        let z = Field.default();
        let wnaf_na: [256]i32 = [0; 256];
        let wnaf_ng: [256]i32 = [0; 256];

        let bits_na: i32 = ecmultWnaf(&wnaf_na, na, WINDOW_A);
        let bits: i32 = bits_na;
        oddMultiplesTableGlobalzWindowa(&pre_a, &z, a);

        let bits_ng: i32 = ecmultWnaf(&wnaf_ng, ng, _.window_g);
        if (bits_ng > bits) {
            bits = bits_ng;
        }

        r.setInfinity();
        let i: i32 = bits - 1;
        while (i >= 0) : (i -= 1) {
            r.* = r.doubleVar(null);
            let idx: usize = @as(usize, @intCast(i));
            let n_a: i32 = wnaf_na[idx];
            if (i < bits_na && n_a != 0) {
                tableGetGe(&tmpa, &pre_a, n_a);
                r.* = r.addGeVar(tmpa, null);
            }
            let n_g: i32 = wnaf_ng[idx];
            if (i < bits_ng && n_g != 0) {
                tableGetGeStorage(&tmpa, _.pre_g, n_g);
                r.* = r.addZinvVar(tmpa, z);
            }
        }
        if (!r.isInfinity()) {
            r.z.mulAssign(z);
        }
    }

    /// Constant-time scalar multiplication `r = scalar * a`.
    pub fn ecmultConst(r: *Jacobian, a: Affine, scalar: Scalar) {
        const wnaf_size: usize = (WNAF_BITS + (WINDOW_A - 1) - 1) / (WINDOW_A - 1);
        let tmpa = Affine.default();
        let pre_a: [ECMULT_TABLE_SIZE_A]Affine = [Affine.default(); ECMULT_TABLE_SIZE_A];
        let z = Field.default();
        let wnaf_1: [1 + wnaf_size]i32 = [0; 1 + wnaf_size];

        let skew_1: i32 = ecmultWnafConst(&wnaf_1, scalar, WINDOW_A - 1);

        r.setGe(a);
        oddMultiplesTableGlobalzWindowa(&pre_a, &z, r.*);
        let k: usize = 0;
        while (k < ECMULT_TABLE_SIZE_A) : (k += 1) {
            pre_a[k].y.normalizeWeak();
        }

        let first_w: i32 = wnaf_1[wnaf_size];
        tableGetGeConst(&tmpa, &pre_a, first_w);
        r.setGe(tmpa);

        let idx: usize = wnaf_size;
        while (idx > 0) {
            idx -= 1;
            let d: usize = 0;
            while (d < WINDOW_A - 1) : (d += 1) {
                let r2 = r.*;
                r.doubleNonzeroInPlace(r2, null);
            }
            let n: i32 = wnaf_1[idx];
            tableGetGeConst(&tmpa, &pre_a, n);
            r.* = r.addGe(tmpa);
        }

        r.z.mulAssign(z);

        let correction = Affine { x: a.x, y: a.y, infinity: a.infinity };
        let tmpj = Jacobian.fromGe(correction);
        tmpj = tmpj.doubleVar(null);
        correction.setGej(tmpj);
        let correction_1_stor = a.toStorage();
        let a2_stor = correction.toStorage();
        correction_1_stor.cmov(a2_stor, skew_1 == 2);

        correction = correction_1_stor.toAffine().neg();
        r.* = r.addGe(correction);
    }
}

pub fn genBlind(): Scalar {
    return Scalar {
        d: [
            2217680822, 850875797, 1046150361, 1330484644,
            4015777837, 2466086288, 2052467175, 2084507480,
        ],
    };
}

pub fn genInitial(): Jacobian {
    return Jacobian {
        x: Field.newRaw(
            586608, 43357028, 207667908, 262670128, 142222828,
            38529388, 267186148, 45417712, 115291924, 13447464,
        ),
        y: Field.newRaw(
            12696548, 208302564, 112025180, 191752716, 143238548,
            145482948, 228906000, 69755164, 243572800, 210897016,
        ),
        z: Field.newRaw(
            3685368, 75404844, 20246216, 5748944, 73206666,
            107661790, 110806176, 73488774, 5707384, 104448710,
        ),
        infinity: false,
    };
}

/// Context for accelerating constant-time `gn * G` generator multiplication.
pub struct ECMultGenContext {
    pub prec: []AffineStorage,
    pub blind: Scalar,
    pub initial: Jacobian,

    pub static fn newBoxed(allocator: std.mem.Allocator): !ECMultGenContext {
        let prec = try unsafe { allocator.alloc(AffineStorage, 64 * 16) };
        errdefer { unsafe { allocator.free(prec); } }

        let gj = Jacobian.fromGe(Affine.generator());
        let nums_str = "The scalar for this x is unknown";
        let nums_32: [32]u8 = [0; 32];
        let k: usize = 0;
        while (k < 32) : (k += 1) {
            nums_32[k] = nums_str[k];
        }
        let nums_x = Field.default();
        * = nums_x.setB32(nums_32);
        let nums_ge = Affine.default();
        * = nums_ge.setXoVar(nums_x, false);
        let nums_gej = Jacobian.fromGe(nums_ge);
        nums_gej = nums_gej.addGeVar(Affine.generator(), null);

        let precj = try unsafe { allocator.alloc(Jacobian, 1024) };
        defer { unsafe { allocator.free(precj); } }
        let gbase = gj;
        let numsbase = nums_gej;
        let j: usize = 0;
        while (j < 64) : (j += 1) {
            precj[j * 16] = numsbase;
            let i: usize = 1;
            while (i < 16) : (i += 1) {
                precj[j * 16 + i] = precj[j * 16 + i - 1].addVar(gbase, null);
            }
            let d: usize = 0;
            while (d < 4) : (d += 1) {
                gbase = gbase.doubleVar(null);
            }
            numsbase = numsbase.doubleVar(null);
            if (j == 62) {
                numsbase = numsbase.neg();
                numsbase = numsbase.addVar(nums_gej, null);
            }
        }
        let prec_aff = try setAllGejVar(allocator, precj);
        defer { unsafe { allocator.free(prec_aff); } }

        j = 0;
        while (j < 64) : (j += 1) {
            let i: usize = 0;
            while (i < 16) : (i += 1) {
                prec[j * 16 + i] = prec_aff[j * 16 + i].toStorage();
            }
        }

        return ECMultGenContext {
            prec: prec,
            blind: genBlind(),
            initial: genInitial(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.prec); }
    }

    /// Compute `r = gn * G` in constant time using the precomputed 64x16 table.
    pub fn ecmultGen(r: *Jacobian, gn: Scalar) {
        let adds = AffineStorage.default();
        r.* = _.initial;
        let gnb = gn.add(_.blind);
        let add = Affine.default();
        add.infinity = false;

        let j: usize = 0;
        while (j < 64) : (j += 1) {
            let bits: u32 = gnb.bits(j * 4, 4);
            let i: usize = 0;
            while (i < 16) : (i += 1) {
                adds.cmov(_.prec[j * 16 + i], @as(u32, @intCast(i)) == bits);
            }
            add = adds.toAffine();
            r.* = r.addGe(add);
        }
        add.clear();
        gnb.clear();
    }
}
