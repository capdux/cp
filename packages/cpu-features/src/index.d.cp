// Type definitions for CP

export fn extractBitRangeU32(reg: u32, msb: u5, lsb: u5): u32;
export fn extractBitRangeU64(reg: u64, msb: u6, lsb: u6): u64;
export fn isBitSetU32(reg: u32, bit: u5): bool;
export fn isBitSetU64(reg: u64, bit: u6): bool;
export fn setBitU32(reg: u32, bit: u5): u32;
export fn clearBitU32(reg: u32, bit: u5): u32;
export fn setBitU64(reg: u64, bit: u6): u64;
export fn clearBitU64(reg: u64, bit: u6): u64;
export fn hasAllBitsU32(value: u32, mask: u32): bool;
export fn hasAllBitsU64(value: u64, mask: u64): bool;
export fn hasAnyBitU64(value: u64, mask: u64): bool;
export fn popcountU64(v: u64): u32;
export fn popcountU32(v: u32): u32;
export fn combineU32Pair(hi: u32, lo: u32): u64;
export class U32Pair {
    hi: u32,
    lo: u32,
}

export fn splitU64ToU32Pair(v: u64): U32Pair;
export class FeatureBitset256 {
    words: [4]u64,
    fn empty(): FeatureBitset256;
    fn set(_: auto, idx: u8);
    fn clear(_: auto, idx: u8);
    fn get(idx: u8): bool;
    fn count(): u32;
    fn isEmpty(): bool;
    fn unionWith(other: FeatureBitset256): FeatureBitset256;
    fn intersectWith(other: FeatureBitset256): FeatureBitset256;
    fn isSubsetOf(other: FeatureBitset256): bool;
    fn eql(other: FeatureBitset256): bool;
}

export fn maskLowBitsU32(v: u32, max_bit: u5): u32;
export fn maskLowBitsU64(v: u64, max_bit: u6): u64;
export fn readU32Endian(bytes: &[]u8, offset: usize, little_endian: bool): u32?;
export fn readU64Endian(bytes: &[]u8, offset: usize, little_endian: bool): u64?;
export class CpuStringView {
    data: &[]u8,
    fn empty(): CpuStringView;
    fn fromSlice(s: &[]u8): CpuStringView;
    fn len(): usize;
    fn isEmpty(): bool;
    fn front(): u8?;
    fn back(): u8?;
    fn popFront(count: usize): CpuStringView;
    fn popBack(count: usize): CpuStringView;
    fn keepFront(count: usize): CpuStringView;
    fn trimWhitespace(): CpuStringView;
    fn isEqual(other: &[]u8): bool;
    fn hasPrefix(prefix: &[]u8): bool;
    fn hasSuffix(suffix: &[]u8): bool;
    fn indexOfChar(c: u8): usize?;
    fn indexOf(sub: &[]u8): usize?;
    fn hasWord(word: &[]u8, separator: u8): bool;
    fn parsePositiveNumber(): i64?;
}

export fn parseDecDigits(s: &[]u8): i64?;
export fn parseHexDigits(s: &[]u8): i64?;
export class KeyValuePair {
    key: CpuStringView,
    value: CpuStringView,
}

export fn parseAttributeKeyValue(line: &[]u8): KeyValuePair?;
export fn copyViewToBuf(src: CpuStringView, dst: []u8): usize;
export class StackLineReader {
    content: &[]u8,
    pos: usize,
    line_number: usize,
    fn init(content: &[]u8): StackLineReader;
    fn nextLine(_: auto): CpuStringView?;
    fn reset(_: auto);
    fn isEof(): bool;
}

export enum CacheType {
    null_cache,
    data,
    instruction,
    unified,
    tlb,
    dtlb,
    stlb,
    prefetch
}

