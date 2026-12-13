// Secp256k1 elliptic curve group arithmetic (Affine, Jacobian, AffineStorage).
// 1:1 port of crates.io/libsecp256k1-core/src/group.rs

import { Field, FieldStorage } from "./field.cp";

pub const CURVE_B: u32 = 7;

/// Compact storage for an affine group element.
pub struct AffineStorage {
    pub x: FieldStorage,
    pub y: FieldStorage,

    pub static fn default(): AffineStorage {
        return AffineStorage {
            x: FieldStorage.default(),
            y: FieldStorage.default(),
        };
    }

    pub static fn new(x: FieldStorage, y: FieldStorage): AffineStorage {
        return AffineStorage { x: x, y: y };
    }

    pub fn cmov(*_, a: AffineStorage, flag: bool) {
        _.x.cmov(a.x, flag);
        _.y.cmov(a.y, flag);
    }

    pub fn toAffine(): Affine {
        return Affine {
            x: _.x.toField(),
            y: _.y.toField(),
            infinity: false,
        };
    }

    pub fn eq(other: AffineStorage): bool {
        return _.x.eq(other.x) && _.y.eq(other.y);
    }
}

/// A group element of the secp256k1 curve in affine coordinates.
pub struct Affine {
    pub x: Field,
    pub y: Field,
    pub infinity: bool,

    pub static fn default(): Affine {
        return Affine {
            x: Field.default(),
            y: Field.default(),
            infinity: false,
        };
    }

    pub static fn new(x: Field, y: Field): Affine {
        return Affine {
            x: x,
            y: y,
            infinity: false,
        };
    }

    pub static fn infinityPoint(): Affine {
        return Affine {
            x: Field.new(0, 0, 0, 0, 0, 0, 0, 0),
            y: Field.new(0, 0, 0, 0, 0, 0, 0, 0),
            infinity: true,
        };
    }

    pub static fn generator(): Affine {
        return Affine.new(
            Field.new(0x79BE667E, 0xF9DCBBAC, 0x55A06295, 0xCE870B07, 0x029BFCDB, 0x2DCE28D9, 0x59F2815B, 0x16F81798),
            Field.new(0x483ADA77, 0x26A3C465, 0x5DA4FBFC, 0x0E1108A8, 0xFD17B448, 0xA6855419, 0x9C47D08F, 0xFB10D4B8),
        );
    }

    pub static fn fromGej(a: Jacobian): Affine {
        let r = Affine.default();
        r.setGej(a);
        return r;
    }

    pub static fn fromStorage(s: AffineStorage): Affine {
        return s.toAffine();
    }

    pub fn toStorage(): AffineStorage {
        let x = Field { n: _.x.n, magnitude: _.x.magnitude, normalized: _.x.normalized };
        let y = Field { n: _.y.n, magnitude: _.y.magnitude, normalized: _.y.normalized };
        x.normalize();
        y.normalize();
        return AffineStorage {
            x: x.toStorage(),
            y: y.toStorage(),
        };
    }

    pub fn setXy(*_, x: Field, y: Field) {
        _.infinity = false;
        _.x = x;
        _.y = y;
    }

    pub fn setXquad(*_, x: Field): bool {
        _.x = x;
        let x2 = x.sqr();
        let x3 = x.mul(x2);
        _.infinity = false;
        let c = Field.default();
        c.setInt(CURVE_B);
        c.addAssign(x3);
        let res = c.sqrt();
        _.y = res.val;
        return res.ok;
    }

    pub fn setXoVar(*_, x: Field, odd: bool): bool {
        if (!_.setXquad(x)) {
            return false;
        }
        _.y.normalizeVar();
        if (_.y.isOdd() != odd) {
            _.y = _.y.neg(1);
        }
        return true;
    }

    pub fn isInfinity(): bool {
        return _.infinity;
    }

