// packages/elliptic/src/ec.cp
// ECDSA, ECDH, KeyPair, Signature (ASN.1 DER + low-S canonicalization),
// RFC 6979 deterministic nonce generation, and Ethereum-style public key recovery.

const std = @import("std");
import { BigUint, MAX_BYTES } from "./bigint_mod.cp";
import {
    EllipticError,
    Encoding,
    HashKind,
    HmacDrbg,
    toArray,
    toHex,
    randomBytesBuf,
} from "./utils.cp";
import { ShortCurve, ShortPoint } from "./curve_short.cp";
import { getShortCurve } from "./curves.cp";

pub struct SignOptions {
    pub canonical: bool = false,
    pub pers: ([]const u8)? = null,
    pub k_override: BigUint? = null,
    pub msg_bit_len: usize? = null,
}

pub struct KeyValidationResult {
    pub result: bool,
    pub reason: string?,
}

struct DerPos {
    place: usize,
}

fn derReadLength(buf: []const u8, pos: *DerPos): usize! {
    if (pos.place >= buf.len) return EllipticError.InvalidDER;
    const initial = buf[pos.place];
    pos.place += 1;
    if ((initial & 0x80) == 0) {
        return @as(usize, initial);
    }
    const octet_len: usize = @as(usize, initial & 0x0f);
    if (octet_len == 0 || octet_len > 4) {
        return EllipticError.InvalidDER;
    }
    if (pos.place + octet_len > buf.len) {
        return EllipticError.InvalidDER;
    }
    if (buf[pos.place] == 0x00) {
        return EllipticError.InvalidDER;
    }
    let val: usize = 0;
    let i: usize = 0;
    while (i < octet_len) {
        val = (val << 8) | @as(usize, buf[pos.place + i]);
        i += 1;
    }
    if (val <= 0x7f) {
        return EllipticError.InvalidDER;
    }
    pos.place += octet_len;
    return val;
}

fn derWriteLength(list: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, len: usize): void! {
    if (len < 0x80) {
        try list.append(alloc, @as(u8, @intCast(len)));
        return;
    }
    let octets: usize = 1;
    let tmp = len;
    while (tmp > 0xff) {
        tmp >>= 8;
        octets += 1;
    }
    try list.append(alloc, @as(u8, @intCast(octets | 0x80)));
    let idx = octets;
    while (idx > 0) {
        idx -= 1;
        const shift: u6 = @intCast(idx * 8);
        try list.append(alloc, @as(u8, @truncate(len >> shift)));
    }
}

fn derTrimPadding(buf: []const u8): []const u8 {
    let i: usize = 0;
    while (i + 1 < buf.len && buf[i] == 0x00 && (buf[i + 1] & 0x80) == 0) {
        i += 1;
    }
    return buf[i..];
}

pub struct Signature {
    pub r: BigUint,
    pub s: BigUint,
    pub recovery_param: u8?,

    pub static fn init(r: BigUint, s: BigUint, recovery_param: u8?): Signature {
        return Signature{
            r: r,
            s: s,
            recovery_param: recovery_param,
        };
    }

    pub static fn fromHexParts(r_hex: string, s_hex: string, recovery_param: u8?): Signature! {
        const r = try BigUint.fromHex(r_hex);
        const s = try BigUint.fromHex(s_hex);
        return Signature{ r: r, s: s, recovery_param: recovery_param };
    }

