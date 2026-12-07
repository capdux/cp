// cap/test/testPkgEthnum.cp — Comprehensive tests for ethnum package (crates.io/ethnum@1.5.3 1:1 port)
import { test, expect } from "cap:test";
import {
    U256,
    I256,
    U512,
    Ordering,
    ParseIntError,
    u256CheckedAddSigned,
    u256SaturatingAddSigned,
    asU256,
    asI256,
    sumU256,
    productU256,
    formatU256Dec,
    formatU256Hex,
    formatU256HexPrefixed,
    formatU256HexPadded64,
    formatI256Dec,
    formatI256SignedHexPrefixed,
    parseU256Dec,
    parseU256Hex,
    parseU256Prefixed,
    parseI256Dec,
    parseI256Hex,
    parseI256Prefixed,
    SerdeFormat,
    U256Codec,
    I256Codec,
    serializeU256JsonHex,
    deserializeU256Json,
    encodeAbiU256Slice,
    decodeAbiU256Slice,
    udivmod4Knuth,
    udiv256By64,
    addMod256,
    mulMod256,
    expMod256,
    invMod256,
    gcd256,
    mulDivFloor,
    mulDivCeil,
    WAD,
    RAY,
    wadMul,
    wadDiv,
    rayMul,
    rayToWad,
    wadToRay,
    signedWadMul,
    WEI_PER_ETHER,
    formatWeiAsEther,
    evmDiv,
    evmSdiv,
    evmSignExtend,
    evmSar,
    toMinimalBeBytes,
    fromMinimalBeBytes,
    PrimeField256,
    BitSet256,
    i256DivFloor,
    i256DivCeil,
    U256Range,
} from "ethnum";

const std = @import("std");

test("ethnum: U256 arithmetic, wrapping, checked, saturating, overflowing, shifts", () => {
    const a = U256.fromWords(1, 0); // 2^128
    const b = U256.new(42);
    const sum = a.checkedAdd(b).?;
    expect(sum.high() == 1).toBe(true);
    expect(sum.low() == 42).toBe(true);

    // Overflowing & saturating at MAX
    const ov_add = U256.MAX.overflowingAdd(U256.ONE);
    expect(ov_add.overflow).toBe(true);
    expect(ov_add.value.eql(U256.ZERO)).toBe(true);
    expect(U256.MAX.checkedAdd(U256.ONE) == null).toBe(true);
    expect(U256.MAX.saturatingAdd(U256.new(99)).eql(U256.MAX)).toBe(true);

    // Underflow at ZERO
    const ov_sub = U256.ZERO.overflowingSub(U256.ONE);
    expect(ov_sub.overflow).toBe(true);
    expect(ov_sub.value.eql(U256.MAX)).toBe(true);
    expect(U256.ZERO.saturatingSub(U256.new(5)).eql(U256.ZERO)).toBe(true);

    // Multiplication & division across 128-bit boundary
    const big1 = U256.new(1_000_000_000_000_000_000); // 10^18
    const big2 = big1.checkedMul(big1).?; // 10^36
    const big3 = big2.checkedMul(big1).?; // 10^54
    const dm = big3.wrappingDivRem(big1);
    expect(dm.quot.eql(big2)).toBe(true);
    expect(dm.rem.isZero()).toBe(true);

    // Shifts, rotations, bit counts, isqrt, midpoint
    const sh = U256.ONE.wrappingShl(200);
    expect(sh.leadingZeros() == 55).toBe(true);
    expect(sh.trailingZeros() == 200).toBe(true);
    expect(sh.isPowerOfTwo()).toBe(true);
    expect(sh.wrappingShr(200).eql(U256.ONE)).toBe(true);
    expect(sh.rotateLeft(56).eql(U256.ONE)).toBe(true);
    expect(sh.rotateRight(200).eql(U256.ONE)).toBe(true);

    const sq = U256.new(12345678901234567890).wrappingMul(U256.new(12345678901234567890));
    expect(sq.isqrt().eql(U256.new(12345678901234567890))).toBe(true);
    expect(U256.MAX.midpoint(U256.MAX).eql(U256.MAX)).toBe(true);
    expect(U256.new(1000).checkedIlog10().? == 3).toBe(true);
});

