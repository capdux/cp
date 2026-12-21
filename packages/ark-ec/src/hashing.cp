// packages/ark-ec/src/hashing.cp
// Ported from ark-ec@0.6.0 `src/hashing/`
// RFC 9380 Hash-to-Curve framework:
// - `expandMessageXmdSha256` (reusing `cap:crypto` `sha256Raw`)
// - `hashToField` (uniform field element derivation from arbitrary message + DST)
// - `SWUConfig` & `SWUMap` (Simplified Shallue-van de Woestijne-Ulas map for A != 0, B != 0)
// - `WBConfig` & `WBMap` (Wahby-Boneh isogeny map for curves with A == 0 or B == 0)
// - `Elligator2Config` & `Elligator2Map` (Elligator 2 map for Montgomery / Twisted Edwards curves)
// - `MapToCurveBasedHasher` (complete `hash` and `hashToCurve` pipeline with cofactor clearing)

import { sha256Raw } from "cap:crypto";
import { U256, FpConfig, Fp } from "./field.cp";
import { SWCurveConfig, SWAffine } from "./short_weierstrass.cp";
import { TECurveConfig, TEAffine } from "./twisted_edwards.cp";

pub err HashToCurveError {
    UnsupportedDomain,
    MapToCurveError,
    InvalidParameter,
    OutOfMemory,
}

/// Evaluate a polynomial c[0] + c[1]*x + c[2]*x^2 + ... using Horner's method.
pub fn evalPolyHorner(coeffs: []const Fp, x: Fp): Fp {
    if (coeffs.len == 0) return Fp.zero(x.cfg);
    let acc = coeffs[coeffs.len - 1];
    let i: usize = coeffs.len - 1;
    while (i > 0) {
        i -= 1;
        acc = acc.mul(x).add(coeffs[i]);
    }
    return acc;
}

/// RFC 9380 Section 5.3.1 `expand_message_xmd` using SHA-256 (b_in_bytes = 32, r_in_bytes = 64).
pub fn expandMessageXmdSha256(
    alloc: std.mem.Allocator,
    msg: []const u8,
    dst: []const u8,
    len_in_bytes: usize,
): HashToCurveError![]u8 {
    if (len_in_bytes == 0 || len_in_bytes > 65535) return HashToCurveError.InvalidParameter;
    let b_in_bytes: usize = 32;
    let r_in_bytes: usize = 64;
    let ell: usize = (len_in_bytes + b_in_bytes - 1) / b_in_bytes;
    if (ell > 255) return HashToCurveError.InvalidParameter;

    // DST_prime: if dst.len > 255, hash("H2C-OVERSIZE-DST-" || dst)
    let dst_buf: [256]u8 = undefined;
    let dst_len: usize = 0;
    if (dst.len > 255) {
        let prefix = "H2C-OVERSIZE-DST-";
        let tmp = unsafe { alloc.alloc(u8, prefix.len + dst.len) } catch return HashToCurveError.OutOfMemory;
        defer { unsafe { alloc.free(tmp); } }
        let i: usize = 0;
        while (i < prefix.len) {
            tmp[i] = prefix[i];
            i += 1;
        }
        i = 0;
        while (i < dst.len) {
            tmp[prefix.len + i] = dst[i];
            i += 1;
        }
        let hashed: [32]u8 = undefined;
        sha256Raw(&hashed, tmp);
        i = 0;
        while (i < 32) {
            dst_buf[i] = hashed[i];
            i += 1;
        }
        dst_buf[32] = 32;
        dst_len = 33;
    } else {
        let i: usize = 0;
        while (i < dst.len) {
            dst_buf[i] = dst[i];
            i += 1;
        }
        dst_buf[dst.len] = @intCast(dst.len);
        dst_len = dst.len + 1;
    }

    // msg_prime = Z_pad (64 zero bytes) || msg || I2OSP(len_in_bytes, 2) || I2OSP(0, 1) || DST_prime
    let msg_prime_len = r_in_bytes + msg.len + 3 + dst_len;
    let msg_prime = unsafe { alloc.alloc(u8, msg_prime_len) } catch return HashToCurveError.OutOfMemory;
    defer { unsafe { alloc.free(msg_prime); } }
    let pos: usize = 0;
    while (pos < r_in_bytes) {
        msg_prime[pos] = 0;
        pos += 1;
    }
    let j: usize = 0;
    while (j < msg.len) {
        msg_prime[pos] = msg[j];
        pos += 1;
        j += 1;
    }
    msg_prime[pos] = @truncate(len_in_bytes >> 8);
    msg_prime[pos + 1] = @truncate(len_in_bytes & 0xFF);
    msg_prime[pos + 2] = 0;
    pos += 3;
    j = 0;
    while (j < dst_len) {
        msg_prime[pos] = dst_buf[j];
        pos += 1;
        j += 1;
    }

    let b0: [32]u8 = undefined;
    sha256Raw(&b0, msg_prime);

    let out = unsafe { alloc.alloc(u8, len_in_bytes) } catch return HashToCurveError.OutOfMemory;
    let block_in = unsafe { alloc.alloc(u8, b_in_bytes + 1 + dst_len) } catch {
        unsafe { alloc.free(out); }
        return HashToCurveError.OutOfMemory;
    };
    defer { unsafe { alloc.free(block_in); } }

    // b_1 = H(b_0 || I2OSP(1, 1) || DST_prime)
    let prev: [32]u8 = undefined;
    let copied: usize = 0;
    let idx: usize = 1;
    while (idx <= ell) {
        if (idx == 1) {
            let k: usize = 0;
            while (k < 32) {
                block_in[k] = b0[k];
                k += 1;
            }
        } else {
            let k: usize = 0;
            while (k < 32) {
                block_in[k] = b0[k] ^ prev[k];
                k += 1;
            }
        }
        block_in[32] = @intCast(idx);
        let k: usize = 0;
        while (k < dst_len) {
            block_in[33 + k] = dst_buf[k];
            k += 1;
        }
        sha256Raw(&prev, block_in);

        k = 0;
        while (k < 32 && copied < len_in_bytes) {
            out[copied] = prev[k];
            copied += 1;
            k += 1;
        }
        idx += 1;
    }
    return out;
}

