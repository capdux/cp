// cpu-features::cpuid_profiles — CPUID brand/hypervisor decoders and canonical CPU profiles
const std = @import("std");
import { CpuidLeaf, X86Info, parseX86FromCpuid } from "./x86_features.cp";

/// Detected hypervisor signature from CPUID leaf `0x40000000`.
pub enum HypervisorKind {
    none,
    kvm,
    vmware,
    hyperv,
    xen,
    qemu_tcg,
    bhyve,
    apple_rosetta,
    unknown_hv,
}

/// Decode CPUID hypervisor leaf `0x40000000` signature (ebx, ecx, edx).
pub fn detectHypervisor(leaf_hv: CpuidLeaf): HypervisorKind {
    if (leaf_hv.eax == 0 and leaf_hv.ebx == 0 and leaf_hv.ecx == 0 and leaf_hv.edx == 0) {
        return .none;
    }
    let sig: [12]u8 = std.mem.zeroes([12]u8);
    std.mem.writeInt(u32, sig[0..4], leaf_hv.ebx, .little);
    std.mem.writeInt(u32, sig[4..8], leaf_hv.ecx, .little);
    std.mem.writeInt(u32, sig[8..12], leaf_hv.edx, .little);
    if (std.mem.eql(u8, &sig, "KVMKVMKVM\x00\x00\x00")) return .kvm;
    if (std.mem.eql(u8, &sig, "VMwareVMware")) return .vmware;
    if (std.mem.eql(u8, &sig, "Microsoft Hv")) return .hyperv;
    if (std.mem.eql(u8, &sig, "XenVMMXenVMM")) return .xen;
    if (std.mem.eql(u8, &sig, "TCGTCGTCGTCG")) return .qemu_tcg;
    if (std.mem.eql(u8, &sig, "bhyve bhyve ")) return .bhyve;
    return .unknown_hv;
}

/// Return human-readable hypervisor name.
pub fn hypervisorName(hv: HypervisorKind): []const u8 {
    return switch (hv) {
        .none => "bare-metal",
        .kvm => "KVM",
        .vmware => "VMware",
        .hyperv => "Hyper-V",
        .xen => "Xen",
        .qemu_tcg => "QEMU TCG",
        .bhyve => "bhyve",
        .apple_rosetta => "Rosetta 2",
        .unknown_hv => "unknown-hypervisor",
    };
}

/// Decode the 48-byte x86 processor brand string from extended CPUID leaves `0x80000002..0x80000004`.
pub fn decodeBrandStringLeaves(l2: CpuidLeaf, l3: CpuidLeaf, l4: CpuidLeaf): [49]u8 {
    let out: [49]u8 = std.mem.zeroes([49]u8);
    writeLeafBytes(out[0..16], l2);
    writeLeafBytes(out[16..32], l3);
    writeLeafBytes(out[32..48], l4);
    out[48] = 0;
    return out;
}

fn writeLeafBytes(dst: []u8, leaf: CpuidLeaf) {
    std.mem.writeInt(u32, dst[0..4][0..4], leaf.eax, .little);
    std.mem.writeInt(u32, dst[4..8][0..4], leaf.ebx, .little);
    std.mem.writeInt(u32, dst[8..12][0..4], leaf.ecx, .little);
    std.mem.writeInt(u32, dst[12..16][0..4], leaf.edx, .little);
}

/// Encode a 12-byte vendor string into a CPUID leaf 0 tuple.
pub fn makeVendorLeaf0(max_leaf: u32, vendor: []const u8): CpuidLeaf {
    let buf: [12]u8 = std.mem.zeroes([12]u8);
    let n = if (vendor.len < 12) vendor.len else 12;
    if (n > 0) @memcpy(buf[0..n], vendor[0..n]);
    return CpuidLeaf{
        eax: max_leaf,
        ebx: std.mem.readInt(u32, buf[0..4], .little),
        edx: std.mem.readInt(u32, buf[4..8], .little),
        ecx: std.mem.readInt(u32, buf[8..12], .little),
    };
}

/// Canonical Intel Skylake-SP CPUID profile (AVX2 + AVX-512F/CD/BW/DQ/VL).
pub fn profileIntelSkylakeSp(): X86Info {
    let l0 = makeVendorLeaf0(22, "GenuineIntel");
    let l1 = CpuidLeaf{
        eax: 0x00050654,
        ebx: 0x00100800,
        ecx: 0x7FFAF3BF,
        edx: 0xBFEBFBFF,
    };
    let l7_0 = CpuidLeaf{
        eax: 0,
        ebx: 0xD09F2FFB,
        ecx: 0x00000018,
        edx: 0x00000000,
    };
    let l7_1 = CpuidLeaf.zero();
    let ext1 = CpuidLeaf{
        eax: 0,
        ebx: 0,
        ecx: 0x00000121,
        edx: 0x2C100800,
    };
    return parseX86FromCpuid(l0, l1, l7_0, l7_1, ext1, 0xE7);
}