test("ethnum: I256 signed arithmetic, Euclidean div/rem, floor/ceil, MIN/-1 overflow", () => {
    const neg7 = I256.new(-7);
    const pos3 = I256.new(3);
    const dm = neg7.wrappingDivRem(pos3);
    expect(dm.quot.eql(I256.new(-2))).toBe(true);
    expect(dm.rem.eql(I256.new(-1))).toBe(true);

    const euc = neg7.wrappingDivRemEuclid(pos3);
    expect(euc.quot.eql(I256.new(-3))).toBe(true);
    expect(euc.rem.eql(I256.new(2))).toBe(true);

    expect(i256DivFloor(neg7, pos3).eql(I256.new(-3))).toBe(true);
    expect(i256DivCeil(neg7, pos3).eql(I256.new(-2))).toBe(true);

    // MIN / -1 overflow checks
    expect(I256.MIN.checkedDiv(I256.MINUS_ONE) == null).toBe(true);
    expect(I256.MIN.checkedNeg() == null).toBe(true);
    expect(I256.MIN.checkedAbs() == null).toBe(true);
    expect(I256.MIN.saturatingAbs().eql(I256.MAX)).toBe(true);
    expect(I256.MIN.unsignedAbs().eql(U256.ONE.wrappingShl(255))).toBe(true);

    // Signed arithmetic right shift preserves sign
    const s_shr = I256.new(-16).wrappingShr(2);
    expect(s_shr.eql(I256.new(-4))).toBe(true);

    // Mixed U256 + I256
    expect(u256CheckedAddSigned(U256.new(10), I256.new(-3)).?.eql(U256.new(7))).toBe(true);
    expect(u256CheckedAddSigned(U256.new(2), I256.new(-5)) == null).toBe(true);
    expect(u256SaturatingAddSigned(U256.new(2), I256.new(-5)).eql(U256.ZERO)).toBe(true);

    // Generic asU256 / asI256 and slice reductions
    expect(asU256(123 as u32).eql(U256.new(123))).toBe(true);
    expect(asI256(-99 as i32).eql(I256.new(-99))).toBe(true);
    const arr: [3]U256 = [U256.new(10), U256.new(20), U256.new(30)];
    expect(sumU256(&arr).eql(U256.new(60))).toBe(true);
    expect(productU256(&arr).eql(U256.new(6000))).toBe(true);
});

test("ethnum: decimal, hex, prefixed parsing, formatting, and bytes round-trips", () => {
    let buf: [128]u8 = undefined;

    // U256::MAX decimal round-trip
    const max_dec = formatU256Dec(U256.MAX, &buf) catch unreachable;
    expect(std.mem.eql(u8, max_dec, "115792089237316195423570985008687907853269984665640564039457584007913129639935")).toBe(true);
    const parsed_max = parseU256Dec(max_dec) catch unreachable;
    expect(parsed_max.eql(U256.MAX)).toBe(true);

    // Overflow string detection
    const ov_parse = parseU256Dec("115792089237316195423570985008687907853269984665640564039457584007913129639936");
    expect(ov_parse == ParseIntError.PosOverflow).toBe(true);

    // I256::MIN decimal round-trip
    const min_dec = formatI256Dec(I256.MIN, &buf) catch unreachable;
    expect(std.mem.eql(u8, min_dec, "-57896044618658097711785492504343953926634992332820282019728792003956564819968")).toBe(true);
    const parsed_min = parseI256Dec(min_dec) catch unreachable;
    expect(parsed_min.eql(I256.MIN)).toBe(true);

    // Hex & prefixed parsing with underscores
    const h = parseU256Prefixed("0xdead_beef_cafe_babe") catch unreachable;
    const h_str = formatU256HexPrefixed(h, &buf) catch unreachable;
    expect(std.mem.eql(u8, h_str, "0xdeadbeefcafebabe")).toBe(true);

    const h_i = parseI256Prefixed("-0x10_00") catch unreachable;
    expect(h_i.eql(I256.new(-4096))).toBe(true);
    const hi_str = formatI256SignedHexPrefixed(h_i, &buf) catch unreachable;
    expect(std.mem.eql(u8, hi_str, "-0x1000")).toBe(true);

    // 32-byte BE / LE round-trip
    const val = U256.fromU64Words(0x0102030405060708, 0x1112131415161718, 0x2122232425262728, 0x3132333435363738);
    const be = val.toBeBytes();
    expect(be[0] == 0x01 && be[31] == 0x38).toBe(true);
    expect(U256.fromBeBytes(be).eql(val)).toBe(true);
    const le = val.toLeBytes();
    expect(le[0] == 0x38 && le[31] == 0x01).toBe(true);
    expect(U256.fromLeBytes(le).eql(val)).toBe(true);

    // Serde codecs & ABI batch encoding
    const codec = U256Codec.init(SerdeFormat.PaddedHexWord);
    const word_hex = codec.encode(U256.new(0x2A), &buf) catch unreachable;
    expect(word_hex.len == 66).toBe(true);
    expect((codec.decode(word_hex) catch unreachable).eql(U256.new(0x2A))).toBe(true);

    const j_hex = serializeU256JsonHex(U256.new(255), &buf) catch unreachable;
    expect(std.mem.eql(u8, j_hex, "\"0xff\"")).toBe(true);
    expect((deserializeU256Json(j_hex) catch unreachable).eql(U256.new(255))).toBe(true);

    const abi_in: [2]U256 = [U256.new(1), U256.MAX];
    let abi_buf: [64]u8 = undefined;
    const abi_bytes = encodeAbiU256Slice(&abi_in, &abi_buf) catch unreachable;
    let abi_out: [2]U256 = [U256.ZERO, U256.ZERO];
    const n_dec = decodeAbiU256Slice(abi_bytes, &abi_out) catch unreachable;
    expect(n_dec == 2 && abi_out[0].eql(U256.new(1)) && abi_out[1].eql(U256.MAX)).toBe(true);
});

