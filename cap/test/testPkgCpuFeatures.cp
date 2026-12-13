// Unit tests for packages/cpu-features (npm/cpu-features@0.0.10)
const std = @import("std");
import {
    AARCH64_HWCAP2_SVE2,
    AARCH64_HWCAP_AES,
    AARCH64_HWCAP_ASIMD,
    AARCH64_HWCAP_CRC32,
    AT_HWCAP,
    AT_HWCAP2,
    AT_PAGESZ,
    AppleSiliconGen,
    CacheInfo,
    CacheType,
    CoreKind,
    CpuArch,
    CpuFeaturesResult,
    CpuVendor,
    CpuidLeaf,
    ElfAuxvEntry,
    FeatureBitset256,
    HypervisorKind,
    IsaCapabilities,
    LOONGARCH_HWCAP_LASX,
    MIPS_HWCAP_MSA,
    PF_AVX2_INSTRUCTIONS_AVAILABLE,
    PF_SSE4_2_INSTRUCTIONS_AVAILABLE,
    PPC_FEATURE2_MMA,
    PPC_FEATURE_HAS_VSX,
    S390X_HWCAP_VX,
    SimdKernelTier,
    SysctlEntry,
    WinProcessorFeatureMask,
    X86Microarchitecture,
    X86PsAbiLevel,
    appleSiliconPreset,
    classifyX86PsAbiLevel,
    decodeIntelHybridCoreKind,
    decodeIntelLeaf2Descriptor,
    decodeIntelLeaf4Cache,
    decodeIntelLeafBTopology,
    detectHypervisor,
    encodeAuxv64,
    extractBitRangeU32,
    extractClockMhzFromBrand,
    getCpuFeatures,
    getX86Microarchitecture,
    identifyX86Vendor,
    parseAarch64Auxv,
    parseAuxv64,
    parseDarwinAarch64Sysctl,
    parseLoongarchAuxv,
    parseMipsCpuinfo,
    parsePpcAuxv,
    parseRiscvIsaString,
    parseS390xAuxv,
    parseWindowsX86Features,
    parseX86ProcCpuinfo,
    profileAmdZen4,
    profileIntelHaswell,
    profileIntelSapphireRapids,
    profileIntelSkylakeSp,
    x86SatisfiesRequired,
} from "../../packages/cpu-features/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Live host detection + JSON serialization
    const host = getCpuFeatures();
    try std.testing.expect(host.arch != .unknown);
    const json_str = try host.toJson(allocator);
    defer allocator.free(json_str);
    try std.testing.expect(std.mem.indexOf(u8, json_str, "\"arch\":") != null);

    // 2. x86 CPUID profiles, psABI level, microarchitecture & ISA matrix
    const spr = profileIntelSapphireRapids();
    const hsw = profileIntelHaswell();
    const zen4 = profileAmdZen4();
    const skl = profileIntelSkylakeSp();
    try std.testing.expectEqual(CpuVendor.intel, identifyX86Vendor(spr.vendorSlice()));
    try std.testing.expectEqual(X86Microarchitecture.intel_spr, getX86Microarchitecture(spr.vendorSlice(), spr.family, spr.model));
    try std.testing.expectEqual(X86Microarchitecture.amd_zen4, getX86Microarchitecture(zen4.vendorSlice(), zen4.family, zen4.model));
    try std.testing.expectEqual(X86PsAbiLevel.v4_avx512, classifyX86PsAbiLevel(spr.features));
    try std.testing.expectEqual(X86PsAbiLevel.v3_avx2, classifyX86PsAbiLevel(hsw.features));
    try std.testing.expect(x86SatisfiesRequired(spr, hsw));
    try std.testing.expect(!x86SatisfiesRequired(hsw, skl));

    const spr_res = CpuFeaturesResult.fromX86Info(spr);
    try std.testing.expect(spr_res.hasFlag("avx512f") and spr_res.hasFlag("avx2"));
    const caps = IsaCapabilities.fromResult(spr_res);
    try std.testing.expectEqual(SimdKernelTier.simd512, caps.kernel_tier);
    try std.testing.expectEqual(@as(u16, 512), caps.simd_bits);
    try std.testing.expect(caps.has_aes and caps.has_bf16);

    // 3. Cache info & bit utils
    let ci = CacheInfo.empty();
    const l1d = decodeIntelLeaf2Descriptor(0x2C).?;
    try std.testing.expect(ci.push(l1d));
    const l2u = decodeIntelLeaf4Cache(0x00000043, 0x01C0003F, 511).?;
    try std.testing.expect(ci.push(l2u));
    try std.testing.expectEqual(CacheType.data, ci.get(0).?.cache_type);
    try std.testing.expectEqual(@as(u32, 0x5), extractBitRangeU32(0x00000050, 7, 4));
    let bs = FeatureBitset256.empty();
    bs.set(17);
    bs.set(130);
    try std.testing.expect(bs.get(17) and bs.get(130) and bs.count() == 2);

    // 4. Multi-arch auxv / ISA / /proc/cpuinfo / Darwin / Windows
    let aux_entries: [3]ElfAuxvEntry = std.mem.zeroes([3]ElfAuxvEntry);
    aux_entries[0] = ElfAuxvEntry{ a_type: AT_HWCAP, a_val: AARCH64_HWCAP_ASIMD | AARCH64_HWCAP_AES | AARCH64_HWCAP_CRC32 };
    aux_entries[1] = ElfAuxvEntry{ a_type: AT_HWCAP2, a_val: AARCH64_HWCAP2_SVE2 };
    aux_entries[2] = ElfAuxvEntry{ a_type: AT_PAGESZ, a_val: 4096 };
    const aux_raw = try encodeAuxv64(allocator, &aux_entries, true);
    defer allocator.free(aux_raw);
    const hw = parseAuxv64(aux_raw, true);
    try std.testing.expectEqual(@as(u64, 4096), hw.page_size);
    const arm64_f = parseAarch64Auxv(hw.hwcaps, hw.hwcaps2);
    try std.testing.expect(arm64_f.asimd and arm64_f.aes and arm64_f.crc32 and arm64_f.sve2);

    const rv = parseRiscvIsaString("rv64imafdc_zba_zbb_v");
    try std.testing.expect(rv.rv64i and rv.m and rv.c and rv.v and rv.zba and rv.zbb);
    try std.testing.expect(parsePpcAuxv(PPC_FEATURE_HAS_VSX, PPC_FEATURE2_MMA).mma);
    try std.testing.expect(parseMipsCpuinfo("ASEs implemented : msa dsp", MIPS_HWCAP_MSA).features.msa);
    try std.testing.expect(parseS390xAuxv(S390X_HWCAP_VX).vx);
    try std.testing.expect(parseLoongarchAuxv(LOONGARCH_HWCAP_LASX).lasx);

    const proc_sample = "processor\t: 0\nvendor_id\t: GenuineIntel\ncpu family\t: 6\nmodel\t\t: 143\nstepping\t: 8\nmodel name\t: Intel(R) Xeon(R) @ 3.60GHz\nflags\t\t: fpu tsc sse sse2 avx avx2 avx512f\n";
    const parsed_x86 = parseX86ProcCpuinfo(proc_sample);
    try std.testing.expectEqual(@as(i32, 143), parsed_x86.model);
    try std.testing.expect(parsed_x86.features.avx512f);
    try std.testing.expectEqual(@as(u32, 3600), extractClockMhzFromBrand(parsed_x86.brandSlice()).?);

    let sc: [2]SysctlEntry = std.mem.zeroes([2]SysctlEntry);
    sc[0] = SysctlEntry{ key: "hw.optional.arm.FEAT_AES", value: 1 };
    sc[1] = SysctlEntry{ key: "hw.optional.arm.FEAT_I8MM", value: 1 };
    const dar = parseDarwinAarch64Sysctl(&sc);
    try std.testing.expect(dar.aes and dar.i8mm);
    try std.testing.expect(appleSiliconPreset(AppleSiliconGen.m3).bf16);

    let wm = WinProcessorFeatureMask.empty();
    wm.set(PF_SSE4_2_INSTRUCTIONS_AVAILABLE);
    wm.set(PF_AVX2_INSTRUCTIONS_AVAILABLE);
    const wf = parseWindowsX86Features(wm);
    try std.testing.expect(wf.sse4_2 and wf.avx2);

    // 5. Hypervisor & Topology
    const kvm_leaf = CpuidLeaf{ eax: 0x40000001, ebx: 0x4B4D564B, ecx: 0x564B4D56, edx: 0x0000004D };
    try std.testing.expectEqual(HypervisorKind.kvm, detectHypervisor(kvm_leaf));
    try std.testing.expectEqual(CoreKind.performance, decodeIntelHybridCoreKind(CpuidLeaf{ eax: 0x40000000, ebx: 0, ecx: 0, edx: 0 }));
    const topo = decodeIntelLeafBTopology(CpuidLeaf{ eax: 1, ebx: 2, ecx: 0, edx: 0 }, CpuidLeaf{ eax: 4, ebx: 16, ecx: 0, edx: 0 }, 2, false);
    try std.testing.expectEqual(@as(u32, 32), topo.logical_cpus);
    try std.testing.expectEqual(@as(u32, 16), topo.physical_cores);
    try std.testing.expect(topo.hasSmt());

    std.debug.print("testPkgCpuFeatures: PASS\n", .{});
}