    pub fn isValidVar(): bool {
        if (_.infinity) {
            return false;
        }
        let y2 = _.y.sqr();
        let x3 = _.x.sqr();
        x3.mulAssign(_.x);
        let c = Field.default();
        c.setInt(CURVE_B);
        x3.addAssign(c);
        x3.normalizeWeak();
        return y2.eqVar(x3);
    }

    pub fn negInPlace(*_, other: Affine) {
        _.x = other.x;
        _.y = other.y;
        _.infinity = other.infinity;
        _.y.normalizeWeak();
        _.y = _.y.neg(1);
    }

    pub fn neg(): Affine {
        let ret = Affine.default();
        ret.negInPlace(Affine { x: _.x, y: _.y, infinity: _.infinity });
        return ret;
    }

    pub fn setGej(*_, a: Jacobian) {
        _.infinity = a.infinity;
        let zinv = a.z.inv();
        let z2 = zinv.sqr();
        let z3 = zinv.mul(z2);
        _.x = a.x.mul(z2);
        _.y = a.y.mul(z3);
    }

    pub fn setGejVar(*_, a: Jacobian) {
        _.infinity = a.infinity;
        if (a.isInfinity()) {
            return;
        }
        let zinv = a.z.invVar();
        let z2 = zinv.sqr();
        let z3 = zinv.mul(z2);
        _.x = a.x.mul(z2);
        _.y = a.y.mul(z3);
    }

    pub fn setGejZinv(*_, a: Jacobian, zi: Field) {
        let zi2 = zi.sqr();
        let zi3 = zi2.mul(zi);
        _.x = a.x.mul(zi2);
        _.y = a.y.mul(zi3);
        _.infinity = a.infinity;
    }

    pub fn clear(*_) {
        _.infinity = false;
        _.x.clear();
        _.y.clear();
    }

    pub fn eq(other: Affine): bool {
        if (_.infinity != other.infinity) { return false; }
        if (_.infinity) { return true; }
        return _.x.eq(other.x) && _.y.eq(other.y);
    }
}

/// A group element of the secp256k1 curve in Jacobian coordinates.
pub struct Jacobian {
    pub x: Field,
    pub y: Field,
    pub z: Field,
    pub infinity: bool,

    pub static fn default(): Jacobian {
        return Jacobian {
            x: Field.default(),
            y: Field.default(),
            z: Field.default(),
            infinity: false,
        };
    }

    pub static fn new(x: Field, y: Field): Jacobian {
        return Jacobian {
            x: x,
            y: y,
            z: Field.new(0, 0, 0, 0, 0, 0, 0, 1),
            infinity: false,
        };
    }

    pub static fn infinityPoint(): Jacobian {
        return Jacobian {
            x: Field.new(0, 0, 0, 0, 0, 0, 0, 0),
            y: Field.new(0, 0, 0, 0, 0, 0, 0, 0),
            z: Field.new(0, 0, 0, 0, 0, 0, 0, 0),
            infinity: true,
        };
    }

    pub static fn fromGe(a: Affine): Jacobian {
        let r = Jacobian.default();
        r.setGe(a);
        return r;
    }

    pub fn setInfinity(*_) {
        _.infinity = true;
        _.x.clear();
        _.y.clear();
        _.z.clear();
    }

    pub fn setGe(*_, a: Affine) {
        _.infinity = a.infinity;
        _.x = a.x;
        _.y = a.y;
        _.z.setInt(1);
    }

    pub fn eqXVar(x: Field): bool {
        let r = _.z.sqr();
        r.mulAssign(x);
        return r.eqVar(_.x);
    }

    pub fn negInPlace(*_, a: Jacobian) {
        _.infinity = a.infinity;
        _.x = a.x;
        _.y = a.y;
        _.z = a.z;
        _.y.normalizeWeak();
        _.y = _.y.neg(1);
    }

    pub fn neg(): Jacobian {
        let ret = Jacobian.default();
        ret.negInPlace(Jacobian { x: _.x, y: _.y, z: _.z, infinity: _.infinity });
        return ret;
    }

