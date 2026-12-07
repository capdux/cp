// cap/test/testPkgMultibase.cp — Tests for multibase package
const std = @import("std");
import { test, expect } from "cap:test";
import { Base, encode, decode } from "multibase";

test("multibase: Base58Btc & Base58Flickr (via bs58)", () => {
    const alloc = std.testing.allocator;
    const enc = encode(alloc, Base.Base58Btc, "hello") catch unreachable;
    defer alloc.free(enc);
    expect(enc).toBe("zCn8eVZg");

    let decoded = decode(alloc, enc) catch unreachable;
    defer decoded.deinit(alloc);
    expect(decoded.base == Base.Base58Btc).toBe(true);
    expect(decoded.data).toBe("hello");

    const enc_f = encode(alloc, Base.Base58Flickr, "hello") catch unreachable;
    defer alloc.free(enc_f);
    expect(enc_f[0] == 'Z').toBe(true);
    let decoded_f = decode(alloc, enc_f) catch unreachable;
    defer decoded_f.deinit(alloc);
    expect(decoded_f.base == Base.Base58Flickr).toBe(true);
    expect(decoded_f.data).toBe("hello");
});

test("multibase: Base16 & Base64 variants (via data-encoding & cap:base64)", () => {
    const alloc = std.testing.allocator;
    const hex_lo = encode(alloc, Base.Base16Lower, "yes mani !") catch unreachable;
    defer alloc.free(hex_lo);
    expect(hex_lo).toBe("f796573206d616e692021");
    let d1 = decode(alloc, hex_lo) catch unreachable;
    defer d1.deinit(alloc);
    expect(d1.base == Base.Base16Lower).toBe(true);
    expect(d1.data).toBe("yes mani !");

    const hex_up = encode(alloc, Base.Base16Upper, "yes mani !") catch unreachable;
    defer alloc.free(hex_up);
    expect(hex_up).toBe("F796573206D616E692021");

    const b64 = encode(alloc, Base.Base64, "yes mani !") catch unreachable;
    defer alloc.free(b64);
    expect(b64).toBe("meWVzIG1hbmkgIQ");
    let d2 = decode(alloc, b64) catch unreachable;
    defer d2.deinit(alloc);
    expect(d2.base == Base.Base64).toBe(true);
    expect(d2.data).toBe("yes mani !");

    const b64p = encode(alloc, Base.Base64Pad, "yes mani !") catch unreachable;
    defer alloc.free(b64p);
    expect(b64p).toBe("MeWVzIG1hbmkgIQ==");
    let d3 = decode(alloc, b64p) catch unreachable;
    defer d3.deinit(alloc);
    expect(d3.base == Base.Base64Pad).toBe(true);
    expect(d3.data).toBe("yes mani !");

    const b64u = encode(alloc, Base.Base64UrlPad, "yes mani ?") catch unreachable;
    defer alloc.free(b64u);
    let d4 = decode(alloc, b64u) catch unreachable;
    defer d4.deinit(alloc);
    expect(d4.base == Base.Base64UrlPad).toBe(true);
    expect(d4.data).toBe("yes mani ?");
});

test("multibase: Base2, Base8, Base10, Base32, Base36, Base45, Identity, Base256Emoji roundtrip", () => {
    const alloc = std.testing.allocator;
    const msg = "yes mani !";

    const bases: [17]Base = [
        Base.Identity,
        Base.Base2,
        Base.Base8,
        Base.Base10,
        Base.Base32Lower,
        Base.Base32Upper,
        Base.Base32PadLower,
        Base.Base32PadUpper,
        Base.Base32HexLower,
        Base.Base32HexUpper,
        Base.Base32HexPadLower,
        Base.Base32HexPadUpper,
        Base.Base32Z,
        Base.Base36Lower,
        Base.Base36Upper,
        Base.Base45,
        Base.Base256Emoji,
    ];

    for (b of bases) {
        const enc = encode(alloc, b, msg) catch unreachable;
        defer alloc.free(enc);
        let decoded = decode(alloc, enc) catch unreachable;
        defer decoded.deinit(alloc);
        expect(decoded.base == b).toBe(true);
        expect(decoded.data).toBe(msg);
    }

    const b32 = encode(alloc, Base.Base32Lower, msg) catch unreachable;
    defer alloc.free(b32);
    expect(b32).toBe("bpfsxgidnmfxgsibb");

    const bad_empty = decode(alloc, "");
    expect(bad_empty == error.InvalidBaseString).toBe(true);
    const bad_code = Base.fromCode('?');
    expect(bad_code == error.UnknownBase).toBe(true);
});