    pub static fn fromDER(data: []const u8): Signature! {
        let pos = DerPos{ place: 0 };
        if (data.len < 8) return EllipticError.InvalidDER;
        if (data[pos.place] != 0x30) return EllipticError.InvalidDER;
        pos.place += 1;

        const seq_len = try derReadLength(data, &pos);
        if (seq_len + pos.place != data.len) return EllipticError.InvalidDER;

        if (pos.place >= data.len || data[pos.place] != 0x02) return EllipticError.InvalidDER;
        pos.place += 1;
        const rlen = try derReadLength(data, &pos);
        if (rlen == 0 || pos.place + rlen > data.len) return EllipticError.InvalidDER;
        if ((data[pos.place] & 0x80) != 0) return EllipticError.InvalidDER;
        let r_slice = data[pos.place .. pos.place + rlen];
        pos.place += rlen;

        if (pos.place >= data.len || data[pos.place] != 0x02) return EllipticError.InvalidDER;
        pos.place += 1;
        const slen = try derReadLength(data, &pos);
        if (slen == 0 || pos.place + slen != data.len) return EllipticError.InvalidDER;
        if ((data[pos.place] & 0x80) != 0) return EllipticError.InvalidDER;
        let s_slice = data[pos.place .. pos.place + slen];

        if (r_slice[0] == 0x00) {
            if (r_slice.len > 1 && (r_slice[1] & 0x80) != 0) {
                r_slice = r_slice[1..];
            } else if (r_slice.len > 1) {
                return EllipticError.InvalidDER;
            }
        }
        if (s_slice[0] == 0x00) {
            if (s_slice.len > 1 && (s_slice[1] & 0x80) != 0) {
                s_slice = s_slice[1..];
            } else if (s_slice.len > 1) {
                return EllipticError.InvalidDER;
            }
        }

        return Signature{
            r: BigUint.fromBytesBE(r_slice),
            s: BigUint.fromBytesBE(s_slice),
            recovery_param: null,
        };
    }

    pub static fn fromDERHex(alloc: std.mem.Allocator, hex_str: string): Signature! {
        const bytes = try toArray(alloc, hex_str, .Hex);
        defer { unsafe { alloc.free(bytes); } }
        return Signature.fromDER(bytes);
    }

    pub fn toDER(alloc: std.mem.Allocator): ([]u8)! {
        const r_raw = try _.r.toBytesBEAlloc(alloc, 1);
        defer { unsafe { alloc.free(r_raw); } }
        const s_raw = try _.s.toBytesBEAlloc(alloc, 1);
        defer { unsafe { alloc.free(s_raw); } }

        const r_trimmed = derTrimPadding(r_raw);
        const s_trimmed = derTrimPadding(s_raw);
        const r_pad = (r_trimmed[0] & 0x80) != 0;
        const s_pad = (s_trimmed[0] & 0x80) != 0;

        let body: std.ArrayListUnmanaged(u8) = .empty;
        defer body.deinit(alloc);

        const r_pad_len: usize = if (r_pad) 1 else 0;
        const s_pad_len: usize = if (s_pad) 1 else 0;

        try body.append(alloc, 0x02);
        try derWriteLength(&body, alloc, r_trimmed.len + r_pad_len);
        if (r_pad) try body.append(alloc, 0x00);
        try body.appendSlice(alloc, r_trimmed);

        try body.append(alloc, 0x02);
        try derWriteLength(&body, alloc, s_trimmed.len + s_pad_len);
        if (s_pad) try body.append(alloc, 0x00);
        try body.appendSlice(alloc, s_trimmed);

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, 0x30);
        try derWriteLength(&out, alloc, body.items.len);
        try out.appendSlice(alloc, body.items);
        return out.toOwnedSlice(alloc);
    }

    pub fn toDERHex(alloc: std.mem.Allocator): ([]u8)! {
        const der = try _.toDER(alloc);
        defer { unsafe { alloc.free(der); } }
        return toHex(alloc, der);
    }

    pub fn toCompact(alloc: std.mem.Allocator, coord_len: usize): ([]u8)! {
        let out = try unsafe { alloc.alloc(u8, coord_len * 2) };
        _.r.toBytesBE(out[0..coord_len]);
        _.s.toBytesBE(out[coord_len .. coord_len * 2]);
        return out;
    }

    pub static fn fromCompact(bytes: []const u8, recovery_param: u8?): Signature! {
        if (bytes.len == 0 || (bytes.len & 1) != 0) {
            return EllipticError.InvalidSignature;
        }
        const half = bytes.len / 2;
        return Signature{
            r: BigUint.fromBytesBE(bytes[0..half]),
            s: BigUint.fromBytesBE(bytes[half..bytes.len]),
            recovery_param: recovery_param,
        };
    }

    pub fn isLowS(n: BigUint): bool {
        const nh = n.shr1();
        return _.s.le(nh);
    }

    pub fn toLowS(n: BigUint): Signature {
        const nh = n.shr1();
        if (_.s.le(nh)) return _;
        let new_rec: u8? = null;
        if (rp := _.recovery_param) {
            new_rec = rp ^ 1;
        }
        return Signature{
            r: _.r,
            s: n.sub(_.s),
            recovery_param: new_rec,
        };
    }

    pub fn eq(other: Signature): bool {
        return _.r.eq(other.r) && _.s.eq(other.s);
    }
}