export class CacheLevelInfo {
    level: i32,
    cache_type: CacheType,
    cache_size: i32,
    ways: i32,
    line_size: i32,
    tlb_entries: i32,
    partitioning: i32,
    fn empty(): CacheLevelInfo;
    fn dataCache(level: i32, size_bytes: i32, ways: i32, line_size: i32): CacheLevelInfo;
    fn instructionCache(level: i32, size_bytes: i32, ways: i32, line_size: i32): CacheLevelInfo;
    fn unifiedCache(level: i32, size_bytes: i32, ways: i32, line_size: i32): CacheLevelInfo;
    fn tlbCache(kind: CacheType, level: i32, entries: i32, ways: i32): CacheLevelInfo;
    fn isValid(): bool;
    fn numSets(): i32;
    fn cacheTypeName(): &[]u8;
}

export class CacheInfo {
    size: usize,
    levels: [CPU_FEATURES_MAX_CACHE_LEVEL]CacheLevelInfo,
    fn empty(): CacheInfo;
    fn push(_: auto, info: CacheLevelInfo): bool;
    fn get(idx: usize): CacheLevelInfo?;
    fn findByLevelAndType(level: i32, kind: CacheType): CacheLevelInfo?;
    fn totalDataCacheBytes(): i64;
    fn maxLineSize(): i32;
}

export fn decodeIntelLeaf4Cache(eax: u32, ebx: u32, ecx: u32): CacheLevelInfo?;
export fn decodeIntelLeaf2Descriptor(byte: u8): CacheLevelInfo?;
export fn formatCacheInfo(allocator: std.mem.Allocator, info: CacheInfo): ![]u8;
export class ElfAuxvEntry {
    a_type: u64,
    a_val: u64,
}

export class HardwareCapabilities {
    hwcaps: u64,
    hwcaps2: u64,
    page_size: u64,
    dcache_bsize: u64,
    icache_bsize: u64,
    ucache_bsize: u64,
    clktck: u64,
    fn empty(): HardwareCapabilities;
    fn hasHwcap(mask: u64): bool;
    fn hasHwcap2(mask: u64): bool;
    fn merge(_: auto, other: HardwareCapabilities);
}

export fn parseAuxv64(raw: &[]u8, little_endian: bool): HardwareCapabilities;
export fn parseAuxv32(raw: &[]u8, little_endian: bool): HardwareCapabilities;
export fn applyAuxvEntry(caps: &mut HardwareCapabilities, a_type: u64, a_val: u64);
export fn encodeAuxv64(allocator: std.mem.Allocator, entries: &[]ElfAuxvEntry, little_endian: bool): ![]u8;
export fn auxvTypeName(a_type: u64): &[]u8;
export class CpuidLeaf {
    eax: u32,
    ebx: u32,
    ecx: u32,
    edx: u32,
    fn zero(): CpuidLeaf;
}

export enum X86Microarchitecture {
    unknown,
    zhaoxin_zhangjiang,
    zhaoxin_wudaokou,
    zhaoxin_lujiazui,
    zhaoxin_yongfeng,
    intel_80486,
    intel_p5,
    intel_lakemont,
    intel_core,
    intel_pnr,
    intel_nhm,
    intel_atom_bnl,
    intel_wsm,
    intel_snb,
    intel_ivb,
    intel_atom_smt,
    intel_hsw,
    intel_bdw,
    intel_skl,
    intel_cfl,
    intel_whl,
    intel_cml,
    intel_kbl,
    intel_cnl,
    intel_icl,
    intel_tgl,
    intel_spr,
    intel_adl,
    intel_rpl,
    intel_mtl,
    intel_gnr,
    intel_atom_gmt,
    intel_atom_gmt_plus,
    intel_atom_tmt,
    intel_knl,
    intel_knm,
    amd_hammer,
    amd_k10,
    amd_k11,
    amd_k12,
    amd_bobcat,
    amd_piledriver,
    amd_streamroller,
    amd_excavator,
    amd_bulldozer,
    amd_jaguar,
    amd_puma,
    amd_zen,
    amd_zen_plus,
    amd_zen2,
    amd_zen3,
    amd_zen4,
    amd_zen5
}