    pub fn isInfinity(): bool {
        return _.infinity;
    }

    pub fn hasQuadYVar(): bool {
        if (_.infinity) {
            return false;
        }
        let yz = _.y.mul(_.z);
        return yz.isQuadVar();
    }

    pub fn doubleNonzeroInPlace(*_, a: Jacobian, rzr: (*Field)?) {
        _.doubleVarInPlace(a, rzr);
    }

    pub fn doubleVarInPlace(*_, a: Jacobian, rzr: (*Field)?) {
        _.infinity = a.infinity;
        if (_.infinity) {
            if (p := rzr) {
                p.setInt(1);
            }
            return;
        }

        if (p := rzr) {
            p.* = a.y;
            p.normalizeWeak();
            p.mulInt(2);
        }

        _.z = a.z.mul(a.y);
        _.z.mulInt(2);
        let t1 = a.x.sqr();
        t1.mulInt(3);
        let t2 = t1.sqr();
        let t3 = a.y.sqr();
        t3.mulInt(2);
        let t4 = t3.sqr();
        t4.mulInt(2);
        t3.mulAssign(a.x);
        _.x = t3;
        _.x.mulInt(4);
        _.x = _.x.neg(4);
        _.x.addAssign(t2);
        t2 = t2.neg(1);
        t3.mulInt(6);
        t3.addAssign(t2);
        _.y = t1.mul(t3);
        t2 = t4.neg(2);
        _.y.addAssign(t2);
    }

    pub fn doubleVar(rzr: (*Field)?): Jacobian {
        let ret = Jacobian.default();
        ret.doubleVarInPlace(Jacobian { x: _.x, y: _.y, z: _.z, infinity: _.infinity }, rzr);
        return ret;
    }

    pub fn addVarInPlace(*_, a: Jacobian, b: Jacobian, rzr: (*Field)?) {
        if (a.isInfinity()) {
            _.x = b.x;
            _.y = b.y;
            _.z = b.z;
            _.infinity = b.infinity;
            return;
        }
        if (b.isInfinity()) {
            if (p := rzr) {
                p.setInt(1);
            }
            _.x = a.x;
            _.y = a.y;
            _.z = a.z;
            _.infinity = a.infinity;
            return;
        }

        _.infinity = false;
        let z22 = b.z.sqr();
        let z12 = a.z.sqr();
        let fu1 = a.x.mul(z22);
        let fu2 = b.x.mul(z12);
        let s1 = a.y.mul(z22);
        s1.mulAssign(b.z);
        let s2 = b.y.mul(z12);
        s2.mulAssign(a.z);
        let h = fu1.neg(1);
        h.addAssign(fu2);
        let i = s1.neg(1);
        i.addAssign(s2);
        if (h.normalizesToZeroVar()) {
            if (i.normalizesToZeroVar()) {
                _.doubleVarInPlace(a, rzr);
            } else {
                if (p := rzr) {
                    p.setInt(0);
                }
                _.infinity = true;
            }
            return;
        }
        let fi2 = i.sqr();
        let h2 = h.sqr();
        let h3 = h.mul(h2);
        h.mulAssign(b.z);
        if (p := rzr) {
            p.* = h;
        }
        _.z = a.z.mul(h);
        let t = fu1.mul(h2);
        _.x = t;
        _.x.mulInt(2);
        _.x.addAssign(h3);
        _.x = _.x.neg(3);
        _.x.addAssign(fi2);
        _.y = _.x.neg(5);
        _.y.addAssign(t);
        _.y.mulAssign(i);
        h3.mulAssign(s1);
        h3 = h3.neg(1);
        _.y.addAssign(h3);
    }

    pub fn addVar(b: Jacobian, rzr: (*Field)?): Jacobian {
        let ret = Jacobian.default();
        ret.addVarInPlace(Jacobian { x: _.x, y: _.y, z: _.z, infinity: _.infinity }, b, rzr);
        return ret;
    }