pub struct KeyPair {
    pub curve: ShortCurve,
    pub priv_key: BigUint?,
    pub pub_pt: ShortPoint?,

    pub static fn fromPrivateInt(curve: ShortCurve, priv_in: BigUint): KeyPair! {
        const priv_val = priv_in.mod(curve.base.n);
        if (priv_val.isZero()) {
            return EllipticError.InvalidPrivateKey;
        }
        return KeyPair{
            curve: curve,
            priv_key: priv_val,
            pub_pt: null,
        };
    }

    pub static fn fromPrivateBytes(curve: ShortCurve, priv_bytes: []const u8): KeyPair! {
        if (priv_bytes.len == 0) return EllipticError.InvalidPrivateKey;
        const priv_val = BigUint.fromBytesBE(priv_bytes);
        return KeyPair.fromPrivateInt(curve, priv_val);
    }

    pub static fn fromPrivateHex(curve: ShortCurve, priv_hex: string): KeyPair! {
        const priv_val = try BigUint.fromHex(priv_hex);
        return KeyPair.fromPrivateInt(curve, priv_val);
    }

    pub static fn fromPublicPoint(curve: ShortCurve, pt: ShortPoint): KeyPair {
        return KeyPair{
            curve: curve,
            priv_key: null,
            pub_pt: pt,
        };
    }

    pub static fn fromPublicBytes(curve: ShortCurve, pub_bytes: []const u8): KeyPair! {
        const pt = try curve.decodePoint(pub_bytes);
        return KeyPair.fromPublicPoint(curve, pt);
    }

    pub static fn fromPublicHex(alloc: std.mem.Allocator, curve: ShortCurve, pub_hex: string): KeyPair! {
        const pt = try curve.decodePointHex(alloc, pub_hex);
        return KeyPair.fromPublicPoint(curve, pt);
    }

    pub fn getPrivate(): BigUint! {
        return _.priv_key orelse EllipticError.InvalidPrivateKey;
    }

    pub fn getPrivateHex(alloc: std.mem.Allocator): ([]u8)! {
        const priv_val = try _.getPrivate();
        return priv_val.toHexAlloc(alloc, _.curve.base.n_byte_len);
    }

    pub fn getPublic(*_): ShortPoint! {
        if (pt := _.pub_pt) {
            return pt;
        }
        const priv_val = _.priv_key orelse return EllipticError.InvalidPublicKey;
        const computed = _.curve.mul(_.curve.g, priv_val);
        _.pub_pt = computed;
        return computed;
    }

    pub fn getPublicBytes(*_, alloc: std.mem.Allocator, compact: bool): ([]u8)! {
        const pt = try _.getPublic();
        return _.curve.encodePoint(alloc, pt, compact);
    }

    pub fn getPublicHex(*_, alloc: std.mem.Allocator, compact: bool): ([]u8)! {
        const pt = try _.getPublic();
        return _.curve.encodePointHex(alloc, pt, compact);
    }

    pub fn validate(*_): KeyValidationResult {
        const pt = _.getPublic() catch {
            return KeyValidationResult{ result: false, reason: "Missing public key" };
        };
        if (pt.isInfinity()) {
            return KeyValidationResult{ result: false, reason: "Invalid public key" };
        }
        if (!_.curve.validate(pt)) {
            return KeyValidationResult{ result: false, reason: "Public key is not a point" };
        }
        if (!_.curve.mul(pt, _.curve.base.n).isInfinity()) {
            return KeyValidationResult{ result: false, reason: "Public key * N != O" };
        }
        return KeyValidationResult{ result: true, reason: null };
    }

