// packages/elliptic/src/curves.cp
// Preset elliptic curves with exact NIST, SEC, and Bernstein domain parameters:
// p192, p224, p256, p384, p521, secp256k1, curve25519, ed25519.

const std = @import("std");
import { BigUint, PrimeKind } from "./bigint_mod.cp";
import { EllipticError, HashKind } from "./utils.cp";
import { CurveType } from "./curve_base.cp";
import { ShortCurve, ShortCurveConfig } from "./curve_short.cp";
import { MontCurve, MontCurveConfig } from "./curve_mont.cp";
import { EdwardsCurve, EdwardsCurveConfig } from "./curve_edwards.cp";

pub struct PresetCurve {
    pub kind: CurveType,
    pub short_val: ShortCurve? = null,
    pub mont_val: MontCurve? = null,
    pub edwards_val: EdwardsCurve? = null,

    pub static fn fromShort(c: ShortCurve): PresetCurve {
        return PresetCurve{ kind: .Short, short_val: c };
    }
    pub static fn fromMont(c: MontCurve): PresetCurve {
        return PresetCurve{ kind: .Mont, mont_val: c };
    }
    pub static fn fromEdwards(c: EdwardsCurve): PresetCurve {
        return PresetCurve{ kind: .Edwards, edwards_val: c };
    }

    pub fn curveType(): CurveType {
        return _.kind;
    }

    pub fn asShort(): ShortCurve! {
        if (c := _.short_val) return c;
        return EllipticError.InvalidCurve;
    }

    pub fn asMont(): MontCurve! {
        if (c := _.mont_val) return c;
        return EllipticError.InvalidCurve;
    }

    pub fn asEdwards(): EdwardsCurve! {
        if (c := _.edwards_val) return c;
        return EllipticError.InvalidCurve;
    }

    pub fn orderN(): BigUint {
        if (c := _.short_val) return c.base.n;
        if (c := _.mont_val) return c.base.n;
        if (c := _.edwards_val) return c.base.n;
        return BigUint.zero();
    }

    pub fn primeP(): BigUint {
        if (c := _.short_val) return c.base.p;
        if (c := _.mont_val) return c.base.p;
        if (c := _.edwards_val) return c.base.p;
        return BigUint.zero();
    }

    pub fn hashKind(): HashKind {
        if (c := _.short_val) return c.base.hash_kind;
        if (c := _.mont_val) return c.base.hash_kind;
        if (c := _.edwards_val) return c.base.hash_kind;
        return .Sha256;
    }

    pub fn validateGenerator(): bool {
        if (c := _.short_val) return c.validate(c.g);
        if (c := _.mont_val) return c.validate(c.g);
        if (c := _.edwards_val) return c.validate(c.g);
        return false;
    }
}

pub fn p192(): ShortCurve! {
    return ShortCurve.init(ShortCurveConfig{
        prime_kind: .P192,
        p_hex: "fffffffffffffffffffffffffffffffeffffffffffffffff",
        a_hex: "fffffffffffffffffffffffffffffffefffffffffffffffc",
        b_hex: "64210519e59c80e70fa7e9ab72243049feb8deecc146b9b1",
        n_hex: "ffffffffffffffffffffffff99def836146bc9b1b4d22831",
        h_u64: 1,
        gx_hex: "188da80eb03090f67cbf20eb43a18800f4ff0afd82ff1012",
        gy_hex: "07192b95ffc8da78631011ed6b24cdd573f977a11e794811",
        hash_kind: .Sha256,
    });
}

pub fn p224(): ShortCurve! {
    return ShortCurve.init(ShortCurveConfig{
        prime_kind: .P224,
        p_hex: "ffffffffffffffffffffffffffffffff000000000000000000000001",
        a_hex: "fffffffffffffffffffffffffffffffefffffffffffffffffffffffe",
        b_hex: "b4050a850c04b3abf54132565044b0b7d7bfd8ba270b39432355ffb4",
        n_hex: "ffffffffffffffffffffffffffff16a2e0b8f03e13dd29455c5c2a3d",
        h_u64: 1,
        gx_hex: "b70e0cbd6bb4bf7f321390b94a03c1d356c21122343280d6115c1d21",
        gy_hex: "bd376388b5f723fb4c22dfe6cd4375a05a07476444d5819985007e34",
        hash_kind: .Sha256,
    });
}

