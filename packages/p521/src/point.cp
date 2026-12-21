// packages/p521/src/point.cp
// Ported from p521@0.14.1 `src/arithmetic.rs`, `src/arithmetic/tables.rs`, and `primeorder` complete formulas.
// NIST P-521 (secp521r1) curve: y^2 = x^3 - 3*x + b over F_{2^521 - 1}:
// - `AffinePoint`, `ProjectivePoint` (Renes-Costello-Batina complete addition & doubling for a = -3)
// - SEC1 compressed (67-byte) & uncompressed (133-byte) encoding/decoding
// - Windowed basepoint precomputation table (`BasepointTable`) & Shamir's trick `lincomb`
// - Batch affine normalization

import { P521Error, U576 } from "./u576.cp";
import { FieldElement, fieldBatchInvert } from "./field.cp";
import { Scalar } from "./scalar.cp";

/// Curve coefficient a = -3 mod p.
pub fn p521CoeffA(): FieldElement {
    return FieldElement.fromU64(3).neg();
}

/// Curve coefficient b (NIST SP 800-186 § 3.2.1.5).
pub fn p521CoeffB(): FieldElement {
    return FieldElement {
        val: U576.fromLimbs([
            0xEF451FD46B503F00,
            0x3573DF883D2C34F1,
            0x1652C0BD3BB1BF07,
            0x56193951EC7E937B,
            0xB8B489918EF109E1,
            0xA2DA725B99B315F3,
            0x929A21A0B68540EE,
            0x953EB9618E1C9A1F,
            0x0000000000000051,
        ]),
    };
}

/// Base point G_x.
pub fn p521GeneratorX(): FieldElement {
    return FieldElement {
        val: U576.fromLimbs([
            0xF97E7E31C2E5BD66,
            0x3348B3C1856A429B,
            0xFE1DC127A2FFA8DE,
            0xA14B5E77EFE75928,
            0xF828AF606B4D3DBA,
            0x9C648139053FB521,
            0x9E3ECB662395B442,
            0x858E06B70404E9CD,
            0x00000000000000C6,
        ]),
    };
}

/// Base point G_y.
pub fn p521GeneratorY(): FieldElement {
    return FieldElement {
        val: U576.fromLimbs([
            0x88BE94769FD16650,
            0x353C7086A272C240,
            0xC550B9013FAD0761,
            0x97EE72995EF42640,
            0x17AFBD17273E662C,
            0x98F54449579B4468,
            0x5C8A5FB42C7D1BD9,
            0x39296A789A3BC004,
            0x0000000000000118,
        ]),
    };
}

/// Evaluate curve RHS: x^3 - 3*x + b.
pub fn evalCurveRhs(x: FieldElement): FieldElement {
    let x2 = x.square();
    let x3 = x2.mul(x);
    let three_x = x.double().add(x);
    return x3.sub(three_x).add(p521CoeffB());
}

/// Affine point (x, y) on NIST P-521 with explicit infinity flag.
pub struct AffinePoint {
    x: FieldElement;
    y: FieldElement;
    infinity: bool;

    pub static fn identity(): AffinePoint {
        return AffinePoint {
            x: FieldElement.zero(),
            y: FieldElement.zero(),
            infinity: true,
        };
    }

    pub static fn generator(): AffinePoint {
        return AffinePoint {
            x: p521GeneratorX(),
            y: p521GeneratorY(),
            infinity: false,
        };
    }

    pub static fn newUnchecked(x: FieldElement, y: FieldElement): AffinePoint {
        return AffinePoint { x: x, y: y, infinity: false };
    }

    pub static fn new(x: FieldElement, y: FieldElement): P521Error!AffinePoint {
        let p = AffinePoint.newUnchecked(x, y);
        if (!p.isOnCurve()) return P521Error.NotOnCurve;
        return p;
    }

    pub fn isIdentity(): bool {
        return _.infinity;
    }

    pub fn isOnCurve(): bool {
        if (_.infinity) return true;
        return _.y.square().eq(evalCurveRhs(_.x));
    }

    pub fn eq(other: AffinePoint): bool {
        if (_.infinity && other.infinity) return true;
        if (_.infinity != other.infinity) return false;
        return _.x.eq(other.x) && _.y.eq(other.y);
    }

    pub fn neg(): AffinePoint {
        if (_.infinity) return _;
        return AffinePoint { x: _.x, y: _.y.neg(), infinity: false };
    }