/// RFC 9380 `hash_to_field`: produces `count` uniform field elements in F_p.
pub fn hashToField(
    alloc: std.mem.Allocator,
    fp: *const FpConfig,
    msg: []const u8,
    dst: []const u8,
    count: usize,
    l_bytes: usize,
): HashToCurveError![]Fp {
    let total_bytes = count * l_bytes;
    let uniform = try expandMessageXmdSha256(alloc, msg, dst, total_bytes);
    defer { unsafe { alloc.free(uniform); } }

    let elems = unsafe { alloc.alloc(Fp, count) } catch return HashToCurveError.OutOfMemory;
    let i: usize = 0;
    while (i < count) {
        let start = i * l_bytes;
        elems[i] = Fp.fromBeBytesModOrder(fp, uniform[start .. start + l_bytes]);
        i += 1;
    }
    return elems;
}

// ============================================================================
// Simplified SWU Map (`src/hashing/curve_maps/swu.rs`)
// Maps u in F_p to (x, y) on y^2 = x^3 + A*x + B where A != 0 and B != 0.
// ============================================================================

pub struct SWUConfig {
    curve: *const SWCurveConfig;
    /// Non-square parameter Z in F_p satisfying RFC 9380 Section 6.6.2 conditions.
    zeta: Fp;

    pub static fn init(curve: *const SWCurveConfig, zeta: Fp): HashToCurveError!SWUConfig {
        if (curve.coeff_a.isZero() || curve.coeff_b.isZero()) {
            return HashToCurveError.InvalidParameter;
        }
        return SWUConfig { curve: curve, zeta: zeta };
    }