    // ECDH shared secret derivation: (priv * other_pub).x
    pub fn derive(other_pub: ShortPoint): BigUint! {
        const priv_val = _.priv_key orelse return EllipticError.InvalidPrivateKey;
        if (other_pub.isInfinity() || !_.curve.validate(other_pub)) {
            return EllipticError.InvalidPublicKey;
        }
        const shared = _.curve.mul(other_pub, priv_val);
        if (shared.isInfinity()) {
            return EllipticError.InvalidPoint;
        }
        return shared.x;
    }

    pub fn deriveHex(alloc: std.mem.Allocator, other_pub: ShortPoint): ([]u8)! {
        const secret = try _.derive(other_pub);
        return secret.toHexAlloc(alloc, _.curve.base.p_byte_len);
    }

    pub fn sign(msg_bytes: []const u8, opts: SignOptions): Signature! {
        const ec_inst = EC.init(_.curve);
        const priv_val = try _.getPrivate();
        return ec_inst.signWithPriv(msg_bytes, priv_val, opts);
    }

    pub fn verify(*_, msg_bytes: []const u8, sig: Signature, msg_bit_len: usize?): bool {
        const pt = _.getPublic() catch return false;
        const ec_inst = EC.init(_.curve);
        return ec_inst.verifyWithPub(msg_bytes, sig, pt, msg_bit_len);
    }
}

pub struct EC {
    pub curve: ShortCurve,
    pub n: BigUint,
    pub nh: BigUint,
    pub g: ShortPoint,
    pub hash_kind: HashKind,

    pub static fn init(curve: ShortCurve): EC {
        return EC{
            curve: curve,
            n: curve.base.n,
            nh: curve.base.nh,
            g: curve.g,
            hash_kind: curve.base.hash_kind,
        };
    }

    pub static fn fromName(curve_name: string): EC! {
        const c = try getShortCurve(curve_name);
        return EC.init(c);
    }

    pub fn keyFromPrivateBytes(priv_bytes: []const u8): KeyPair! {
        return KeyPair.fromPrivateBytes(_.curve, priv_bytes);
    }

    pub fn keyFromPrivateHex(priv_hex: string): KeyPair! {
        return KeyPair.fromPrivateHex(_.curve, priv_hex);
    }

    pub fn keyFromPrivateInt(priv_val: BigUint): KeyPair! {
        return KeyPair.fromPrivateInt(_.curve, priv_val);
    }

    pub fn keyFromPublicPoint(pt: ShortPoint): KeyPair {
        return KeyPair.fromPublicPoint(_.curve, pt);
    }

    pub fn keyFromPublicBytes(pub_bytes: []const u8): KeyPair! {
        return KeyPair.fromPublicBytes(_.curve, pub_bytes);
    }

    pub fn keyFromPublicHex(alloc: std.mem.Allocator, pub_hex: string): KeyPair! {
        return KeyPair.fromPublicHex(alloc, _.curve, pub_hex);
    }

    pub fn genKeyPairWithEntropy(entropy: []const u8, pers: ([]const u8)?): KeyPair! {
        const n_bytes = _.curve.base.n_byte_len;
        let nonce_buf: [MAX_BYTES]u8 = [0; MAX_BYTES];
        _.n.toBytesBE(nonce_buf[0..n_bytes]);

        let drbg = HmacDrbg.init(_.hash_kind, entropy, nonce_buf[0..n_bytes], pers);
        const ns2 = _.n.subU64(2);
        let priv_buf: [MAX_BYTES]u8 = [0; MAX_BYTES];

        while (true) {
            drbg.generate(priv_buf[0..n_bytes]);
            let priv_val = BigUint.fromBytesBE(priv_buf[0..n_bytes]);
            if (priv_val.gt(ns2)) {
                continue;
            }
            priv_val = priv_val.addU64(1);
            return KeyPair.fromPrivateInt(_.curve, priv_val);
        }
    }