pub fn p256(): ShortCurve! {
    return ShortCurve.init(ShortCurveConfig{
        prime_kind: .P256,
        p_hex: "ffffffff00000001000000000000000000000000ffffffffffffffffffffffff",
        a_hex: "ffffffff00000001000000000000000000000000fffffffffffffffffffffffc",
        b_hex: "5ac635d8aa3a93e7b3ebbd55769886bc651d06b0cc53b0f63bce3c3e27d2604b",
        n_hex: "ffffffff00000000ffffffffffffffffbce6faada7179e84f3b9cac2fc632551",
        h_u64: 1,
        gx_hex: "6b17d1f2e12c4247f8bce6e563a440f277037d812deb33a0f4a13945d898c296",
        gy_hex: "4fe342e2fe1a7f9b8ee7eb4a7c0f9e162bce33576b315ececbb6406837bf51f5",
        hash_kind: .Sha256,
    });
}

pub fn p384(): ShortCurve! {
    return ShortCurve.init(ShortCurveConfig{
        prime_kind: .P384,
        p_hex: "fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffeffffffff0000000000000000ffffffff",
        a_hex: "fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffeffffffff0000000000000000fffffffc",
        b_hex: "b3312fa7e23ee7e4988e056be3f82d19181d9c6efe8141120314088f5013875ac656398d8a2ed19d2a85c8edd3ec2aef",
        n_hex: "ffffffffffffffffffffffffffffffffffffffffffffffffc7634d81f4372ddf581a0db248b0a77aecec196accc52973",
        h_u64: 1,
        gx_hex: "aa87ca22be8b05378eb1c71ef320ad746e1d3b628ba79b9859f741e082542a385502f25dbf55296c3a545e3872760ab7",
        gy_hex: "3617de4a96262c6f5d9e98bf9292dc29f8f41dbd289a147ce9da3113b5f0b8c00a60b1ce1d7e819d7a431d7c90ea0e5f",
        hash_kind: .Sha384,
    });
}

pub fn p521(): ShortCurve! {
    return ShortCurve.init(ShortCurveConfig{
        prime_kind: .P521,
        p_hex: "000001ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff",
        a_hex: "000001fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffc",
        b_hex: "00000051953eb9618e1c9a1f929a21a0b68540eea2da725b99b315f3b8b489918ef109e156193951ec7e937b1652c0bd3bb1bf073573df883d2c34f1ef451fd46b503f00",
        n_hex: "000001fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffa51868783bf2f966b7fcc0148f709a5d03bb5c9b8899c47aebb6fb71e91386409",
        h_u64: 1,
        gx_hex: "000000c6858e06b70404e9cd9e3ecb662395b4429c648139053fb521f828af606b4d3dbaa14b5e77efe75928fe1dc127a2ffa8de3348b3c1856a429bf97e7e31c2e5bd66",
        gy_hex: "0000011839296a789a3bc0045c8a5fb42c7d1bd998f54449579b446817afbd17273e662c97ee72995ef42640c550b9013fad0761353c7086a272c24088be94769fd16650",
        hash_kind: .Sha512,
    });
}

pub fn secp256k1(): ShortCurve! {
    return ShortCurve.init(ShortCurveConfig{
        prime_kind: .K256,
        p_hex: "fffffffffffffffffffffffffffffffffffffffffffffffffffffffefffffc2f",
        a_hex: "0",
        b_hex: "7",
        n_hex: "fffffffffffffffffffffffffffffffebaaedce6af48a03bbfd25e8cd0364141",
        h_u64: 1,
        gx_hex: "79be667ef9dcbbac55a06295ce870b07029bfcdb2dce28d959f2815b16f81798",
        gy_hex: "483ada7726a3c4655da4fbfc0e1108a8fd17b448a68554199c47d08ffb10d4b8",
        hash_kind: .Sha256,
        beta_hex: "7ae96a2b657c07106e64479eac3434e99cf0497512f58995c1396c28719501ee",
        lambda_hex: "5363ad4cc05c30e0a5261c028812645a122e22ea20816678df02967c1b23bd72",
    });
}