    /// Map a single field element `u` to an affine point on the SWU curve (before cofactor clearing).
    pub fn mapToCurveSimpleSwu(_: SWUConfig, u: Fp): HashToCurveError!SWAffine {
        let fp = _.curve.base_field;
        let a = _.curve.coeff_a;
        let b = _.curve.coeff_b;
        let one = Fp.one(fp);

        // tv1 = Z * u^2
        let u_two = u.square();
        let zu2 = _.zeta.mul(u_two);
        let zu2_sq = zu2.square();
        let denom_raw = zu2_sq.add(zu2);

        // x1 = (-B / A) * (1 + 1 / (Z^2*u^4 + Z*u^2))  (or B / (Z * A) if denom_raw == 0)
        let a_inv = a.inverse() catch return HashToCurveError.MapToCurveError;
        let x1 = Fp.zero(fp);
        if (denom_raw.isZero()) {
            let za_inv = _.zeta.mul(a).inverse() catch return HashToCurveError.MapToCurveError;
            x1 = b.mul(za_inv);
        } else {
            let d_inv = denom_raw.inverse() catch return HashToCurveError.MapToCurveError;
            x1 = b.neg().mul(a_inv).mul(one.add(d_inv));
        }

        let gx1 = _.curve.evalRhs(x1);
        let x2 = zu2.mul(x1);
        let gx2 = _.curve.evalRhs(x2);

        let x = x1;
        let y = Fp.zero(fp);
        let gx1_sqrt = gx1.sqrt() catch {
            // gx1 is not a square -> gx2 must be a square
            let y2 = gx2.sqrt() catch return HashToCurveError.MapToCurveError;
            x = x2;
            y = y2;
            if (u.sgn0() != y.sgn0()) {
                y = y.neg();
            }
            return SWAffine.newUnchecked(_.curve, x, y);
        };
        y = gx1_sqrt;
        if (u.sgn0() != y.sgn0()) {
            y = y.neg();
        }
        return SWAffine.newUnchecked(_.curve, x, y);
    }
}

// ============================================================================
// Wahby-Boneh Isogeny Map (`src/hashing/curve_maps/wb.rs`)
// Maps u -> isogenous curve E' via Simplified SWU -> target curve E via rational isogeny map.
// ============================================================================

pub struct IsogenyMap {
    x_map_numerator: []const Fp;
    x_map_denominator: []const Fp;
    y_map_numerator: []const Fp;
    y_map_denominator: []const Fp;

    pub fn apply(_: IsogenyMap, target_curve: *const SWCurveConfig, p: SWAffine): HashToCurveError!SWAffine {
        if (p.isZero()) return SWAffine.identity(target_curve);
        let x_num = evalPolyHorner(_.x_map_numerator, p.x);
        let x_den = evalPolyHorner(_.x_map_denominator, p.x);
        let y_num = evalPolyHorner(_.y_map_numerator, p.x);
        let y_den = evalPolyHorner(_.y_map_denominator, p.x);

        if (x_den.isZero() || y_den.isZero()) {
            return SWAffine.identity(target_curve);
        }
        let x_den_inv = x_den.inverse() catch return HashToCurveError.MapToCurveError;
        let y_den_inv = y_den.inverse() catch return HashToCurveError.MapToCurveError;
        let x_out = x_num.mul(x_den_inv);
        let y_out = p.y.mul(y_num).mul(y_den_inv);
        return SWAffine.newUnchecked(target_curve, x_out, y_out);
    }
}

pub struct WBConfig {
    target_curve: *const SWCurveConfig;
    isogenous_swu: SWUConfig;
    isogeny: IsogenyMap;

    pub static fn init(
        target_curve: *const SWCurveConfig,
        isogenous_swu: SWUConfig,
        isogeny: IsogenyMap,
    ): WBConfig {
        return WBConfig {
            target_curve: target_curve,
            isogenous_swu: isogenous_swu,
            isogeny: isogeny,
        };
    }

    pub fn mapToCurve(_: WBConfig, u: Fp): HashToCurveError!SWAffine {
        let p_iso = try _.isogenous_swu.mapToCurveSimpleSwu(u);
        return try _.isogeny.apply(_.target_curve, p_iso);
    }
}

// ============================================================================
// Elligator 2 Map (`src/hashing/curve_maps/elligator2.rs`)
// Maps u in F_p to Montgomery curve B*v^2 = u^3 + A*u^2 + u (and optionally Twisted Edwards).
// ============================================================================

pub struct Elligator2Config {
    fp: *const FpConfig;
    /// Montgomery curve coefficients J = A/B (or direct A, B) and non-square Z.
    mont_a: Fp;
    mont_b: Fp;
    zeta: Fp;

    pub static fn init(fp: *const FpConfig, mont_a: Fp, mont_b: Fp, zeta: Fp): HashToCurveError!Elligator2Config {
        if (mont_a.isZero() || mont_b.isZero()) return HashToCurveError.InvalidParameter;
        return Elligator2Config {
            fp: fp,
            mont_a: mont_a,
            mont_b: mont_b,
            zeta: zeta,
        };
    }