/// Canonical Intel Sapphire Rapids CPUID profile (AVX-512 + BF16 + FP16 + VNNI + VAES).
pub fn profileIntelSapphireRapids(): X86Info {
    let l0 = makeVendorLeaf0(32, "GenuineIntel");
    let l1 = CpuidLeaf{
        eax: 0x000806F8,
        ebx: 0x00100800,
        ecx: 0x7FFAF3BF,
        edx: 0xBFEBFBFF,
    };
    let l7_0 = CpuidLeaf{
        eax: 1,
        ebx: 0xF3BFA7EB,
        ecx: 0x18405F4E,
        edx: 0x00800010,
    };
    let l7_1 = CpuidLeaf{
        eax: 0x00000030,
        ebx: 0,
        ecx: 0,
        edx: 0,
    };
    let ext1 = CpuidLeaf{
        eax: 0,
        ebx: 0,
        ecx: 0x00000121,
        edx: 0x2C100800,
    };
    return parseX86FromCpuid(l0, l1, l7_0, l7_1, ext1, 0xE7);
}

/// Canonical AMD Zen 4 (Genoa / Raphael) CPUID profile (AVX2 + AVX-512 + SHA + VAES).
pub fn profileAmdZen4(): X86Info {
    let l0 = makeVendorLeaf0(16, "AuthenticAMD");
    let l1 = CpuidLeaf{
        eax: 0x00A60F12,
        ebx: 0x00100800,
        ecx: 0x76D8320B,
        edx: 0x178BFBFF,
    };
    let l7_0 = CpuidLeaf{
        eax: 1,
        ebx: 0xF1BF07A9,
        ecx: 0x00405F46,
        edx: 0x00000010,
    };
    let l7_1 = CpuidLeaf{
        eax: 0x00000020,
        ebx: 0,
        ecx: 0,
        edx: 0,
    };
    let ext1 = CpuidLeaf{
        eax: 0x00A60F12,
        ebx: 0,
        ecx: 0x00000061,
        edx: 0x2FD3FBFF,
    };
    return parseX86FromCpuid(l0, l1, l7_0, l7_1, ext1, 0xE7);
}

/// Canonical Intel Haswell CPUID profile (AVX2 + FMA3 + BMI1/2, no AVX-512).
pub fn profileIntelHaswell(): X86Info {
    let l0 = makeVendorLeaf0(13, "GenuineIntel");
    let l1 = CpuidLeaf{
        eax: 0x000306C3,
        ebx: 0x00100800,
        ecx: 0x7FFAFBBF,
        edx: 0xBFEBFBFF,
    };
    let l7_0 = CpuidLeaf{
        eax: 0,
        ebx: 0x000027AB,
        ecx: 0,
        edx: 0,
    };
    let l7_1 = CpuidLeaf.zero();
    let ext1 = CpuidLeaf{
        eax: 0,
        ebx: 0,
        ecx: 0x00000021,
        edx: 0x2C100800,
    };
    return parseX86FromCpuid(l0, l1, l7_0, l7_1, ext1, 0x07);
}

/// Compare two `X86Info` profiles and check whether `host` is a superset of `required`.
pub fn x86SatisfiesRequired(host: X86Info, req: X86Info): bool {
    let h = host.features;
    let r = req.features;
    if (r.sse and !h.sse) return false;
    if (r.sse2 and !h.sse2) return false;
    if (r.sse3 and !h.sse3) return false;
    if (r.ssse3 and !h.ssse3) return false;
    if (r.sse4_1 and !h.sse4_1) return false;
    if (r.sse4_2 and !h.sse4_2) return false;
    if (r.avx and !h.avx) return false;
    if (r.avx2 and !h.avx2) return false;
    if (r.fma3 and !h.fma3) return false;
    if (r.bmi1 and !h.bmi1) return false;
    if (r.bmi2 and !h.bmi2) return false;
    if (r.aes and !h.aes) return false;
    if (r.sha and !h.sha) return false;
    if (r.popcnt and !h.popcnt) return false;
    if (r.avx512f and !h.avx512f) return false;
    if (r.avx512bw and !h.avx512bw) return false;
    if (r.avx512dq and !h.avx512dq) return false;
    if (r.avx512vl and !h.avx512vl) return false;
    if (r.avx512vnni and !h.avx512vnni) return false;
    if (r.avx512_bf16 and !h.avx512_bf16) return false;
    return true;
}