    pub fn ctSelect(other: AffinePoint, choice: bool): AffinePoint {
        return AffinePoint {
            x: _.x.ctSelect(other.x, choice),
            y: _.y.ctSelect(other.y, choice),
            infinity: if (choice) other.infinity else _.infinity,
        };
    }

    pub fn toProjective(): ProjectivePoint {
        if (_.infinity) return ProjectivePoint.identity();
        return ProjectivePoint { x: _.x, y: _.y, z: FieldElement.one() };
    }

    /// Recover affine point from x-coordinate and parity `y_is_odd`.
    pub static fn decompress(x_bytes: []const u8, y_is_odd: bool): P521Error!AffinePoint {
        let x = try FieldElement.fromBytes(x_bytes);
        let rhs = evalCurveRhs(x);
        let y = rhs.sqrt() catch return P521Error.NotOnCurve;
        if (y.isOdd() != y_is_odd) {
            y = y.neg();
        }
        return AffinePoint.newUnchecked(x, y);
    }

    /// Encode point as 67-byte compressed SEC1 format (0x02 / 0x03 || 66-byte X).
    pub fn toSec1Compressed(): P521Error![67]u8 {
        if (_.infinity) return P521Error.InvalidEncoding;
        let out: [67]u8 = undefined;
        out[0] = if (_.y.isOdd()) 0x03 else 0x02;
        let xb = _.x.toBytes();
        let i: usize = 0;
        while (i < 66) {
            out[1 + i] = xb[i];
            i += 1;
        }
        return out;
    }

    /// Encode point as 133-byte uncompressed SEC1 format (0x04 || 66-byte X || 66-byte Y).
    pub fn toSec1Uncompressed(): P521Error![133]u8 {
        if (_.infinity) return P521Error.InvalidEncoding;
        let out: [133]u8 = undefined;
        out[0] = 0x04;
        let xb = _.x.toBytes();
        let yb = _.y.toBytes();
        let i: usize = 0;
        while (i < 66) {
            out[1 + i] = xb[i];
            out[67 + i] = yb[i];
            i += 1;
        }
        return out;
    }

    /// Decode SEC1 encoded point: 1-byte identity (0x00), 67-byte compressed (0x02/0x03), or 133-byte uncompressed (0x04).
    pub static fn fromSec1Bytes(bytes: []const u8): P521Error!AffinePoint {
        if (bytes.len == 0) return P521Error.InvalidLength;
        let tag = bytes[0];
        if (tag == 0x00 && bytes.len == 1) {
            return AffinePoint.identity();
        }
        if ((tag == 0x02 || tag == 0x03) && bytes.len == 67) {
            return try AffinePoint.decompress(bytes[1..67], tag == 0x03);
        }
        if (tag == 0x04 && bytes.len == 133) {
            let x = try FieldElement.fromBytes(bytes[1..67]);
            let y = try FieldElement.fromBytes(bytes[67..133]);
            return try AffinePoint.new(x, y);
        }
        return P521Error.InvalidEncoding;
    }
}

/// Homogeneous projective point (X, Y, Z) representing affine (X/Z, Y/Z) with identity (0, 1, 0).
/// Uses Renes-Costello-Batina (2015) COMPLETE addition & doubling formulas for prime-order a = -3 curves!
/// Exception-free for all inputs including P + P, P + (-P), and P + O.
pub struct ProjectivePoint {
    x: FieldElement;
    y: FieldElement;
    z: FieldElement;

    pub static fn identity(): ProjectivePoint {
        return ProjectivePoint {
            x: FieldElement.zero(),
            y: FieldElement.one(),
            z: FieldElement.zero(),
        };
    }

    pub static fn generator(): ProjectivePoint {
        return ProjectivePoint {
            x: p521GeneratorX(),
            y: p521GeneratorY(),
            z: FieldElement.one(),
        };
    }

    pub fn isIdentity(): bool {
        return _.z.isZero();
    }

    pub fn eq(other: ProjectivePoint): bool {
        if (_.isIdentity()) return other.isIdentity();
        if (other.isIdentity()) return false;
        return _.x.mul(other.z).eq(other.x.mul(_.z)) &&
            _.y.mul(other.z).eq(other.y.mul(_.z));
    }

    pub fn ctSelect(other: ProjectivePoint, choice: bool): ProjectivePoint {
        return ProjectivePoint {
            x: _.x.ctSelect(other.x, choice),
            y: _.y.ctSelect(other.y, choice),
            z: _.z.ctSelect(other.z, choice),
        };
    }