    /// Map u in F_p to a point (x, y) on Montgomery curve B*y^2 = x^3 + A*x^2 + x.
    pub fn mapToMontgomery(_: Elligator2Config, u: Fp): HashToCurveError!Elligator2Point {
        let one = Fp.one(_.fp);
        let zu2 = _.zeta.mul(u.square());
        let denom = one.add(zu2);
        let x1 = Fp.zero(_.fp);
        if (denom.isZero()) {
            x1 = Fp.zero(_.fp);
        } else {
            let d_inv = denom.inverse() catch return HashToCurveError.MapToCurveError;
            x1 = _.mont_a.neg().mul(d_inv);
        }
        let b_inv = _.mont_b.inverse() catch return HashToCurveError.MapToCurveError;
        // gx1 = (x1^3 + A*x1^2 + x1) / B
        let gx1 = x1.square().mul(x1).add(_.mont_a.mul(x1.square())).add(x1).mul(b_inv);
        let x2 = x1.neg().sub(_.mont_a);
        let gx2 = x2.square().mul(x2).add(_.mont_a.mul(x2.square())).add(x2).mul(b_inv);

        let y1 = gx1.sqrt() catch {
            let y2 = gx2.sqrt() catch return HashToCurveError.MapToCurveError;
            if (u.sgn0() != y2.sgn0()) {
                y2 = y2.neg();
            }
            return Elligator2Point { x: x2, y: y2 };
        };
        if (u.sgn0() != y1.sgn0()) {
            y1 = y1.neg();
        }
        return Elligator2Point { x: x1, y: y1 };
    }

    /// Map u in F_p directly onto an equivalent Twisted Edwards curve via birational map:
    /// te_x = x / y, te_y = (x - 1) / (x + 1).
    pub fn mapToTwistedEdwards(_: Elligator2Config, te_cfg: *const TECurveConfig, u: Fp): HashToCurveError!TEAffine {
        let mp = try _.mapToMontgomery(u);
        let one = Fp.one(_.fp);
        if (mp.y.isZero() || mp.x.add(one).isZero()) {
            return TEAffine.zero(te_cfg);
        }
        let y_inv = mp.y.inverse() catch return HashToCurveError.MapToCurveError;
        let xp1_inv = mp.x.add(one).inverse() catch return HashToCurveError.MapToCurveError;
        let te_x = mp.x.mul(y_inv);
        let te_y = mp.x.sub(one).mul(xp1_inv);
        return TEAffine.newUnchecked(te_cfg, te_x, te_y);
    }
}

pub struct Elligator2Point {
    x: Fp;
    y: Fp;
}

// ============================================================================
// MapToCurveBasedHasher (`src/hashing/map_to_curve_hasher.rs`)
// ============================================================================

pub struct MapToCurveBasedHasher {
    swu: SWUConfig;
    dst: []const u8;
    l_bytes: usize;

    pub static fn init(swu: SWUConfig, dst: []const u8, l_bytes: usize): MapToCurveBasedHasher {
        return MapToCurveBasedHasher {
            swu: swu,
            dst: dst,
            l_bytes: l_bytes,
        };
    }

    /// RFC 9380 `hash_to_curve(msg)`: hashes to 2 field elements, maps both, adds, and clears cofactor.
    pub fn hash(_: MapToCurveBasedHasher, alloc: std.mem.Allocator, msg: []const u8): HashToCurveError!SWAffine {
        let elems = try hashToField(alloc, _.swu.curve.base_field, msg, _.dst, 2, _.l_bytes);
        defer { unsafe { alloc.free(elems); } }

        let p0 = try _.swu.mapToCurveSimpleSwu(elems[0]);
        let p1 = try _.swu.mapToCurveSimpleSwu(elems[1]);
        let sum = p0.intoGroup().addMixed(p1).intoAffine();
        return sum.clearCofactor();
    }

    /// RFC 9380 `encode_to_curve(msg)`: hashes to 1 field element, maps, and clears cofactor.
    pub fn encodeToCurve(_: MapToCurveBasedHasher, alloc: std.mem.Allocator, msg: []const u8): HashToCurveError!SWAffine {
        let elems = try hashToField(alloc, _.swu.curve.base_field, msg, _.dst, 1, _.l_bytes);
        defer { unsafe { alloc.free(elems); } }

        let p0 = try _.swu.mapToCurveSimpleSwu(elems[0]);
        return p0.clearCofactor();
    }
}