export class X86Features {
    fpu: bool,
    tsc: bool,
    cx8: bool,
    clfsh: bool,
    mmx: bool,
    aes: bool,
    erms: bool,
    f16c: bool,
    fma4: bool,
    fma3: bool,
    vaes: bool,
    vpclmulqdq: bool,
    bmi1: bool,
    hle: bool,
    bmi2: bool,
    rtm: bool,
    rdseed: bool,
    clflushopt: bool,
    clwb: bool,
    sse: bool,
    sse2: bool,
    sse3: bool,
    ssse3: bool,
    sse4_1: bool,
    sse4_2: bool,
    sse4a: bool,
    avx: bool,
    avx_vnni: bool,
    avx2: bool,
    avx512f: bool,
    avx512cd: bool,
    avx512er: bool,
    avx512pf: bool,
    avx512bw: bool,
    avx512dq: bool,
    avx512vl: bool,
    avx512ifma: bool,
    avx512vbmi: bool,
    avx512vbmi2: bool,
    avx512vnni: bool,
    avx512bitalg: bool,
    avx512vpopcntdq: bool,
    avx512_4vnniw: bool,
    avx512_4vbmi2: bool,
    avx512_second_fma: bool,
    avx512_4fmaps: bool,
    avx512_bf16: bool,
    avx512_vp2intersect: bool,
    avx512_fp16: bool,
    amx_bf16: bool,
    amx_tile: bool,
    amx_int8: bool,
    amx_fp16: bool,
    pclmulqdq: bool,
    smx: bool,
    sgx: bool,
    cx16: bool,
    sha: bool,
    popcnt: bool,
    movbe: bool,
    rdrnd: bool,
    dca: bool,
    ss: bool,
    adx: bool,
    lzcnt: bool,
    gfni: bool,
    movdiri: bool,
    movdir64b: bool,
    fs_rep_mov: bool,
    fz_rep_movsb: bool,
    fs_rep_stosb: bool,
    fs_rep_cmpsb_scasb: bool,
    lam: bool,
    uai: bool,
    fn empty(): X86Features;
    fn hasByName(name: &[]u8): bool;
    fn enabledCount(): usize;
    fn collectFlagNames(allocator: std.mem.Allocator): ![]&[]u8;
}

export class X86Info {
    features: X86Features,
    family: i32,
    model: i32,
    stepping: i32,
    vendor: [13]u8,
    brand_string: [49]u8,
    fn empty(): X86Info;
    fn vendorSlice(): &[]u8;
    fn brandSlice(): &[]u8;
}

export fn bitSet(reg: u32, bit: u5): bool;
export fn decodeCpuidVendor(leaf0: CpuidLeaf): [13]u8;
export fn parseX86FromCpuid(leaf0: CpuidLeaf, leaf1: CpuidLeaf, leaf7_0: CpuidLeaf, leaf7_1: CpuidLeaf, leaf_ext1: CpuidLeaf, xcr0: u32): X86Info;
export fn getX86Microarchitecture(vendor: &[]u8, family: i32, model: i32): X86Microarchitecture;
export fn x86MicroarchName(uarch: X86Microarchitecture): &[]u8;
import { X86Features, X86Info, X86Microarchitecture, getX86Microarchitecture } from "./x86_features.cp";
export enum X86PsAbiLevel {
    v0_legacy,
    v1_baseline,
    v2_sse4_2,
    v3_avx2,
    v4_avx512
}

export enum CpuVendor {
    unknown,
    intel,
    amd,
    hygon,
    zhaoxin,
    centaur,
    cyrix,
    transmeta,
    nsc,
    vortex86,
    apple,
    arm,
    qualcomm,
    ampere,
    ibm,
    loongson
}

export fn identifyX86Vendor(vendor: &[]u8): CpuVendor;
export fn vendorDisplayName(v: CpuVendor): &[]u8;
export fn classifyX86PsAbiLevel(f: X86Features): X86PsAbiLevel;
export fn psAbiLevelName(level: X86PsAbiLevel): &[]u8;
export class MicroarchMeta {
    uarch: X86Microarchitecture,
    codename: &[]u8,
    vendor: CpuVendor,
    release_year: u16,
    default_line_size: u16,
    supports_avx2: bool,
    supports_avx512: bool,
}