    pub fn neg(): ProjectivePoint {
        return ProjectivePoint { x: _.x, y: _.y.neg(), z: _.z };
    }

    /// Renes-Costello-Batina Algorithm 4: Complete projective addition for a = -3.
    pub fn add(other: ProjectivePoint): ProjectivePoint {
        let b = p521CoeffB();
        let b3 = b.double().add(b);

        let t0 = _.x.mul(other.x);
        let t1 = _.y.mul(other.y);
        let t2 = _.z.mul(other.z);
        let t3 = _.x.add(_.y);
        let t4 = other.x.add(other.y);
        t3 = t3.mul(t4);
        t4 = t0.add(t1);
        t3 = t3.sub(t4);
        t4 = _.y.add(_.z);
        let x3 = other.y.add(other.z);
        t4 = t4.mul(x3);
        x3 = t1.add(t2);
        t4 = t4.sub(x3);
        x3 = _.x.add(_.z);
        let y3 = other.x.add(other.z);
        x3 = x3.mul(y3);
        y3 = t0.add(t2);
        y3 = x3.sub(y3);
        let z3 = b.mul(t2);
        x3 = y3.sub(z3);
        z3 = x3.double();
        x3 = x3.add(z3);
        z3 = t1.sub(x3);
        x3 = t1.add(x3);
        y3 = b.mul(y3);
        t1 = t2.double();
        t2 = t1.add(t2);
        y3 = y3.sub(t2);
        y3 = y3.sub(t0);
        t1 = y3.double();
        y3 = t1.add(y3);
        t1 = t0.double();
        t0 = t1.add(t0);
        t0 = t0.sub(t2);
        t1 = t4.mul(y3);
        t2 = t0.mul(y3);
        y3 = x3.mul(z3);
        y3 = y3.add(t2);
        x3 = t3.mul(x3);
        x3 = x3.sub(t1);
        z3 = t4.mul(z3);
        t1 = t3.mul(t0);
        z3 = z3.add(t1);
        let _unused = b3;
        return ProjectivePoint { x: x3, y: y3, z: z3 };
    }

    pub fn sub(other: ProjectivePoint): ProjectivePoint {
        return _.add(other.neg());
    }

    /// Renes-Costello-Batina Algorithm 6: Complete projective doubling for a = -3.
    pub fn double(): ProjectivePoint {
        let b = p521CoeffB();
        let t0 = _.x.square();
        let t1 = _.y.square();
        let t2 = _.z.square();
        let t3 = _.x.mul(_.y);
        t3 = t3.double();
        let z3 = _.x.mul(_.z);
        z3 = z3.double();
        let y3 = b.mul(t2);
        y3 = y3.sub(z3);
        let x3 = y3.double();
        y3 = x3.add(y3);
        x3 = t1.sub(y3);
        y3 = t1.add(y3);
        y3 = x3.mul(y3);
        x3 = x3.mul(t3);
        t3 = t2.double();
        t2 = t2.add(t3);
        z3 = b.mul(z3);
        z3 = z3.sub(t2);
        z3 = z3.sub(t0);
        t3 = z3.double();
        z3 = z3.add(t3);
        t3 = t0.double();
        t0 = t3.add(t0);
        t0 = t0.sub(t2);
        t0 = t0.mul(z3);
        y3 = y3.add(t0);
        t0 = _.y.mul(_.z);
        t0 = t0.double();
        z3 = t0.mul(z3);
        x3 = x3.sub(z3);
        z3 = t0.mul(t1);
        z3 = z3.double();
        z3 = z3.double();
        return ProjectivePoint { x: x3, y: y3, z: z3 };
    }

    /// Mixed addition: Projective + Affine.
    pub fn addMixed(other: AffinePoint): ProjectivePoint {
        if (other.isIdentity()) return _;
        return _.add(other.toProjective());
    }

    /// Convert homogeneous projective (X, Y, Z) to affine (X/Z, Y/Z).
    pub fn toAffine(): AffinePoint {
        if (_.z.isZero()) return AffinePoint.identity();
        let z_inv = _.z.invert() catch return AffinePoint.identity();
        return AffinePoint.newUnchecked(_.x.mul(z_inv), _.y.mul(z_inv));
    }

