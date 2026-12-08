import {
    CpuBits,
    TargetArch,
    CpuBitsError,
    TargetOverride,
    TargetProfile,
    CPUBITS,
    CURRENT_CPU_BITS,
    Word,
    SignedWord,
    DoubleWord,
    WORD_BYTES,
    WORD_BITS,
    detectCurrentBits,
    is16Bit,
    is32Bit,
    is64Bit,
    select3,
    selectCurrent,
    select16Or32Vs64,
    select16Vs32Or64,
    selectOnly,
    CfgBranch,
    cfgIfSelect,
    selectForProfile,
} from "../../packages/cpubits/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    * = alloc;

    // 1. Current host detection consistency
    try std.testing.expect(CPUBITS == 16 or CPUBITS == 32 or CPUBITS == 64);
    try std.testing.expectEqual(CPUBITS, CURRENT_CPU_BITS.asU32());
    try std.testing.expectEqual(CPUBITS, detectCurrentBits().asU32());
    try std.testing.expectEqual(CPUBITS, WORD_BITS);
    try std.testing.expectEqual(@as(usize, CPUBITS / 8), WORD_BYTES);
    try std.testing.expectEqual(@sizeOf(Word), @sizeOf(SignedWord));
    try std.testing.expectEqual(@sizeOf(Word) * 2, @sizeOf(DoubleWord));

    // Exactly one of is16Bit / is32Bit / is64Bit is true
    let true_count: u32 = 0;
    if (is16Bit()) true_count += 1;
    if (is32Bit()) true_count += 1;
    if (is64Bit()) true_count += 1;
    try std.testing.expectEqual(@as(u32, 1), true_count);

    // 2. CpuBits parsing & formatting
    try std.testing.expectEqual(CpuBits.bits16, CpuBits.fromStr("16").?);
    try std.testing.expectEqual(CpuBits.bits32, CpuBits.fromStr(" 32 ").?);
    try std.testing.expectEqual(CpuBits.bits64, CpuBits.fromStr("64").?);
    try std.testing.expect(CpuBits.fromStr("128") == null);
    try std.testing.expectEqualStrings("64", CpuBits.bits64.asStr());
    try std.testing.expectEqual(@as(usize, 8), CpuBits.bits64.asBytes());
    try std.testing.expectEqual(CpuBits.bits32, CpuBits.bits16.clampMin32());
    try std.testing.expectEqual(CpuBits.bits64, CpuBits.bits64.clampMin32());
    try std.testing.expectEqual(CpuBits.bits32, CpuBits.bits64.clampMax32());

    // 3. Heuristic promotion rules: wasm32 and ARMv7 promote 32-bit -> 64-bit
    const wasm_prof = TargetProfile.init(32, TargetArch.wasm32, false);
    try std.testing.expect(wasm_prof.enables64BitPromotion());
    try std.testing.expectEqual(CpuBits.bits64, try wasm_prof.detect());

    const armv7_prof = TargetProfile.init(32, TargetArch.arm, true);
    try std.testing.expect(armv7_prof.enables64BitPromotion());
    try std.testing.expectEqual(CpuBits.bits64, try armv7_prof.detect());

    const armv6_prof = TargetProfile.init(32, TargetArch.arm, false);
    try std.testing.expect(!armv6_prof.enables64BitPromotion());
    try std.testing.expectEqual(CpuBits.bits32, try armv6_prof.detect());

    const avr_prof = TargetProfile.init(16, TargetArch.avr, false);
    try std.testing.expectEqual(CpuBits.bits16, try avr_prof.detect());

    // 4. Explicit overrides take precedence over heuristics
    const forced32 = wasm_prof.withOverride(CpuBits.bits32);
    try std.testing.expectEqual(CpuBits.bits32, try forced32.detect());

    const parsed_ov = try TargetOverride.parse("cpubits=\"64\"");
    try std.testing.expectEqual(CpuBits.bits64, parsed_ov.bits.?);

    const bad_prof = TargetProfile.init(128, TargetArch.other, false);
    try std.testing.expectError(CpuBitsError.UnsupportedPointerWidth, bad_prof.detect());

    // 5. Selection helpers & cfgIfSelect
    try std.testing.expectEqual(@as(u32, 32), select16Or32Vs64(u32, CpuBits.bits16, 32, 64));
    try std.testing.expectEqual(@as(u32, 64), select16Or32Vs64(u32, CpuBits.bits64, 32, 64));
    try std.testing.expectEqual(@as(u32, 16), select16Vs32Or64(u32, CpuBits.bits16, 16, 32));
    try std.testing.expectEqual(@as(u32, 32), select16Vs32Or64(u32, CpuBits.bits64, 16, 32));
    try std.testing.expectEqual(@as(u32, 99), selectOnly(u32, CpuBits.bits64, CpuBits.bits64, 99).?);
    try std.testing.expect(selectOnly(u32, CpuBits.bits32, CpuBits.bits64, 99) == null);
    try std.testing.expectEqual(CPUBITS, selectCurrent(u32, 16, 32, 64));
    try std.testing.expectEqual(@as(u32, 64), try selectForProfile(u32, wasm_prof, 16, 32, 64));

    const B = CfgBranch(u32);
    const branches: [3]B = [
        B { predicate: false, value: 10 },
        B { predicate: true, value: 20 },
        B { predicate: true, value: 30 },
    ];
    try std.testing.expectEqual(@as(u32, 20), cfgIfSelect(u32, branches[0..3], 99));
}
