// Regression test for packages/bitfield (1:1 port of crates.io/bitfield@0.21.0)

import {
    checkMsbLsbOrder,
    bitMaskU64,
    bitMaskU128,
    bitRangeU64,
    bitRangeI64,
    setBitRangeU64,
    BitFieldU8,
    BitFieldU16,
    BitFieldU32,
    BitFieldU64,
    BitFieldU128,
    BitOrder,
    FieldSpec,
    BitFieldSlice,
    BitFieldSliceMut,
    formatBitfieldDebug,
} from "../../packages/bitfield/src/index.cp";

const std = @import("std");

fn expect(cond: bool): !void {
    if (!cond) return error.TestExpectationFailed;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Scalar BitFieldU32: set/get ranges, signed sign-extension, single bit, masks, bitwise ops
    try expect(checkMsbLsbOrder(7, 4));
    try expect(!checkMsbLsbOrder(3, 5));
    try expect(BitFieldU32.fieldMask(7, 4) == 0xF0);
    try expect(bitMaskU64(63, 0) == 0xFFFF_FFFF_FFFF_FFFF);

    let bf = BitFieldU32.zero();
    bf.setBitRange(3, 0, 0xA);
    bf.setBitRange(7, 4, 0xF); // -1 as 4-bit signed
    bf.setBit(15, true);
    try expect(bf.bitRange(3, 0) == 0xA);
    try expect(bf.bitRange(7, 4) == 0xF);
    try expect(bf.bitRangeSigned(7, 4) == -1);
    try expect(bf.bit(15) == true);
    try expect(bf.bit(14) == false);

    let bf2 = BitFieldU32.init(0x00FF);
    const masked = bf.bitAnd(bf2);
    try expect(masked.raw == 0xFA);
    bf.bitXorAssign(BitFieldU32.init(0x000F));
    try expect(bf.bitRange(3, 0) == 0x5);

    // 2. Scalar BitFieldU128 cross-64-bit boundary
    let b128 = BitFieldU128.zero();
    b128.setBitRange(71, 60, 0xABC);
    try expect(b128.bitRange(71, 60) == 0xABC);
    try expect(bitMaskU128(127, 124) == (@as(u128, 0xF) << 124));

    // 3. LSB0 byte slice bitfield across byte boundaries
    let buf: [4]u8 = [0, 0, 0, 0];
    let mv = BitFieldSliceMut.lsb0(buf[0..]);
    mv.setBitRangeU64(11, 4, 0xAB);
    mv.setBit(20, true);
    try expect(mv.bitRangeU64(11, 4) == 0xAB);
    try expect(mv.bit(20) == true);
    try expect(buf[0] == 0xB0);
    try expect(buf[1] == 0x0A);

    // 4. MSB0 byte slice bitfield (network header bit order)
    let hdr: [4]u8 = [0, 0, 0, 0];
    let mh = BitFieldSliceMut.msb0(hdr[0..]);
    // IPv4-like version (bits 0..=3) = 4, IHL (bits 4..=7) = 5 -> byte 0 = 0x45
    mh.setBitRangeU64(3, 0, 4);
    mh.setBitRangeU64(7, 4, 5);
    mh.setBitRangeU64(15, 8, 0x10);
    try expect(hdr[0] == 0x45);
    try expect(hdr[1] == 0x10);
    try expect(mh.bitRangeU64(3, 0) == 4);
    try expect(mh.bitRangeU64(7, 4) == 5);

    // 5. Indexed FieldSpec array + formatBitfieldDebug
    let arr_buf: [2]u8 = [0, 0];
    let am = BitFieldSliceMut.lsb0(arr_buf[0..]);
    const nibble_arr = FieldSpec.array("nib", 3, 0, 4, false);
    am.setFieldAt(nibble_arr, 0, 3);
    am.setFieldAt(nibble_arr, 1, 9);
    am.setFieldAt(nibble_arr, 2, 15);
    try expect(am.asConst().getFieldAt(nibble_arr, 0) == 3);
    try expect(am.asConst().getFieldAt(nibble_arr, 1) == 9);
    try expect(am.asConst().getFieldAt(nibble_arr, 2) == 15);

    const specs: [2]FieldSpec = [
        FieldSpec.unsigned("a", 3, 0),
        FieldSpec.signedField("b", 7, 4),
    ];
    let dbg_buf: [1]u8 = [0xF3]; // a = 3, b = 0xF (-1)
    const dbg = try formatBitfieldDebug(alloc, "Flags", BitFieldSlice.lsb0(dbg_buf[0..]), specs[0..]);
    defer alloc.free(dbg);
    try expect(std.mem.eql(u8, dbg, "Flags { a: 3, b: -1 }"));
}