pub fn curve25519(): MontCurve! {
    return MontCurve.init(MontCurveConfig{
        prime_kind: .P25519,
        p_hex: "7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffed",
        a_hex: "76d06",
        b_hex: "1",
        n_hex: "1000000000000000000000000000000014def9dea2f79cd65812631a5cf5d3ed",
        gx_hex: "9",
        hash_kind: .Sha256,
    });
}

pub fn ed25519(): EdwardsCurve! {
    return EdwardsCurve.init(EdwardsCurveConfig{
        prime_kind: .P25519,
        p_hex: "7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffed",
        a_neg_one: true,
        a_hex: "1",
        c_hex: "1",
        d_hex: "52036cee2b6ffe738cc740797779e89800700a4d4141d8ab75eb4dca135978a3",
        n_hex: "1000000000000000000000000000000014def9dea2f79cd65812631a5cf5d3ed",
        gx_hex: "216936d3cd6e53fec0a4e231fdd6dc5c692cc7609525a7b2c9562d608f25d51a",
        gy_hex: "6666666666666666666666666666666666666666666666666666666666666658",
        hash_kind: .Sha256,
    });
}

pub fn getShortCurve(name: string): ShortCurve! {
    if (std.mem.eql(u8, name, "secp256k1") || std.mem.eql(u8, name, "k256")) return secp256k1();
    if (std.mem.eql(u8, name, "p256") || std.mem.eql(u8, name, "secp256r1") || std.mem.eql(u8, name, "prime256v1")) return p256();
    if (std.mem.eql(u8, name, "p192") || std.mem.eql(u8, name, "secp192r1")) return p192();
    if (std.mem.eql(u8, name, "p224") || std.mem.eql(u8, name, "secp224r1")) return p224();
    if (std.mem.eql(u8, name, "p384") || std.mem.eql(u8, name, "secp384r1")) return p384();
    if (std.mem.eql(u8, name, "p521") || std.mem.eql(u8, name, "secp521r1")) return p521();
    return EllipticError.UnknownCurve;
}

pub fn getCurve(name: string): PresetCurve! {
    if (std.mem.eql(u8, name, "secp256k1") || std.mem.eql(u8, name, "k256")) {
        return PresetCurve.fromShort(try secp256k1());
    }
    if (std.mem.eql(u8, name, "p256") || std.mem.eql(u8, name, "secp256r1") || std.mem.eql(u8, name, "prime256v1")) {
        return PresetCurve.fromShort(try p256());
    }
    if (std.mem.eql(u8, name, "p192") || std.mem.eql(u8, name, "secp192r1")) {
        return PresetCurve.fromShort(try p192());
    }
    if (std.mem.eql(u8, name, "p224") || std.mem.eql(u8, name, "secp224r1")) {
        return PresetCurve.fromShort(try p224());
    }
    if (std.mem.eql(u8, name, "p384") || std.mem.eql(u8, name, "secp384r1")) {
        return PresetCurve.fromShort(try p384());
    }
    if (std.mem.eql(u8, name, "p521") || std.mem.eql(u8, name, "secp521r1")) {
        return PresetCurve.fromShort(try p521());
    }
    if (std.mem.eql(u8, name, "curve25519") || std.mem.eql(u8, name, "x25519")) {
        return PresetCurve.fromMont(try curve25519());
    }
    if (std.mem.eql(u8, name, "ed25519")) {
        return PresetCurve.fromEdwards(try ed25519());
    }
    return EllipticError.UnknownCurve;
}

pub fn listPresetCurves(): []const string {
    return [
        "p192",
        "p224",
        "p256",
        "p384",
        "p521",
        "secp256k1",
        "curve25519",
        "ed25519",
    ];
}