    pub fn addGeInPlace(*_, a: Jacobian, b: Affine) {
        let fe1 = Field.new(0, 0, 0, 0, 0, 0, 0, 1);

        let zz = a.z.sqr();
        let fu1 = a.x;
        fu1.normalizeWeak();
        let fu2 = b.x.mul(zz);
        let s1 = a.y;
        s1.normalizeWeak();
        let s2 = b.y.mul(zz);
        s2.mulAssign(a.z);
        let t = fu1;
        t.addAssign(fu2);
        let m = s1;
        m.addAssign(s2);
        let rr = t.sqr();
        let m_alt = fu2.neg(1);
        let tt = fu1.mul(m_alt);
        rr.addAssign(tt);
        let degenerate: bool = m.normalizesToZero() && rr.normalizesToZero();
        let rr_alt = s1;
        rr_alt.mulInt(2);
        m_alt.addAssign(fu1);

        rr_alt.cmov(rr, !degenerate);
        m_alt.cmov(m, !degenerate);

        let n = m_alt.sqr();
        let q = n.mul(t);

        n = n.sqr();
        n.cmov(m, degenerate);
        t = rr_alt.sqr();
        _.z = a.z.mul(m_alt);
        let p_zero: bool = _.z.normalizesToZero();
        let infinity: bool = p_zero && !a.infinity;
        _.z.mulInt(2);
        q = q.neg(1);
        t.addAssign(q);
        t.normalizeWeak();
        _.x = t;
        t.mulInt(2);
        t.addAssign(q);
        t.mulAssign(rr_alt);
        t.addAssign(n);
        _.y = t.neg(3);
        _.y.normalizeWeak();
        _.x.mulInt(4);
        _.y.mulInt(4);

        _.x.cmov(b.x, a.infinity);
        _.y.cmov(b.y, a.infinity);
        _.z.cmov(fe1, a.infinity);
        _.infinity = infinity;
    }

    pub fn addGe(b: Affine): Jacobian {
        let ret = Jacobian.default();
        ret.addGeInPlace(Jacobian { x: _.x, y: _.y, z: _.z, infinity: _.infinity }, b);
        return ret;
    }

    pub fn addGeVarInPlace(*_, a: Jacobian, b: Affine, rzr: (*Field)?) {
        if (a.isInfinity()) {
            _.setGe(b);
            return;
        }
        if (b.isInfinity()) {
            if (p := rzr) {
                p.setInt(1);
            }
            _.x = a.x;
            _.y = a.y;
            _.z = a.z;
            _.infinity = a.infinity;
            return;
        }
        _.infinity = false;

        let z12 = a.z.sqr();
        let fu1 = a.x;
        fu1.normalizeWeak();
        let fu2 = b.x.mul(z12);
        let s1 = a.y;
        s1.normalizeWeak();
        let s2 = b.y.mul(z12);
        s2.mulAssign(a.z);
        let h = fu1.neg(1);
        h.addAssign(fu2);
        let i = s1.neg(1);
        i.addAssign(s2);
        if (h.normalizesToZeroVar()) {
            if (i.normalizesToZeroVar()) {
                _.doubleVarInPlace(a, rzr);
            } else {
                if (p := rzr) {
                    p.setInt(0);
                }
                _.infinity = true;
            }
            return;
        }
        if (p := rzr) {
            p.* = h;
        }
        _.z = a.z.mul(h);
        let h2 = h.sqr();
        let h3 = h.mul(h2);
        let t = fu1.mul(h2);
        _.x = t;
        _.x.mulInt(2);
        _.x.addAssign(h3);
        _.x = _.x.neg(3);
        _.x.addAssign(i.sqr());
        _.y = _.x.neg(5);
        _.y.addAssign(t);
        _.y.mulAssign(i);
        h3.mulAssign(s1);
        h3 = h3.neg(1);
        _.y.addAssign(h3);
    }