    pub fn genKeyPair(): KeyPair! {
        let ent: [48]u8 = [0; 48];
        const ent_len = _.hash_kind.hmacStrengthBytes();
        randomBytesBuf(ent[0..ent_len]);
        return _.genKeyPairWithEntropy(ent[0..ent_len], null);
    }

    // FIPS 186-4 / elliptic message truncation to curve order N bit length
    pub fn truncateToN(msg_bytes: []const u8, trunc_only: bool, bit_len_override: usize?): BigUint {
        let msg = BigUint.fromBytesBE(msg_bytes);
        const bit_len = bit_len_override orelse (msg_bytes.len * 8);
        const n_bits = _.curve.base.n_bit_len;
        if (bit_len > n_bits) {
            msg = msg.shr(bit_len - n_bits);
        }
        if (!trunc_only && msg.ge(_.n)) {
            return msg.sub(_.n);
        }
        return msg;
    }

    // RFC 6979 deterministic ECDSA signing
    pub fn signWithPriv(msg_bytes: []const u8, priv_in: BigUint, opts: SignOptions): Signature! {
        const priv_val = priv_in.mod(_.n);
        if (priv_val.isZero()) return EllipticError.InvalidPrivateKey;

        const msg = _.truncateToN(msg_bytes, false, opts.msg_bit_len);
        const n_bytes = _.curve.base.n_byte_len;

        let bkey: [MAX_BYTES]u8 = [0; MAX_BYTES];
        priv_val.toBytesBE(bkey[0..n_bytes]);
        let bnonce: [MAX_BYTES]u8 = [0; MAX_BYTES];
        msg.toBytesBE(bnonce[0..n_bytes]);

        let drbg = HmacDrbg.init(_.hash_kind, bkey[0..n_bytes], bnonce[0..n_bytes], opts.pers);
        const ns1 = _.n.subU64(1);
        let k_buf: [MAX_BYTES]u8 = [0; MAX_BYTES];

        let iter: usize = 0;
        while (iter < 1024) {
            iter += 1;
            let k: BigUint = undefined;
            if (k_fixed := opts.k_override) {
                k = k_fixed;
            } else {
                drbg.generate(k_buf[0..n_bytes]);
                k = _.truncateToN(k_buf[0..n_bytes], true, null);
            }

            if (k.cmpU64(1) <= 0 || k.ge(ns1)) {
                if (opts.k_override != null) return EllipticError.InvalidSignature;
                continue;
            }

            const kp = _.curve.mul(_.g, k);
            if (kp.isInfinity()) {
                if (opts.k_override != null) return EllipticError.InvalidSignature;
                continue;
            }

            const r = kp.x.mod(_.n);
            if (r.isZero()) {
                if (opts.k_override != null) return EllipticError.InvalidSignature;
                continue;
            }

            const k_inv = k.modInv(_.n) catch continue;
            const rd = r.modMul(priv_val, _.n);
            const rd_plus_e = rd.modAdd(msg, _.n);
            let s = k_inv.modMul(rd_plus_e, _.n);
            if (s.isZero()) {
                if (opts.k_override != null) return EllipticError.InvalidSignature;
                continue;
            }

            const rp_y: u8 = if (kp.y.isOdd()) 1 else 0;
            const rp_x: u8 = if (!kp.x.eq(r)) 2 else 0;
            let rec_param: u8 = rp_y | rp_x;
            if (opts.canonical && s.gt(_.nh)) {
                s = _.n.sub(s);
                rec_param ^= 1;
            }

            return Signature{
                r: r,
                s: s,
                recovery_param: rec_param,
            };
        }
        return EllipticError.InvalidSignature;
    }

    pub fn sign(msg_bytes: []const u8, kp: KeyPair, opts: SignOptions): Signature! {
        const priv_val = try kp.getPrivate();
        return _.signWithPriv(msg_bytes, priv_val, opts);
    }