    /// Constant-time 4-bit windowed scalar multiplication k * P.
    pub fn mul(scalar: Scalar): ProjectivePoint {
        let tbl: [16]ProjectivePoint = undefined;
        tbl[0] = ProjectivePoint.identity();
        let i: usize = 1;
        while (i < 16) {
            tbl[i] = tbl[i - 1].add(_);
            i += 1;
        }

        // 521 bits -> 131 4-bit windows (524 bits)
        let acc = ProjectivePoint.identity();
        let w: usize = 131;
        while (w > 0) {
            w -= 1;
            acc = acc.double().double().double().double();
            let digit: usize = @intCast(scalar.getWindow(w * 4, 4));
            // Constant-time table lookup
            let selected = ProjectivePoint.identity();
            let j: usize = 0;
            while (j < 16) {
                selected = selected.ctSelect(tbl[j], j == digit);
                j += 1;
            }
            acc = acc.add(selected);
        }
        return acc;
    }

    /// Shamir's trick simultaneous linear combination: s1*P1 + s2*P2 (used in ECDSA verification).
    pub static fn lincomb2(p1: ProjectivePoint, s1: Scalar, p2: ProjectivePoint, s2: Scalar): ProjectivePoint {
        let p12 = p1.add(p2);
        let b1 = s1.numBits();
        let b2 = s2.numBits();
        let max_bits = if (b1 > b2) b1 else b2;
        let acc = ProjectivePoint.identity();
        let i: usize = max_bits;
        while (i > 0) {
            i -= 1;
            acc = acc.double();
            let bit1 = s1.bit(i);
            let bit2 = s2.bit(i);
            if (bit1 && bit2) {
                acc = acc.add(p12);
            } else if (bit1) {
                acc = acc.add(p1);
            } else if (bit2) {
                acc = acc.add(p2);
            }
        }
        return acc;
    }

    /// Batch normalize projective points to affine using a single field inversion.
    pub static fn batchToAffine(alloc: std.mem.Allocator, points: []const ProjectivePoint): P521Error![]AffinePoint {
        let out = unsafe { alloc.alloc(AffinePoint, points.len) } catch return P521Error.OutOfMemory;
        if (points.len == 0) return out;
        let zs = unsafe { alloc.alloc(FieldElement, points.len) } catch {
            unsafe { alloc.free(out); }
            return P521Error.OutOfMemory;
        };
        defer { unsafe { alloc.free(zs); } }
        let i: usize = 0;
        while (i < points.len) {
            zs[i] = points[i].z;
            i += 1;
        }
        fieldBatchInvert(alloc, zs) catch {
            unsafe { alloc.free(out); }
            return P521Error.NotInvertible;
        };
        i = 0;
        while (i < points.len) {
            if (points[i].isIdentity()) {
                out[i] = AffinePoint.identity();
            } else {
                out[i] = AffinePoint.newUnchecked(points[i].x.mul(zs[i]), points[i].y.mul(zs[i]));
            }
            i += 1;
        }
        return out;
    }
}

/// Precomputed fixed-base multiplication table for NIST P-521 generator G (mirrors `src/arithmetic/tables.rs`).
pub struct BasepointTable {
    /// 131 windows x 16 points (4-bit radix) stored flat.
    entries: []AffinePoint;

    pub static fn init(alloc: std.mem.Allocator): P521Error!BasepointTable {
        let total: usize = 131 * 16;
        let projs = unsafe { alloc.alloc(ProjectivePoint, total) } catch return P521Error.OutOfMemory;
        defer { unsafe { alloc.free(projs); } }

        let cur = ProjectivePoint.generator();
        let w: usize = 0;
        while (w < 131) {
            let acc = ProjectivePoint.identity();
            let j: usize = 0;
            while (j < 16) {
                projs[w * 16 + j] = acc;
                acc = acc.add(cur);
                j += 1;
            }
            cur = cur.double().double().double().double();
            w += 1;
        }
        let aff = try ProjectivePoint.batchToAffine(alloc, projs);
        return BasepointTable { entries: aff };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.entries); }
    }

    pub fn mul(scalar: Scalar): ProjectivePoint {
        let acc = ProjectivePoint.identity();
        let w: usize = 0;
        while (w < 131) {
            let digit: usize = @intCast(scalar.getWindow(w * 4, 4));
            if (digit != 0) {
                acc = acc.addMixed(_.entries[w * 16 + digit]);
            }
            w += 1;
        }
        return acc;
    }
}
