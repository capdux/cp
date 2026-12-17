// Source: cp/cap/test/test_base58_check_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { Base58Error, encode, decode, encodeCheck, decodeCheck } from "cap:finance";

test("base58_check: raw Base58 encode/decode with leading zero bytes", () => {
    const alloc = std.testing.allocator;
    const raw: [5]u8 = [ 0x00, 0x00, 0x01, 0x02, 0x03 ];
    const enc = encode(alloc, &raw)?;
    defer alloc.free(enc);
    expect_eq(enc[0] == '1' && enc[1] == '1', true);

    const out = decode(alloc, enc)?;
    defer alloc.free(out);
    expect_eq(std.mem.eql(u8, out, &raw), true);
});

test("base58_check: Bitcoin Genesis P2PKH address official vector", () => {
    const alloc = std.testing.allocator;
    // Satoshi's Genesis block P2PKH hash160 -> 1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNa
    const hash160: [20]u8 = [
        0x62, 0xe9, 0x07, 0xb1, 0x5c, 0xbf, 0x27, 0xd5,
        0x42, 0x53, 0x99, 0xeb, 0xf6, 0xf0, 0xfb, 0x50,
        0xeb, 0xb8, 0x8f, 0x18,
    ];
    const addr = encodeCheck(alloc, 0x00, &hash160)?;
    defer alloc.free(addr);
    expect_eq(std.mem.eql(u8, addr, "1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNa"), true);

    const decoded = decodeCheck(alloc, addr)?;
    defer decoded.deinit(alloc);
    expect_eq(decoded.version, 0x00 as u8);
    expect_eq(std.mem.eql(u8, decoded.payload, &hash160), true);
});

test("base58_check: rejects corrupted checksum & invalid characters", () => {
    const alloc = std.testing.allocator;
    // Flip last char 'a' -> 'b'
    std.testing.expectError(Base58Error.InvalidChecksum, decodeCheck(alloc, "1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNb"))?;
    // '0', 'O', 'I', 'l' are forbidden in Base58
    std.testing.expectError(Base58Error.InvalidCharacter, decode(alloc, "0OIl"))?;
    std.testing.expectError(Base58Error.PayloadTooShort, decodeCheck(alloc, "11"))?;
});

test("base58_check: empty input and versioned WIF-style payload", () => {
    const alloc = std.testing.allocator;
    const empty_enc = encode(alloc, "")?;
    defer alloc.free(empty_enc);
    expect_eq(empty_enc.len, 0 as usize);

    const wif = encodeCheck(alloc, 0x80, "secret-key-32-bytes-placeholder!")?;
    defer alloc.free(wif);
    expect_eq(wif[0] == '5' || wif[0] == 'K' || wif[0] == 'L', true);
    const dec_wif = decodeCheck(alloc, wif)?;
    defer dec_wif.deinit(alloc);
    expect_eq(dec_wif.version, 0x80 as u8);
});

test("base58_check: cap.base58_check dynamic mount & zero leak", () => {
    const alloc = std.testing.allocator;
    const enc = cap.finance.encodeCheck(alloc, 0x05, "p2sh-payload-20bytes")?;
    defer alloc.free(enc);
    const dec_res = cap.finance.decodeCheck(alloc, enc)?;
    defer dec_res.deinit(alloc);
    expect_eq(dec_res.version, 0x05 as u8);
    expect_eq(std.mem.eql(u8, dec_res.payload, "p2sh-payload-20bytes"), true);
});