export fn getMicroarchMeta(uarch: X86Microarchitecture): MicroarchMeta;
export fn resolveX86Meta(info: X86Info): MicroarchMeta;
export fn normalizeBrandString(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn extractClockMhzFromBrand(brand: &[]u8): u32?;
export class Aarch64Features {
    fp: bool,
    asimd: bool,
    evtstrm: bool,
    aes: bool,
    pmull: bool,
    sha1: bool,
    sha2: bool,
    crc32: bool,
    atomics: bool,
    fphp: bool,
    asimdhp: bool,
    cpuid: bool,
    asimdrdm: bool,
    jscvt: bool,
    fcma: bool,
    lrcpc: bool,
    dcpop: bool,
    sha3: bool,
    sm3: bool,
    sm4: bool,
    asimddp: bool,
    sha512: bool,
    sve: bool,
    asimdfhm: bool,
    dit: bool,
    uscat: bool,
    ilrcpc: bool,
    flagm: bool,
    ssbs: bool,
    sb: bool,
    paca: bool,
    pacg: bool,
    dcpodp: bool,
    sve2: bool,
    sveaes: bool,
    svepmull: bool,
    svebitperm: bool,
    svesha3: bool,
    svesm4: bool,
    flagm2: bool,
    frint: bool,
    svei8mm: bool,
    svef32mm: bool,
    svef64mm: bool,
    svebf16: bool,
    i8mm: bool,
    bf16: bool,
    dgh: bool,
    rng: bool,
    bti: bool,
    mte: bool,
    fn empty(): Aarch64Features;
    fn hasByName(name: &[]u8): bool;
    fn collectFlagNames(allocator: std.mem.Allocator): ![]&[]u8;
}

export class Aarch64Info {
    features: Aarch64Features,
    implementer: i32,
    variant: i32,
    part: i32,
    revision: i32,
    fn empty(): Aarch64Info;
    fn implementerName(): &[]u8;
}

export fn parseAarch64Auxv(hwcap: u64, hwcap2: u64): Aarch64Features;
export class ArmFeatures {
    swp: bool,
    half: bool,
    thumb: bool,
    fastmult: bool,
    vfp: bool,
    edsp: bool,
    thumbee: bool,
    neon: bool,
    vfpv3: bool,
    tls: bool,
    vfpv4: bool,
    idiva: bool,
    idivt: bool,
    vfpd32: bool,
    lpae: bool,
    evtstrm: bool,
    aes: bool,
    pmull: bool,
    sha1: bool,
    sha2: bool,
    crc32: bool,
    fn empty(): ArmFeatures;
    fn hasByName(name: &[]u8): bool;
    fn collectFlagNames(allocator: std.mem.Allocator): ![]&[]u8;
}

export class ArmInfo {
    features: ArmFeatures,
    implementer: i32,
    architecture: i32,
    variant: i32,
    part: i32,
    revision: i32,
    fn empty(): ArmInfo;
    fn cpuId(): u32;
}

export fn parseArmAuxv(hwcap: u64, hwcap2: u64): ArmFeatures;
export class PpcFeatures {
    ppc32: bool,
    ppc64: bool,
    altivec: bool,
    fpu: bool,
    mmu: bool,
    spe: bool,
    power4: bool,
    power5: bool,
    power5_plus: bool,
    cell: bool,
    booke: bool,
    smt: bool,
    arch_2_05: bool,
    dfp: bool,
    arch_2_06: bool,
    vsx: bool,
    true_le: bool,
    arch_2_07: bool,
    htm: bool,
    dscr: bool,
    ebb: bool,
    isel: bool,
    tar: bool,
    vcryp: bool,
    arch_3_00: bool,
    ieee128: bool,
    darn: bool,
    scv: bool,
    arch_3_1: bool,
    mma: bool,
    fn empty(): PpcFeatures;
    fn hasByName(name: &[]u8): bool;
    fn collectFlagNames(allocator: std.mem.Allocator): ![]&[]u8;
}

export class PpcPlatformStrings {
    platform: [64]u8,
    model: [64]u8,
    machine: [64]u8,
    cpu: [64]u8,
    fn empty(): PpcPlatformStrings;
}

export class PpcInfo {
    features: PpcFeatures,
    strings: PpcPlatformStrings,
    fn empty(): PpcInfo;
}

export fn parsePpcAuxv(hwcap: u64, hwcap2: u64): PpcFeatures;
export class MipsFeatures {
    msa: bool,
    eva: bool,
    r6: bool,
    mips16: bool,
    mdmx: bool,
    mips3d: bool,
    smart: bool,
    dsp: bool,
    dsp2: bool,
    crc32: bool,
    fn empty(): MipsFeatures;
    fn hasByName(name: &[]u8): bool;
    fn collectFlagNames(allocator: std.mem.Allocator): ![]&[]u8;
}

export class MipsInfo {
    features: MipsFeatures,
    fn empty(): MipsInfo;
}

export fn parseMipsCpuinfo(ase_line: &[]u8, hwcap: u64): MipsInfo;
export class RiscvFeatures {
    rv32i: bool,
    rv64i: bool,
    m: bool,
    a: bool,
    f: bool,
    d: bool,
    q: bool,
    c: bool,
    v: bool,
    zicsr: bool,
    zifencei: bool,
    zicbom: bool,
    zicboz: bool,
    zba: bool,
    zbb: bool,
    zbc: bool,
    zbs: bool,
    zfh: bool,
    zfhmin: bool,
    zknh: bool,
    zkn: bool,
    zks: bool,
    zkt: bool,
    fn empty(): RiscvFeatures;
    fn hasByName(name: &[]u8): bool;
    fn collectFlagNames(allocator: std.mem.Allocator): ![]&[]u8;
}

export class RiscvInfo {
    features: RiscvFeatures,
    uarch: [64]u8,
    vendor: [64]u8,
    fn empty(): RiscvInfo;
}

export fn parseRiscvIsaString(isa: &[]u8): RiscvFeatures;
export class S390xFeatures {
    esan3: bool,
    zarch: bool,
    stfle: bool,
    msa: bool,
    ldisp: bool,
    eimm: bool,
    dfp: bool,
    edat: bool,
    etf3eh: bool,
    highgprs: bool,
    te: bool,
    vx: bool,
    vxd: bool,
    vxe: bool,
    gs: bool,
    vxe2: bool,
    vxp: bool,
    sort: bool,
    dflt: bool,
    vxp2: bool,
    nnpa: bool,
    pcimio: bool,
    sie: bool,
    fn empty(): S390xFeatures;
    fn hasByName(name: &[]u8): bool;
}

export class S390xInfo {
    features: S390xFeatures,
    num_processors: i32,
    fn empty(): S390xInfo;
}

export fn parseS390xAuxv(hwcap: u64): S390xFeatures;
export class LoongarchFeatures {
    cpucfg: bool,
    lam: bool,
    ual: bool,
    fpu: bool,
    lsx: bool,
    lasx: bool,
    crc32: bool,
    complex: bool,
    crypto: bool,
    lvz: bool,
    lbt_x86: bool,
    lbt_arm: bool,
    lbt_mips: bool,
    ptw: bool,
    fn empty(): LoongarchFeatures;
    fn hasByName(name: &[]u8): bool;
}

export fn parseLoongarchAuxv(hwcap: u64): LoongarchFeatures;
import { CpuStringView, StackLineReader, copyViewToBuf, parseAttributeKeyValue } from "./string_view.cp";
import { X86Info } from "./x86_features.cp";
import { Aarch64Info } from "./aarch64_features.cp";
import { ArmInfo } from "./arm_features.cp";
import { RiscvInfo, parseRiscvIsaString } from "./riscv_features.cp";
import { S390xInfo } from "./s390x_features.cp";
export fn parseX86ProcCpuinfo(content: &[]u8): X86Info;
export fn applyX86CpuinfoFlags(info: &mut X86Info, flags: CpuStringView);
export fn parseAarch64ProcCpuinfo(content: &[]u8): Aarch64Info;
export fn parseArmProcCpuinfo(content: &[]u8): ArmInfo;
export fn parseRiscvProcCpuinfo(content: &[]u8): RiscvInfo;
export fn parseS390xProcCpuinfo(content: &[]u8): S390xInfo;
import { Aarch64Features } from "./aarch64_features.cp";
import { X86Features } from "./x86_features.cp";
export class SysctlEntry {
    key: &[]u8,
    value: i64,
}

export fn parseDarwinAarch64Sysctl(entries: &[]SysctlEntry): Aarch64Features;
export fn parseDarwinX86Sysctl(entries: &[]SysctlEntry): X86Features;
export enum AppleSiliconGen {
    m1,
    m2,
    m3,
    m4
}

export fn appleSiliconPreset(gen: AppleSiliconGen): Aarch64Features;
import { Aarch64Features } from "./aarch64_features.cp";
import { X86Features } from "./x86_features.cp";
export class WinProcessorFeatureMask {
    bits: u64,
    fn empty(): WinProcessorFeatureMask;
    fn set(_: auto, pf_id: u32);
    fn isPresent(pf_id: u32): bool;
}

export fn parseWindowsAarch64Features(mask: WinProcessorFeatureMask): Aarch64Features;
export fn parseWindowsX86Features(mask: WinProcessorFeatureMask): X86Features;
export fn winPfName(pf_id: u32): &[]u8;
import { X86Features, X86Info, getX86Microarchitecture, x86MicroarchName } from "./x86_features.cp";
import { Aarch64Features, Aarch64Info } from "./aarch64_features.cp";
import { ArmFeatures, ArmInfo } from "./arm_features.cp";
import { PpcFeatures, PpcInfo } from "./ppc_features.cp";
import { MipsFeatures, MipsInfo } from "./mips_features.cp";
import { RiscvFeatures, RiscvInfo } from "./riscv_features.cp";
import { S390xFeatures, S390xInfo } from "./s390x_features.cp";
import { LoongarchFeatures } from "./loongarch_features.cp";
import { X86PsAbiLevel, classifyX86PsAbiLevel, psAbiLevelName } from "./x86_uarch_db.cp";
export enum CpuArch {
    x86,
    aarch64,
    arm,
    ppc,
    mips,
    riscv,
    s390x,
    loongarch,
    unknown
}

export class CpuFeaturesResult {
    arch: CpuArch,
    brand: &[]u8,
    vendor: &[]u8,
    family: i32,
    model: i32,
    stepping: i32,
    uarch: &[]u8,
    psabi_level: &[]u8,
    x86: X86Features,
    aarch64: Aarch64Features,
    arm: ArmFeatures,
    ppc: PpcFeatures,
    mips: MipsFeatures,
    riscv: RiscvFeatures,
    s390x: S390xFeatures,
    loongarch: LoongarchFeatures,
    fn empty(arch: CpuArch): CpuFeaturesResult;
    fn hasFlag(flag: &[]u8): bool;
    fn flagNames(allocator: std.mem.Allocator): ![]&[]u8;
    fn fromX86Info(info: X86Info): CpuFeaturesResult;
    fn fromAarch64Info(info: Aarch64Info): CpuFeaturesResult;
    fn fromArmInfo(info: ArmInfo): CpuFeaturesResult;
    fn fromRiscvInfo(info: RiscvInfo): CpuFeaturesResult;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn getCpuFeatures(): CpuFeaturesResult;
import { CpuidLeaf, X86Info, parseX86FromCpuid } from "./x86_features.cp";
export enum HypervisorKind {
    none,
    kvm,
    vmware,
    hyperv,
    xen,
    qemu_tcg,
    bhyve,
    apple_rosetta,
    unknown_hv
}

export fn detectHypervisor(leaf_hv: CpuidLeaf): HypervisorKind;
export fn hypervisorName(hv: HypervisorKind): &[]u8;
export fn decodeBrandStringLeaves(l2: CpuidLeaf, l3: CpuidLeaf, l4: CpuidLeaf): [49]u8;
export fn writeLeafBytes(dst: []u8, leaf: CpuidLeaf);
export fn makeVendorLeaf0(max_leaf: u32, vendor: &[]u8): CpuidLeaf;
export fn profileIntelSkylakeSp(): X86Info;
export fn profileIntelSapphireRapids(): X86Info;
export fn profileAmdZen4(): X86Info;
export fn profileIntelHaswell(): X86Info;
export fn x86SatisfiesRequired(host: X86Info, req: X86Info): bool;
import { CpuArch, CpuFeaturesResult } from "./detect.cp";
export enum SimdKernelTier {
    scalar,
    simd128,
    simd256,
    simd512,
    scalable_vector
}

export class IsaCapabilities {
    arch: CpuArch,
    simd_bits: u16,
    kernel_tier: SimdKernelTier,
    has_aes: bool,
    has_sha256: bool,
    has_crc32: bool,
    has_fma: bool,
    has_fp16: bool,
    has_bf16: bool,
    has_int8_dotprod: bool,
    has_atomics_fast: bool,
    fn fromResult(res: CpuFeaturesResult): IsaCapabilities;
    fn simdLanesF32(): usize;
    fn simdLanesU8(): usize;
    fn tierName(): &[]u8;
}

export fn fromX86(res: CpuFeaturesResult): IsaCapabilities;
export fn fromAarch64(res: CpuFeaturesResult): IsaCapabilities;
export fn fromArm(res: CpuFeaturesResult): IsaCapabilities;
export fn fromPpc(res: CpuFeaturesResult): IsaCapabilities;
export fn fromRiscv(res: CpuFeaturesResult): IsaCapabilities;
export fn fromS390x(res: CpuFeaturesResult): IsaCapabilities;
export fn fromLoongarch(res: CpuFeaturesResult): IsaCapabilities;
export fn fromMips(res: CpuFeaturesResult): IsaCapabilities;
import { CpuidLeaf } from "./x86_features.cp";
export enum CoreKind {
    standard,
    performance,
    efficiency
}

export class TopologyInfo {
    logical_cpus: u32,
    physical_cores: u32,
    sockets: u32,
    threads_per_core: u32,
    core_kind: CoreKind,
    is_hybrid: bool,
    fn singleCore(): TopologyInfo;
    fn hasSmt(): bool;
    fn coresPerSocket(): u32;
}

export fn decodeIntelHybridCoreKind(leaf_1a: CpuidLeaf): CoreKind;
export fn decodeIntelLeafBTopology(subleaf0: CpuidLeaf, subleaf1: CpuidLeaf, sockets: u32, is_hybrid: bool): TopologyInfo;
export fn decodeAmdLeaf1ETopology(leaf_1e: CpuidLeaf, total_logical: u32, sockets: u32): TopologyInfo;
export fn coreKindName(kind: CoreKind): &[]u8;
import { CpuArch, CpuFeaturesResult } from "./detect.cp";
export class FeatureDescriptor {
    name: &[]u8,
    arch: CpuArch,
    category: &[]u8,
    summary: &[]u8,
    simd_width_bits: u16,
}

export fn lookupX86FeatureMeta(name: &[]u8): FeatureDescriptor?;
export fn lookupAarch64FeatureMeta(name: &[]u8): FeatureDescriptor?;
export fn lookupRiscvFeatureMeta(name: &[]u8): FeatureDescriptor?;
export fn formatFeatureReport(allocator: std.mem.Allocator, res: CpuFeaturesResult): ![]u8;
export fn filterFlagsByCategory(allocator: std.mem.Allocator, res: CpuFeaturesResult, category: &[]u8): ![]&[]u8;
export fn hasAllFlags(res: CpuFeaturesResult, required_flags: &[]&[]u8): bool;
export fn hasAnyFlag(res: CpuFeaturesResult, candidate_flags: &[]&[]u8): bool;
export fn countMatchingFlags(res: CpuFeaturesResult, list: &[]&[]u8): usize;
export fn recommendedSimdAlignmentBytes(res: CpuFeaturesResult): usize;
export fn supportsHardwareAesGcm(res: CpuFeaturesResult): bool;
export fn supportsHardwareSha256(res: CpuFeaturesResult): bool;
export fn supportsHardwareCrc32(res: CpuFeaturesResult): bool;
export fn supportsAiMatrixAccel(res: CpuFeaturesResult): bool;
