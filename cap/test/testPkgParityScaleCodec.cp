// cap/test/testPkgParityScaleCodec.cp — Comprehensive tests for parity-scale-codec (crates.io/parity-scale-codec@3.7.5)
import { test, expect } from "cap:test";
const std = @import("std");
import {
    ScaleError,
    SliceInput,
    CountedInput,
    MemTrackingInput,
    VecOutput,
    CompactU8,
    CompactU16,
    CompactU32,
    CompactU64,
    CompactU128,
    compactLenU32,
    compactLenU64,
    encodeU32,
    decodeU32,
    decodeAllU32,
    encodeI64,
    decodeI64,
    encodeBool,
    decodeBool,
    decodeNonZeroU32,
    OptionBool,
    ScaleDuration,
    encodeBytes,
    decodeBytes,
    encodeString,
    decodeString,
    decodeLength,
    encodeU32Slice,
    decodeU32Vec,
    BitOrder,
    ScaleBitVec,
    appendOrNewU32,
    MAX_ENCODED_LEN_COMPACT_U64,
    maxEncodedLenOption,
    memSizeOfBTree,
    ScaleJoiner,
    toKeyedVec,
    PairU32U64,
} from "parity-scale-codec";

test("parity-scale-codec: Compact integer encoding/decoding across all 4 modes", () => {
    const allocator = std.heap.page_allocator;

    // Mode 0b00: 0 -> [0x00], 63 -> [0xfc]
    const c0 = CompactU32.from(0).encode(allocator) catch "";
    defer allocator.free(c0);
    expect(c0.len == 1 && c0[0] == 0x00).toBe(true);

    const c42 = CompactU32.from(42).encode(allocator) catch "";
    defer allocator.free(c42);
    expect(c42.len == 1 && c42[0] == (42 << 2)).toBe(true);

    // Mode 0b01: 64 -> 2 bytes [0x01, 0x01]
    const c64 = CompactU32.from(64).encode(allocator) catch "";
    defer allocator.free(c64);
    expect(c64.len == 2 && c64[0] == 0x01 && c64[1] == 0x01).toBe(true);
    let in64 = SliceInput.init(c64);
    expect((CompactU32.decode(&in64).value ?? 0) == 64).toBe(true);

    // Mode 0b10: 16384 -> 4 bytes
    const c16k = CompactU32.from(16384).encode(allocator) catch "";
    defer allocator.free(c16k);
    expect(c16k.len == 4).toBe(true);
    let in16k = SliceInput.init(c16k);
    expect((CompactU32.decode(&in16k).value ?? 0) == 16384).toBe(true);

    // Mode 0b11: big-integer mode (u64 & u128)
    const big64: u64 = 1_000_000_000_000;
    const cb64 = CompactU64.from(big64).encode(allocator) catch "";
    defer allocator.free(cb64);
    expect(cb64.len == compactLenU64(big64)).toBe(true);
    let in64b = SliceInput.init(cb64);
    expect((CompactU64.decode(&in64b).value ?? 0) == big64).toBe(true);

    const big128: u128 = (@as(u128, 1) << 100) + 12345;
    const cb128 = CompactU128.from(big128).encode(allocator) catch "";
    defer allocator.free(cb128);
    let in128 = SliceInput.init(cb128);
    expect((CompactU128.decode(&in128).value ?? 0) == big128).toBe(true);

    // Reject non-minimal encoding (e.g., 0 encoded in 2-byte mode [0x01, 0x00])
    const non_min: [2]u8 = [0x01, 0x00];
    let in_nm = SliceInput.init(&non_min);
    expect(CompactU32.decode(&in_nm).isOk()).toBe(false);
    expect(compactLenU32(0) == 1 && MAX_ENCODED_LEN_COMPACT_U64 == 9).toBe(true);
});

