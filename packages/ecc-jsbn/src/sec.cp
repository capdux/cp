// Named SEC Elliptic Curves (secp128r1, secp160k1, secp160r1, secp192k1, secp192r1, secp224r1, secp256r1)
const std = @import("std");
import { BigInteger, nbv } from "jsbn";
import { ECCurveFp, ECPointFp } from "./ec.cp";

pub struct X9ECParameters {
    curve: ECCurveFp,
    g: ECPointFp,
    n: BigInteger,
    h: BigInteger,

    pub fn deinit(*_) {
        _.curve.deinit();
        _.g.deinit();
        _.n.deinit();
        _.h.deinit();
    }

    pub fn getCurve(*_): &ECCurveFp { return &_.curve; }
    pub fn getG(*_): &ECPointFp { return &_.g; }
    pub fn getN(*_): &BigInteger { return &_.n; }
    pub fn getH(*_): &BigInteger { return &_.h; }
}

fn buildCurveParams(allocator: std.mem.Allocator, p_hex: []const u8, a_hex: []const u8, b_hex: []const u8, n_hex: []const u8, g_hex: []const u8): !X9ECParameters {
    let p = try BigInteger.fromString(allocator, p_hex, 16);
    defer p.deinit();
    let a = try BigInteger.fromString(allocator, a_hex, 16);
    defer a.deinit();
    let b = try BigInteger.fromString(allocator, b_hex, 16);
    defer b.deinit();
    let n = try BigInteger.fromString(allocator, n_hex, 16);
    errdefer n.deinit();
    let h = try nbv(allocator, 1);
    errdefer h.deinit();
    let curve = try ECCurveFp.init(allocator, &p, &a, &b);
    errdefer curve.deinit();
    let g = try curve.decodePointHex(allocator, g_hex);
    return X9ECParameters{ curve: curve, g: g, n: n, h: h };
}

pub fn secp128r1(allocator: std.mem.Allocator): !X9ECParameters {
    return buildCurveParams(allocator, "FFFFFFFDFFFFFFFFFFFFFFFFFFFFFFFF", "FFFFFFFDFFFFFFFFFFFFFFFFFFFFFFFC", "E87579C11079F43DD824993C2CEE5ED3", "FFFFFFFE0000000075A30D1B9038A115", "04161FF7528B899B2D0C28607CA52C5B86CF5AC8395BAFEB13C02DA292DDED7A83");
}

pub fn secp160k1(allocator: std.mem.Allocator): !X9ECParameters {
    return buildCurveParams(allocator, "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFAC73", "0", "7", "0100000000000000000001B8FA16DFAB9ACA16B6B3", "043B4C382CE37AA192A4019E763036F4F5DD4D7EBB938CF935318FDCED6BC28286531733C3F03C4FEE");
}

pub fn secp160r1(allocator: std.mem.Allocator): !X9ECParameters {
    return buildCurveParams(allocator, "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF7FFFFFFF", "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF7FFFFFFC", "1C97BEFC54BD7A8B65ACF89F81D4D4ADC565FA45", "0100000000000000000001F4C8F927AED3CA752257", "044A96B5688EF573284664698968C38BB913CBFC8223A628553168947D59DCC912042351377AC5FB32");
}

pub fn secp192k1(allocator: std.mem.Allocator): !X9ECParameters {
    return buildCurveParams(allocator, "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFEE37", "0", "3", "FFFFFFFFFFFFFFFFFFFFFFFE26F2FC170F69466A74DEFD8D", "04DB4FF10EC057E9AE26B07D0280B7F4341DA5D1B1EAE06C7D9B2F2F6D9C5628A7844163D015BE86344082AA88D95E2F9D");
}

pub fn secp192r1(allocator: std.mem.Allocator): !X9ECParameters {
    return buildCurveParams(allocator, "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFF", "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFC", "64210519E59C80E70FA7E9AB72243049FEB8DEECC146B9B1", "FFFFFFFFFFFFFFFFFFFFFFFF99DEF836146BC9B1B4D22831", "04188DA80EB03090F67CBF20EB43A18800F4FF0AFD82FF101207192B95FFC8DA78631011ED6B24CDD573F977A11E794811");
}

pub fn secp224r1(allocator: std.mem.Allocator): !X9ECParameters {
    return buildCurveParams(allocator, "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF000000000000000000000001", "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFFFFFFFFFFFFFFFFFFFE", "B4050A850C04B3ABF54132565044B0B7D7BFD8BA270B39432355FFB4", "FFFFFFFFFFFFFFFFFFFFFFFFFFFF16A2E0B8F03E13DD29455C5C2A3D", "04B70E0CBD6BB4BF7F321390B94A03C1D356C21122343280D6115C1D21BD376388B5F723FB4C22DFE6CD4375A05A07476444D5819985007E34");
}

pub fn secp256r1(allocator: std.mem.Allocator): !X9ECParameters {
    return buildCurveParams(allocator, "FFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFF", "FFFFFFFF00000001000000000000000000000000FFFFFFFFFFFFFFFFFFFFFFFC", "5AC635D8AA3A93E7B3EBBD55769886BC651D06B0CC53B0F63BCE3C3E27D2604B", "FFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551", "046B17D1F2E12C4247F8BCE6E563A440F277037D812DEB33A0F4A13945D898C2964FE342E2FE1A7F9B8EE7EB4A7C0F9E162BCE33576B315ECECBB6406837BF51F5");
}
