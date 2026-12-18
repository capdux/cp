// Type definitions for CP

import { BigInteger, nbv } from "jsbn";
import { ECFieldElementFp, ECPointFp, ECCurveFp, zeroPadHex } from "./ec.cp";
import { X9ECParameters, secp128r1, secp160k1, secp160r1, secp192k1, secp192r1, secp224r1, secp256r1 } from "./sec.cp";
export enum NamedCurve {
    secp128r1,
    secp160k1,
    secp160r1,
    secp192k1,
    secp192r1,
    secp224r1,
    secp256r1
}

export fn getCurveByName(allocator: std.mem.Allocator, kind: NamedCurve): !X9ECParameters;
export struct ECKey {
    allocator: std.mem.Allocator,
    params: X9ECParameters,
    byte_len: usize,
    pub_point: ECPointFp?,
    priv_key: BigInteger?,
    public_key_hex: ([]u8)?,
    private_key_hex: ([]u8)?,
    fn fromPrivateHex(allocator: std.mem.Allocator, kind: NamedCurve, priv_hex: &[]u8): !ECKey;
    fn fromPublicHex(allocator: std.mem.Allocator, kind: NamedCurve, pub_hex: &[]u8): !ECKey;
    fn generate(allocator: std.mem.Allocator, kind: NamedCurve, seed_bytes: &[]u8): !ECKey;
    fn deinit(_: auto);
    fn deriveSharedSecretHex(allocator: std.mem.Allocator, peer: &ECKey): ![]u8;
}

