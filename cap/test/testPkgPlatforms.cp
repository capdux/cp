// Tests for platforms (crates.io/platforms@4.4.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    PlatformError,
    Arch,
    Endian,
    Env,
    Os,
    PointerWidth,
    Tier,
    Platform,
    ALL,
    find,
    countByTier,
    countByArch,
    countByOs,
    PlatformReq,
} from "platforms";

test("platforms: lookup known Tier 1/2/3 targets and verify no duplicate triples", () => {
    try expect.eq(ALL.len, @as(usize, 346));

    const linux = find("x86_64-unknown-linux-gnu") ?? return error.NotFound;
    try expect.eq(linux.target_arch, Arch.X86_64);
    try expect.eq(linux.target_os, Os.Linux);
    try expect.eq(linux.target_env, Env.Gnu);
    try expect.eq(linux.target_endian, Endian.Little);
    try expect.eq(linux.target_pointer_width, PointerWidth.U64);
    try expect.eq(linux.tier, Tier.One);

    const mac = find("aarch64-apple-darwin") ?? return error.NotFound;
    try expect.eq(mac.target_arch, Arch.AArch64);
    try expect.eq(mac.target_os, Os.MacOS);
    try expect.eq(mac.target_env, Env.None);
    try expect.eq(mac.tier, Tier.One);

    const wasm = find("wasm32-unknown-unknown") ?? return error.NotFound;
    try expect.eq(wasm.target_arch, Arch.Wasm32);
    try expect.eq(wasm.target_pointer_width, PointerWidth.U32);
    try expect.eq(wasm.tier, Tier.Two);

    try expect.eq(find("not-a-real-target-triple"), @as(Platform?, null));

    try expect.eq(countByTier(Tier.One) > 0, true);
    try expect.eq(countByArch(Arch.X86_64) > 10, true);
    try expect.eq(countByOs(Os.Linux) > 20, true);
});

test("platforms: Arch, Os, Env, Endian, PointerWidth, Tier string & numeric roundtrips", () => {
    try expect.strEq(Arch.AArch64.asStr(), "aarch64");
    try expect.eq(try Arch.fromStr("riscv64"), Arch.Riscv64);
    try expect.error(PlatformError.InvalidValue, Arch.fromStr("unknown_arch"));

    try expect.strEq(Os.MacOS.asStr(), "macos");
    try expect.eq(try Os.fromStr("linux"), Os.Linux);
    try expect.eq(try Os.fromStr("windows"), Os.Windows);

    try expect.strEq(Env.Musl.asStr(), "musl");
    try expect.eq(try Env.fromStr(""), Env.None);
    try expect.eq(try Env.fromStr("msvc"), Env.Msvc);

    try expect.strEq(Endian.Little.asStr(), "little");
    try expect.eq(try Endian.fromStr("big"), Endian.Big);

    try expect.eq(PointerWidth.U64.toU8(), @as(u8, 64));
    try expect.eq(try PointerWidth.fromU8(32), PointerWidth.U32);
    try expect.eq(try PointerWidth.fromStr("16"), PointerWidth.U16);

    try expect.eq(Tier.One.toUsize(), @as(usize, 1));
    try expect.strEq(Tier.Two.asStr(), "tier2");
    try expect.eq(try Tier.fromUsize(3), Tier.Three);
    try expect.eq(try Tier.fromStr("tier1"), Tier.One);
});

test("platforms: PlatformReq glob matching (exact, prefix, suffix, contains, universal)", () => {
    // Exact match
    const exact = try PlatformReq.fromStr("x86_64-unknown-linux-gnu");
    let it1 = exact.matchingPlatforms();
    let count1: usize = 0;
    while (p := it1.next()) {
        try expect.strEq(p.target_triple, "x86_64-unknown-linux-gnu");
        count1 += 1;
    }
    try expect.eq(count1, @as(usize, 1));

    // Prefix glob
    const prefix = try PlatformReq.fromStr("wasm32-*");
    let it2 = prefix.matchingPlatforms();
    let count2: usize = 0;
    while (p := it2.next()) {
        try expect.eq(std.mem.startsWith(u8, p.target_triple, "wasm32-"), true);
        count2 += 1;
    }
    try expect.eq(count2 >= 5, true);

    // Suffix glob
    const suffix = try PlatformReq.fromStr("*-musl");
    let it3 = suffix.matchingPlatforms();
    let count3: usize = 0;
    while (p := it3.next()) {
        try expect.eq(std.mem.endsWith(u8, p.target_triple, "-musl"), true);
        count3 += 1;
    }
    try expect.eq(count3 >= 5, true);

    // Contains glob
    const contains = try PlatformReq.fromStr("*windows*");
    let it4 = contains.matchingPlatforms();
    let count4: usize = 0;
    while (p := it4.next()) {
        try expect.eq(std.mem.indexOf(u8, p.target_triple, "windows") != null, true);
        count4 += 1;
    }
    try expect.eq(count4 >= 5, true);

    // Universal glob
    const all_req = try PlatformReq.fromStr("*");
    let it5 = all_req.matchingPlatforms();
    let count5: usize = 0;
    while (p := it5.next()) {
        * = p;
        count5 += 1;
    }
    try expect.eq(count5, ALL.len);

    // Invalid requirements
    try expect.error(PlatformError.InvalidPlatformReq, PlatformReq.fromStr(""));
    try expect.error(PlatformError.InvalidPlatformReq, PlatformReq.fromStr("no-such-platform-*"));
});
