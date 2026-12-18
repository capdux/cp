// cap/test/testPkgAlloyRlp.cp — Comprehensive tests for alloy-rlp package
const std = @import("std");
import { test, expect } from "cap:test";
import { bytesEq } from "cap:bin";
import {
    EMPTY_STRING_CODE,
    EMPTY_LIST_CODE,
    RlpErrorKind,
    Header,
    SliceCursor,
    RlpBuf,
    Rlp,
    lengthOfLength,
    bytesEncodedLen,
    u64EncodedLen,
    payloadLengthFromLength,
    encodeBytes,
    encodeU64,
    encodeU128,
    encodeBytesList,
    decodeExactBytes,
    decodeExactU64,
    decodeExactU128,
    decodeExactBool,
    decodeFixedBytes,
    decodeAppendU64,
} from "alloy-rlp";

test("alloy-rlp: Ethereum RLP byte string & integer vectors", () => {
    const alloc = std.heap.page_allocator;

    // Empty string -> 0x80
    let e0 = encodeBytes(alloc, "");
    defer e0.deinit();
    const exp0: [1]u8 = [0x80];
    expect(bytesEq(e0.asSlice(), exp0[0..1])).toBe(true);
    expect(bytesEq(decodeExactBytes(e0.asSlice()).value, "")).toBe(true);

    // "dog" -> [0x83, 'd', 'o', 'g']
    let edog = encodeBytes(alloc, "dog");
    defer edog.deinit();
    const exp_dog: [4]u8 = [0x83, 'd', 'o', 'g'];
    expect(bytesEq(edog.asSlice(), exp_dog[0..4])).toBe(true);
    expect(bytesEq(decodeExactBytes(edog.asSlice()).value, "dog")).toBe(true);

    // Single byte < 0x80 -> itself
    const sb: [1]u8 = [0x7F];
    let esb = encodeBytes(alloc, sb[0..1]);
    defer esb.deinit();
    expect(bytesEq(esb.asSlice(), sb[0..1])).toBe(true);

    // Single byte >= 0x80 -> [0x81, 0x80]
    const hb: [1]u8 = [0x80];
    let ehb = encodeBytes(alloc, hb[0..1]);
    defer ehb.deinit();
    const exp_hb: [2]u8 = [0x81, 0x80];
    expect(bytesEq(ehb.asSlice(), exp_hb[0..2])).toBe(true);

    // Long string (>55 bytes): "Lorem ipsum..." (56 bytes)
    const lorem = "Lorem ipsum dolor sit amet, consectetur adipisicing elit";
    expect(lorem.len == 56).toBe(true);
    let el = encodeBytes(alloc, lorem);
    defer el.deinit();
    expect(el.len() == 58).toBe(true);
    expect(el.asSlice()[0] == 0xB8).toBe(true);
    expect(el.asSlice()[1] == 56).toBe(true);
    expect(bytesEq(decodeExactBytes(el.asSlice()).value, lorem)).toBe(true);

    // Integers: 0 -> [0x80], 15 -> [0x0f], 1024 -> [0x82, 0x04, 0x00]
    let n0 = encodeU64(alloc, 0);
    defer n0.deinit();
    expect(n0.len() == 1 and n0.asSlice()[0] == EMPTY_STRING_CODE).toBe(true);
    expect(decodeExactU64(n0.asSlice()).value == 0).toBe(true);

    let n15 = encodeU64(alloc, 15);
    defer n15.deinit();
    expect(n15.len() == 1 and n15.asSlice()[0] == 15).toBe(true);
    expect(decodeExactU64(n15.asSlice()).value == 15).toBe(true);

    let n1024 = encodeU64(alloc, 1024);
    defer n1024.deinit();
    const exp1024: [3]u8 = [0x82, 0x04, 0x00];
    expect(bytesEq(n1024.asSlice(), exp1024[0..3])).toBe(true);
    expect(decodeExactU64(n1024.asSlice()).value == 1024).toBe(true);

    // u128 roundtrip
    const big: u128 = 0x0123456789ABCDEF_FEDCBA9876543210;
    let nbig = encodeU128(alloc, big);
    defer nbig.deinit();
    expect(decodeExactU128(nbig.asSlice()).value == big).toBe(true);
});