test("parity-scale-codec: primitives, OptionBool, Duration, NonZero, DecodeAll, and Error chaining", () => {
    const allocator = std.heap.page_allocator;
    let out = VecOutput.init(allocator);
    defer out.deinit();

    * = encodeU32(&out, 0x1234_5678) catch {};
    * = encodeI64(&out, -9876543210) catch {};
    * = encodeBool(&out, true) catch {};
    * = OptionBool.some(false).encodeTo(&out) catch {};
    * = ScaleDuration.new(123, 456).encodeTo(&out) catch {};
    * = PairU32U64.new(7, 99).encodeTo(&out) catch {};

    let input = SliceInput.init(out.asSlice());
    expect((decodeU32(&input).value ?? 0) == 0x1234_5678).toBe(true);
    expect((decodeI64(&input).value ?? 0) == -9876543210).toBe(true);
    expect((decodeBool(&input).value ?? false) == true).toBe(true);
    const ob = OptionBool.decode(&input).value ?? OptionBool.none();
    expect(ob.eql(OptionBool.some(false))).toBe(true);
    const dur = ScaleDuration.decode(&input).value ?? ScaleDuration.new(0, 0);
    expect(dur.secs == 123 && dur.nanos == 456).toBe(true);
    const pair = PairU32U64.decode(&input).value ?? PairU32U64.new(0, 0);
    expect(pair.first == 7 && pair.second == 99).toBe(true);
    expect(input.isEmpty()).toBe(true);

    // NonZero rejects 0
    const zero4: [4]u8 = [0, 0, 0, 0];
    let z_in = SliceInput.init(&zero4);
    expect(decodeNonZeroU32(&z_in).isOk()).toBe(false);

    // DecodeAll rejects trailing bytes
    const extra5: [5]u8 = [1, 0, 0, 0, 99];
    expect(decodeAllU32(&extra5).isOk()).toBe(false);

    // Error chaining display
    const err = ScaleError.fromStr("root cause").chain("wrap cause").chain("final type");
    const fmt = err.format(allocator) catch "";
    defer allocator.free(fmt);
    expect(std.mem.eql(u8, fmt, "final type:\n\twrap cause:\n\t\troot cause\n")).toBe(true);
});

test("parity-scale-codec: strings, BitVec, EncodeAppend, CountedInput, MemTrackingInput, Joiner, KeyedVec", () => {
    const allocator = std.heap.page_allocator;
    let out = VecOutput.init(allocator);
    defer out.deinit();

    expect(encodeString(&out, "hello SCALE") == null).toBe(true);
    expect((decodeLength(out.asSlice()).value ?? 0) == 11).toBe(true);

    let s_in = SliceInput.init(out.asSlice());
    let counted = CountedInput.new(&s_in);
    expect(counted.remainingLen() == out.len()).toBe(true);
    const dec_str = decodeString(allocator, &s_in);
    expect(dec_str.isOk()).toBe(true);
    if (s := dec_str.value) {
        defer allocator.free(s);
        expect(std.mem.eql(u8, s, "hello SCALE")).toBe(true);
    }

    // Memory limit check
    let oom_in = SliceInput.initWithMemLimit(out.asSlice(), 5);
    expect(decodeBytes(allocator, &oom_in).isOk()).toBe(false);

    // EncodeAppend without decoding previous items
    const init_items: [1]u32 = [8];
    const step1 = appendOrNewU32(allocator, "", &init_items);
    expect(step1.isOk()).toBe(true);
    if (b1 := step1.value) {
        defer allocator.free(b1);
        const more_items: [3]u32 = [700, 800, 10];
        const step2 = appendOrNewU32(allocator, b1, &more_items);
        expect(step2.isOk()).toBe(true);
        if (b2 := step2.value) {
            defer allocator.free(b2);
            let vec_in = SliceInput.init(b2);
            const dec_v = decodeU32Vec(allocator, &vec_in);
            expect(dec_v.isOk()).toBe(true);
            if (items := dec_v.value) {
                defer allocator.free(items);
                expect(items.len == 4 && items[0] == 8 && items[1] == 700 && items[3] == 10).toBe(true);
            }
        }
    }

    // ScaleBitVec roundtrip
    let bv = ScaleBitVec.initZeros(allocator, 10, BitOrder.Lsb0) catch return;
    defer bv.deinit(allocator);
    bv.set(0, true);
    bv.set(9, true);
    let bv_out = VecOutput.init(allocator);
    defer bv_out.deinit();
    expect(bv.encodeTo(&bv_out) == null).toBe(true);
    let bv_in = SliceInput.init(bv_out.asSlice());
    const bv_res = ScaleBitVec.decode(allocator, &bv_in, BitOrder.Lsb0);
    expect(bv_res.isOk()).toBe(true);
    if (dec_bv := bv_res.value) {
        let mut_bv = dec_bv;
        defer mut_bv.deinit(allocator);
        expect(mut_bv.bit_len == 10 && mut_bv.get(0) && !mut_bv.get(1) && mut_bv.get(9)).toBe(true);
    }

    // Joiner, KeyedVec, MaxEncodedLen, memSizeOfBTree
    let joiner = ScaleJoiner.init(allocator);
    defer joiner.deinit();
    * = joiner.andU8(1) catch {};
    * = joiner.andU32(2) catch {};
    const keyed = toKeyedVec(allocator, "pfx:", joiner.asSlice()) catch "";
    defer allocator.free(keyed);
    expect(keyed.len == 9).toBe(true);
    expect(maxEncodedLenOption(4) == 5 && memSizeOfBTree(16, 10) > 0).toBe(true);
});