    pub fn addGeVar(b: Affine, rzr: (*Field)?): Jacobian {
        let ret = Jacobian.default();
        ret.addGeVarInPlace(Jacobian { x: _.x, y: _.y, z: _.z, infinity: _.infinity }, b, rzr);
        return ret;
    }

    pub fn addZinvVarInPlace(*_, a: Jacobian, b: Affine, bzinv: Field) {
        if (b.isInfinity()) {
            _.x = a.x;
            _.y = a.y;
            _.z = a.z;
            _.infinity = a.infinity;
            return;
        }
        if (a.isInfinity()) {
            _.infinity = b.infinity;
            let bzinv2 = bzinv.sqr();
            let bzinv3 = bzinv2.mul(bzinv);
            _.x = b.x.mul(bzinv2);
            _.y = b.y.mul(bzinv3);
            _.z.setInt(1);
            return;
        }
        _.infinity = false;

        let az = a.z.mul(bzinv);
        let z12 = az.sqr();
        let fu1 = a.x;
        fu1.normalizeWeak();
        let fu2 = b.x.mul(z12);
        let s1 = a.y;
        s1.normalizeWeak();
        let s2 = b.y.mul(z12);
        s2.mulAssign(az);
        let h = fu1.neg(1);
        h.addAssign(fu2);
        let i = s1.neg(1);
        i.addAssign(s2);
        if (h.normalizesToZeroVar()) {
            if (i.normalizesToZeroVar()) {
                _.doubleVarInPlace(a, null);
            } else {
                _.infinity = true;
            }
            return;
        }
        _.z = a.z.mul(h);
        let h2 = h.sqr();
        let h3 = h.mul(h2);
        let t = fu1.mul(h2);
        _.x = t;
        _.x.mulInt(2);
        _.x.addAssign(h3);
        _.x = _.x.neg(3);
        _.x.addAssign(i.sqr());
        _.y = _.x.neg(5);
        _.y.addAssign(t);
        _.y.mulAssign(i);
        h3.mulAssign(s1);
        h3 = h3.neg(1);
        _.y.addAssign(h3);
    }

    pub fn addZinvVar(b: Affine, bzinv: Field): Jacobian {
        let ret = Jacobian.default();
        ret.addZinvVarInPlace(Jacobian { x: _.x, y: _.y, z: _.z, infinity: _.infinity }, b, bzinv);
        return ret;
    }

    pub fn clear(*_) {
        _.infinity = false;
        _.x.clear();
        _.y.clear();
        _.z.clear();
    }

    pub fn rescale(*_, s: Field) {
        let zz = s.sqr();
        _.x.mulAssign(zz);
        _.y.mulAssign(zz);
        _.y.mulAssign(s);
        _.z.mulAssign(s);
    }
}

pub fn setTableGejVar(r: []Affine, a: []const Jacobian, zr: []const Field) {
    let i: usize = r.len;
    if (i == 0) { return; }
    i -= 1;
    let zi = a[i].z.invVar();
    let item = Affine.default();
    item.setGejZinv(a[i], zi);
    r[i] = item;
    while (i > 0) {
        let next_zi = zi.mul(zr[i]);
        zi = next_zi;
        i -= 1;
        let item2 = Affine.default();
        item2.setGejZinv(a[i], zi);
        r[i] = item2;
    }
}

pub fn globalzSetTableGej(r: []Affine, globalz: *Field, a: []const Jacobian, zr: []const Field) {
    let i: usize = r.len;
    if (i == 0) { return; }
    i -= 1;
    r[i] = Affine { x: a[i].x, y: a[i].y, infinity: false };
    globalz.* = a[i].z;
    let zs = Field.default();
    zs.setInt(1);
    while (i > 0) {
        if (i != r.len - 1) {
            zs.mulAssign(zr[i]);
        } else {
            zs = zr[i];
        }
        i -= 1;
        let item = Affine.default();
        item.setGejZinv(a[i], zs);
        r[i] = item;
    }
}