test("alloy-rlp: lists, Rlp cursor, PayloadView, bools, fixed arrays, and canonical errors", () => {
    const alloc = std.heap.page_allocator;

    // List ["cat", "dog"] -> [0xc8, 0x83, 'c', 'a', 't', 0x83, 'd', 'o', 'g']
    const animals: [2][]const u8 = ["cat", "dog"];
    let elist = encodeBytesList(alloc, animals[0..2]);
    defer elist.deinit();
    const exp_list: [9]u8 = [0xC8, 0x83, 'c', 'a', 't', 0x83, 'd', 'o', 'g'];
    expect(bytesEq(elist.asSlice(), exp_list[0..9])).toBe(true);

    // Rlp list decoder
    const rlp_res = Rlp.init(elist.asSlice());
    expect(rlp_res.isOk()).toBe(true);
    let rlp = rlp_res.value;
    expect(bytesEq(rlp.nextStr().value ?? "", "cat")).toBe(true);
    expect(bytesEq(rlp.nextStr().value ?? "", "dog")).toBe(true);
    expect(rlp.nextStr().value == null).toBe(true);

    // Header.decodeRaw -> PayloadView
    let cur = SliceCursor.init(elist.asSlice());
    const view_res = Header.decodeRaw(alloc, &cur);
    expect(view_res.isOk()).toBe(true);
    let view = view_res.value;
    defer view.deinit();
    expect(view.is_list).toBe(true);
    expect(view.itemCount() == 2).toBe(true);

    // Bool & u64 list roundtrip
    let buf = RlpBuf.init(alloc);
    defer buf.deinit();
    expect(buf.encodeBool(true)).toBe(true);
    expect(decodeExactBool(buf.asSlice()).value == true).toBe(true);
    buf.clear();
    expect(buf.encodeBool(false)).toBe(true);
    expect(decodeExactBool(buf.asSlice()).value == false).toBe(true);

    const nums: [3]u64 = [0, 127, 65535];
    buf.clear();
    expect(buf.encodeU64List(nums[0..3])).toBe(true);
    let out_nums: std.ArrayListUnmanaged(u64) = .empty;
    defer out_nums.deinit(alloc);
    let cur_nums = SliceCursor.init(buf.asSlice());
    expect(decodeAppendU64(alloc, &cur_nums, &out_nums).isNone()).toBe(true);
    expect(out_nums.items.len == 3 and out_nums.items[2] == 65535).toBe(true);

    // Fixed array [4]u8
    buf.clear();
    const ip4: [4]u8 = [192, 168, 1, 1];
    expect(buf.encodeIpv4(ip4)).toBe(true);
    let cur_ip = SliceCursor.init(buf.asSlice());
    const dec_ip = decodeFixedBytes(4, &cur_ip);
    expect(dec_ip.isOk() and dec_ip.value[0] == 192 and dec_ip.value[3] == 1).toBe(true);

    // lengthOfLength & payloadLengthFromLength
    expect(lengthOfLength(0) == 1).toBe(true);
    expect(lengthOfLength(55) == 1).toBe(true);
    expect(lengthOfLength(56) == 2).toBe(true);
    expect(lengthOfLength(256) == 3).toBe(true);
    expect(payloadLengthFromLength(58) == 56).toBe(true);
    expect(bytesEncodedLen("dog") == 4).toBe(true);
    expect(u64EncodedLen(1024) == 3).toBe(true);

    // Canonical error checks
    const bad_single: [2]u8 = [0x81, 0x05];
    expect(decodeExactBytes(bad_single[0..2]).err.kind == .NonCanonicalSingleByte).toBe(true);

    const bad_lz: [2]u8 = [0x82, 0x00];
    expect(decodeExactU64(bad_lz[0..2]).err.kind == .InputTooShort).toBe(true);

    const bad_lz2: [3]u8 = [0x82, 0x00, 0x01];
    expect(decodeExactU64(bad_lz2[0..3]).err.kind == .LeadingZero).toBe(true);

    const bad_size: [2]u8 = [0xB8, 0x05];
    expect(decodeExactBytes(bad_size[0..2]).err.kind == .NonCanonicalSize).toBe(true);

    const empty_list: [1]u8 = [EMPTY_LIST_CODE];
    expect(decodeExactBytes(empty_list[0..1]).err.kind == .UnexpectedList).toBe(true);
});
