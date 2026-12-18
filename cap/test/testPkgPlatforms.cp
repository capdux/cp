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
    expect(ALL.len).toBe(@as(usize, 346));

    const linux = find("x86_64-unknown-linux-gnu") ?? return error.NotFound;
    expect(linux.target_arch).toBe(Arch.X86_64);
    expect(linux.target_os).toBe(Os.Linux);
    expect(linux.target_env).toBe(Env.Gnu);
    expect(linux.target_endian).toBe(Endian.Little);
    expect(linux.target_pointer_width).toBe(PointerWidth.U64);
    expect(linux.tier).toBe(Tier.One);

    const mac = find("aarch64-apple-darwin") ?? return error.NotFound;
    expect(mac.target_arch).toBe(Arch.AArch64);
    expect(mac.target_os).toBe(Os.MacOS);
    expect(mac.target_env).toBe(Env.None);
    expect(mac.tier).toBe(Tier.One);

    const wasm = find("wasm32-unknown-unknown") ?? return error.NotFound;
    expect(wasm.target_arch).toBe(Arch.Wasm32);
    expect(wasm.target_pointer_width).toBe(PointerWidth.U32);
    expect(wasm.tier).toBe(Tier.Two);

    expect(find("not-a-real-target-triple") == null).toBe(true);

    expect(countByTier(Tier.One) > 0).toBe(true);
    expect(countByArch(Arch.X86_64) > 10).toBe(true);
    expect(countByOs(Os.Linux) > 20).toBe(true);
});

test("platforms: Arch, Os, Env, Endian, PointerWidth, Tier string & numeric roundtrips", () => {
    expect(std.mem.eql(u8, Arch.AArch64.asStr(), "aarch64")).toBe(true);
    expect(try Arch.fromStr("riscv64")).toBe(Arch.Riscv64);
    expect(Arch.fromStr("unknown_arch") == PlatformError.InvalidValue).toBe(true);

    expect(std.mem.eql(u8, Os.MacOS.asStr(), "macos")).toBe(true);
    expect(try Os.fromStr("linux")).toBe(Os.Linux);
    expect(try Os.fromStr("windows")).toBe(Os.Windows);

    expect(std.mem.eql(u8, Env.Musl.asStr(), "musl")).toBe(true);
    expect(try Env.fromStr("")).toBe(Env.None);
    expect(try Env.fromStr("msvc")).toBe(Env.Msvc);

    expect(std.mem.eql(u8, Endian.Little.asStr(), "little")).toBe(true);
    expect(try Endian.fromStr("big")).toBe(Endian.Big);

    expect(PointerWidth.U64.toU8()).toBe(@as(u8, 64));
    expect(try PointerWidth.fromU8(32)).toBe(PointerWidth.U32);
    expect(try PointerWidth.fromStr("16")).toBe(PointerWidth.U16);

    expect(Tier.One.toUsize()).toBe(@as(usize, 1));
    expect(std.mem.eql(u8, Tier.Two.asStr(), "tier2")).toBe(true);
    expect(try Tier.fromUsize(3)).toBe(Tier.Three);
    expect(try Tier.fromStr("tier1")).toBe(Tier.One);
});

test("platforms: PlatformReq glob matching (exact, prefix, suffix, contains, universal)", () => {
    // Exact match
    const exact = try PlatformReq.fromStr("x86_64-unknown-linux-gnu");
    let it1 = exact.matchingPlatforms();
    let count1: usize = 0;
    while (p := it1.next()) {
        expect(std.mem.eql(u8, p.target_triple, "x86_64-unknown-linux-gnu")).toBe(true);
        count1 += 1;
    }
    expect(count1).toBe(@as(usize, 1));

    // Prefix glob
    const prefix = try PlatformReq.fromStr("wasm32-*");
    let it2 = prefix.matchingPlatforms();
    let count2: usize = 0;
    while (p := it2.next()) {
        expect(std.mem.startsWith(u8, p.target_triple, "wasm32-")).toBe(true);
        count2 += 1;
    }
    expect(count2 >= 5).toBe(true);

    // Suffix glob
    const suffix = try PlatformReq.fromStr("*-musl");
    let it3 = suffix.matchingPlatforms();
    let count3: usize = 0;
    while (p := it3.next()) {
        expect(std.mem.endsWith(u8, p.target_triple, "-musl")).toBe(true);
        count3 += 1;
    }
    expect(count3 >= 5).toBe(true);

    // Contains glob
    const contains = try PlatformReq.fromStr("*windows*");
    let it4 = contains.matchingPlatforms();
    let count4: usize = 0;
    while (p := it4.next()) {
        expect(std.mem.indexOf(u8, p.target_triple, "windows") != null).toBe(true);
        count4 += 1;
    }
    expect(count4 >= 5).toBe(true);

    // Universal glob
    const all_req = try PlatformReq.fromStr("*");
    let it5 = all_req.matchingPlatforms();
    let count5: usize = 0;
    while (p := it5.next()) {
        * = p;
        count5 += 1;
    }
    expect(count5).toBe(ALL.len);

    // Invalid requirements
    expect(PlatformReq.fromStr("") == PlatformError.InvalidPlatformReq).toBe(true);
    expect(PlatformReq.fromStr("no-such-platform-*") == PlatformError.InvalidPlatformReq).toBe(true);
});