    pub fn signHex(alloc: std.mem.Allocator, msg_hex: string, kp: KeyPair, opts: SignOptions): Signature! {
        const msg_bytes = try toArray(alloc, msg_hex, .Hex);
        defer { unsafe { alloc.free(msg_bytes); } }
        return _.sign(msg_bytes, kp, opts);
    }

    // ECDSA signature verification (uses Shamir's trick + Greg Maxwell's eqXToP trick when applicable)
    pub fn verifyWithPub(msg_bytes: []const u8, sig: Signature, pub_pt: ShortPoint, msg_bit_len: usize?): bool {
        if (pub_pt.isInfinity() || !_.curve.validate(pub_pt)) return false;

        const r = sig.r;
        const s = sig.s;
        if (r.cmpU64(1) < 0 || r.ge(_.n)) return false;
        if (s.cmpU64(1) < 0 || s.ge(_.n)) return false;

        const msg = _.truncateToN(msg_bytes, false, msg_bit_len);
        const sinv = s.modInv(_.n) catch return false;
        const uu1 = sinv.modMul(msg, _.n);
        const uu2 = sinv.modMul(r, _.n);

        if (_.curve.base.maxwell_trick) {
            const jp = _.curve.jmulAdd(_.g, uu1, pub_pt, uu2);
            if (jp.isInfinity()) return false;
            return _.curve.eqXToP(jp, r);
        }

        const pt = _.curve.mulAdd(_.g, uu1, pub_pt, uu2);
        if (pt.isInfinity()) return false;
        return pt.x.mod(_.n).eq(r);
    }

    pub fn verify(msg_bytes: []const u8, sig: Signature, kp: *KeyPair, msg_bit_len: usize?): bool {
        const pt = kp.getPublic() catch return false;
        return _.verifyWithPub(msg_bytes, sig, pt, msg_bit_len);
    }

    pub fn verifyHex(alloc: std.mem.Allocator, msg_hex: string, sig: Signature, kp: *KeyPair): bool {
        const msg_bytes = toArray(alloc, msg_hex, .Hex) catch return false;
        defer { unsafe { alloc.free(msg_bytes); } }
        return _.verify(msg_bytes, sig, kp, null);
    }

    // Recover public key point Q from message hash, signature (r, s), and recovery parameter j in 0..3
    pub fn recoverPubKey(msg_bytes: []const u8, sig: Signature, j: u8): ShortPoint! {
        if ((j & 3) != j) {
            return EllipticError.InvalidRecoveryParam;
        }
        const r = sig.r;
        const s = sig.s;
        if (r.cmpU64(1) < 0 || r.ge(_.n) || s.cmpU64(1) < 0 || s.ge(_.n)) {
            return EllipticError.InvalidSignature;
        }

        const e = _.truncateToN(msg_bytes, false, null);
        const is_y_odd = (j & 1) == 1;
        const is_second_key = (j >> 1) == 1;

        const p_mod_n = _.curve.base.p.mod(_.n);
        if (is_second_key && r.ge(p_mod_n)) {
            return EllipticError.RecoveryFailed;
        }

        const rx = if (is_second_key) r.add(_.n) else r;
        const r_pt = try _.curve.pointFromX(rx, is_y_odd);

        const r_inv = r.modInv(_.n) catch return EllipticError.RecoveryFailed;
        const neg_e = e.modNeg(_.n);
        const s1 = neg_e.modMul(r_inv, _.n);
        const s2 = s.modMul(r_inv, _.n);

        const q_pt = _.curve.mulAdd(_.g, s1, r_pt, s2);
        if (q_pt.isInfinity()) {
            return EllipticError.RecoveryFailed;
        }
        return q_pt;
    }

    pub fn getKeyRecoveryParam(msg_bytes: []const u8, sig: Signature, target_pub: ShortPoint): u8! {
        if (rp := sig.recovery_param) {
            return rp;
        }
        for (i of 0..4) {
            const j: u8 = @intCast(i);
            const cand = _.recoverPubKey(msg_bytes, sig, j) catch continue;
            if (cand.eq(target_pub)) {
                return j;
            }
        }
        return EllipticError.RecoveryFailed;
    }
}