test("ethnum: Knuth divmod, U512 mulDiv, WAD/RAY fixed-point, EVM opcodes, PrimeField256, BitSet256", () => {
    // Knuth Algorithm D vs binary division
    const dividend = U256.fromU64Words(0xFEDCBA9876543210, 0x0123456789ABCDEF, 0xAABBCCDDEEFF0011, 0x9988776655443322);
    const divisor = U256.fromU64Words(0, 0x123456789ABCDEF0, 0x0FEDCBA987654321, 0x55AA55AA55AA55AA);
    const knuth = udivmod4Knuth(dividend, divisor);
    const ref_dm = dividend.wrappingDivRem(divisor);
    expect(knuth.quot.eql(ref_dm.quot)).toBe(true);
    expect(knuth.rem.eql(ref_dm.rem)).toBe(true);
    expect(knuth.quot.wrappingMul(divisor).wrappingAdd(knuth.rem).eql(dividend)).toBe(true);

    const d64 = udiv256By64(U256.new(1000), 7);
    expect(d64.quot.eql(U256.new(142)) && d64.rem == 6).toBe(true);

    // Modular arithmetic + 512-bit mulDiv
    expect(addMod256(U256.MAX, U256.new(5), U256.new(10)).eql(U256.new(0))).toBe(true);
    const mdf = mulDivFloor(U256.MAX, U256.new(2), U256.new(2)).?;
    expect(mdf.eql(U256.MAX)).toBe(true);
    const mdc = mulDivCeil(U256.new(7), U256.new(1), U256.new(2)).?;
    expect(mdc.eql(U256.new(4))).toBe(true);
    expect(gcd256(U256.new(48), U256.new(18)).eql(U256.new(6))).toBe(true);
    expect(expMod256(U256.new(2), U256.new(10), U256.new(1000)).eql(U256.new(24))).toBe(true);

    // WAD / RAY fixed-point
    const one_half = U256.new(1_500_000_000_000_000_000);
    expect(wadMul(one_half, U256.new(2_000_000_000_000_000_000)).?.eql(U256.new(3_000_000_000_000_000_000))).toBe(true);
    expect(wadDiv(U256.new(3_000_000_000_000_000_000), one_half).?.eql(U256.new(2_000_000_000_000_000_000))).toBe(true);
    expect(rayToWad(wadToRay(WAD).?).eql(WAD)).toBe(true);
    expect(signedWadMul(I256.new(-2_000_000_000_000_000_000), I256.new(1_500_000_000_000_000_000)).?.eql(I256.new(-3_000_000_000_000_000_000))).toBe(true);

    // EVM opcodes & Wei formatting & minimal BE
    expect(evmDiv(U256.new(10), U256.ZERO).isZero()).toBe(true);
    expect(evmSdiv(I256.new(-10).asU256(), I256.new(3).asU256()).eql(I256.new(-3).asU256())).toBe(true);
    expect(evmSignExtend(U256.ZERO, U256.new(0xFF)).eql(U256.MAX)).toBe(true);
    expect(evmSar(U256.new(1), I256.new(-4).asU256()).eql(I256.new(-2).asU256())).toBe(true);
    let eth_buf: [64]u8 = undefined;
    const eth_str = formatWeiAsEther(U256.new(1_500_000_000_000_000_000), &eth_buf) catch unreachable;
    expect(std.mem.eql(u8, eth_str, "1.5")).toBe(true);
    let rlp_buf: [32]u8 = undefined;
    const min_be = toMinimalBeBytes(U256.new(0x0102), &rlp_buf) catch unreachable;
    expect(min_be.len == 2 && min_be[0] == 0x01 && min_be[1] == 0x02).toBe(true);
    expect((fromMinimalBeBytes(min_be) catch unreachable).eql(U256.new(0x0102))).toBe(true);

    // PrimeField256 (secp256k1)
    const fp = PrimeField256.secp256k1();
    const x = U256.new(123456789);
    const x_inv = fp.inv(x).?;
    expect(fp.mul(x, x_inv).eql(U256.ONE)).toBe(true);
    const x_sq = fp.square(x);
    const root = fp.sqrtMod3Mod4(x_sq).?;
    expect(fp.square(root).eql(x_sq)).toBe(true);

    // BitSet256 & U256Range
    let bs = BitSet256.empty();
    expect(bs.insert(3)).toBe(true);
    expect(bs.insert(200)).toBe(true);
    expect(bs.count() == 2).toBe(true);
    expect(bs.firstOne().? == 3 && bs.lastOne().? == 200).toBe(true);
    let it = bs.iter();
    expect(it.next().? == 3).toBe(true);
    expect(it.next().? == 200).toBe(true);
    expect(it.next() == null).toBe(true);

    let rng = U256Range.initStep(U256.new(10), U256.new(20), U256.new(5));
    expect(rng.next().?.eql(U256.new(10))).toBe(true);
    expect(rng.next().?.eql(U256.new(15))).toBe(true);
    expect(rng.next() == null).toBe(true);
});
