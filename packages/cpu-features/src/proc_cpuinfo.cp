// cpu-features::proc_cpuinfo — Multi-architecture /proc/cpuinfo parser
const std = @import("std");
import { CpuStringView, StackLineReader, copyViewToBuf, parseAttributeKeyValue } from "./string_view.cp";
import { X86Info } from "./x86_features.cp";
import { Aarch64Info } from "./aarch64_features.cp";
import { ArmInfo } from "./arm_features.cp";
import { RiscvInfo, parseRiscvIsaString } from "./riscv_features.cp";
import { S390xInfo } from "./s390x_features.cp";

/// Parse x86/x86_64 `/proc/cpuinfo` text into `X86Info`.
pub fn parseX86ProcCpuinfo(content: []const u8): X86Info {
    let info = X86Info.empty();
    let reader = StackLineReader.init(content);
    let saw_processor = false;

    while (line := reader.nextLine()) {
        if (line.isEmpty()) {
            if (saw_processor) break;
            continue;
        }
        let kv = parseAttributeKeyValue(line.data) orelse continue;
        if (kv.key.isEqual("processor")) {
            if (saw_processor) break;
            saw_processor = true;
        } else if (kv.key.isEqual("vendor_id")) {
            * = copyViewToBuf(kv.value, &info.vendor);
        } else if (kv.key.isEqual("model name")) {
            * = copyViewToBuf(kv.value, &info.brand_string);
        } else if (kv.key.isEqual("cpu family")) {
            if (n := kv.value.parsePositiveNumber()) info.family = @intCast(n);
        } else if (kv.key.isEqual("model")) {
            if (n := kv.value.parsePositiveNumber()) info.model = @intCast(n);
        } else if (kv.key.isEqual("stepping")) {
            if (n := kv.value.parsePositiveNumber()) info.stepping = @intCast(n);
        } else if (kv.key.isEqual("flags")) {
            applyX86CpuinfoFlags(&info, kv.value);
        }
    }
    return info;
}

fn applyX86CpuinfoFlags(info: *X86Info, flags: CpuStringView) {
    info.features.fpu = flags.hasWord("fpu", ' ');
    info.features.tsc = flags.hasWord("tsc", ' ');
    info.features.cx8 = flags.hasWord("cx8", ' ');
    info.features.clfsh = flags.hasWord("clflush", ' ');
    info.features.mmx = flags.hasWord("mmx", ' ');
    info.features.aes = flags.hasWord("aes", ' ');
    info.features.erms = flags.hasWord("erms", ' ');
    info.features.f16c = flags.hasWord("f16c", ' ');
    info.features.fma4 = flags.hasWord("fma4", ' ');
    info.features.fma3 = flags.hasWord("fma", ' ');
    info.features.vaes = flags.hasWord("vaes", ' ');
    info.features.vpclmulqdq = flags.hasWord("vpclmulqdq", ' ');
    info.features.bmi1 = flags.hasWord("bmi1", ' ');
    info.features.hle = flags.hasWord("hle", ' ');
    info.features.bmi2 = flags.hasWord("bmi2", ' ');
    info.features.rtm = flags.hasWord("rtm", ' ');
    info.features.rdseed = flags.hasWord("rdseed", ' ');
    info.features.clflushopt = flags.hasWord("clflushopt", ' ');
    info.features.clwb = flags.hasWord("clwb", ' ');
    info.features.sse = flags.hasWord("sse", ' ');
    info.features.sse2 = flags.hasWord("sse2", ' ');
    info.features.sse3 = flags.hasWord("pni", ' ') or flags.hasWord("sse3", ' ');
    info.features.ssse3 = flags.hasWord("ssse3", ' ');
    info.features.sse4_1 = flags.hasWord("sse4_1", ' ');
    info.features.sse4_2 = flags.hasWord("sse4_2", ' ');
    info.features.sse4a = flags.hasWord("sse4a", ' ');
    info.features.avx = flags.hasWord("avx", ' ');
    info.features.avx_vnni = flags.hasWord("avx_vnni", ' ');
    info.features.avx2 = flags.hasWord("avx2", ' ');
    info.features.avx512f = flags.hasWord("avx512f", ' ');
    info.features.avx512cd = flags.hasWord("avx512cd", ' ');
    info.features.avx512bw = flags.hasWord("avx512bw", ' ');
    info.features.avx512dq = flags.hasWord("avx512dq", ' ');
    info.features.avx512vl = flags.hasWord("avx512vl", ' ');
    info.features.avx512ifma = flags.hasWord("avx512ifma", ' ');
    info.features.avx512vbmi = flags.hasWord("avx512vbmi", ' ');
    info.features.avx512vbmi2 = flags.hasWord("avx512_vbmi2", ' ');
    info.features.avx512vnni = flags.hasWord("avx512_vnni", ' ');
    info.features.avx512bitalg = flags.hasWord("avx512_bitalg", ' ');
    info.features.avx512vpopcntdq = flags.hasWord("avx512_vpopcntdq", ' ');
    info.features.avx512_bf16 = flags.hasWord("avx512_bf16", ' ');
    info.features.avx512_fp16 = flags.hasWord("avx512_fp16", ' ');
    info.features.pclmulqdq = flags.hasWord("pclmulqdq", ' ');
    info.features.cx16 = flags.hasWord("cx16", ' ');
    info.features.sha = flags.hasWord("sha_ni", ' ');
    info.features.popcnt = flags.hasWord("popcnt", ' ');
    info.features.movbe = flags.hasWord("movbe", ' ');
    info.features.rdrnd = flags.hasWord("rdrand", ' ');
    info.features.adx = flags.hasWord("adx", ' ');
    info.features.lzcnt = flags.hasWord("abm", ' ') or flags.hasWord("lzcnt", ' ');
    info.features.gfni = flags.hasWord("gfni", ' ');
}

/// Parse Linux AArch64 `/proc/cpuinfo` text into `Aarch64Info`.
pub fn parseAarch64ProcCpuinfo(content: []const u8): Aarch64Info {
    let info = Aarch64Info.empty();
    let reader = StackLineReader.init(content);
    let saw_processor = false;

    while (line := reader.nextLine()) {
        if (line.isEmpty()) {
            if (saw_processor) break;
            continue;
        }
        let kv = parseAttributeKeyValue(line.data) orelse continue;
        if (kv.key.isEqual("processor")) {
            if (saw_processor) break;
            saw_processor = true;
        } else if (kv.key.isEqual("CPU implementer")) {
            if (n := kv.value.parsePositiveNumber()) info.implementer = @intCast(n);
        } else if (kv.key.isEqual("CPU variant")) {
            if (n := kv.value.parsePositiveNumber()) info.variant = @intCast(n);
        } else if (kv.key.isEqual("CPU part")) {
            if (n := kv.value.parsePositiveNumber()) info.part = @intCast(n);
        } else if (kv.key.isEqual("CPU revision")) {
            if (n := kv.value.parsePositiveNumber()) info.revision = @intCast(n);
        } else if (kv.key.isEqual("Features")) {
            info.features.fp = kv.value.hasWord("fp", ' ');
            info.features.asimd = kv.value.hasWord("asimd", ' ');
            info.features.aes = kv.value.hasWord("aes", ' ');
            info.features.pmull = kv.value.hasWord("pmull", ' ');
            info.features.sha1 = kv.value.hasWord("sha1", ' ');
            info.features.sha2 = kv.value.hasWord("sha2", ' ');
            info.features.crc32 = kv.value.hasWord("crc32", ' ');
            info.features.atomics = kv.value.hasWord("atomics", ' ');
            info.features.fphp = kv.value.hasWord("fphp", ' ');
            info.features.asimdhp = kv.value.hasWord("asimdhp", ' ');
            info.features.sha3 = kv.value.hasWord("sha3", ' ');
            info.features.sm3 = kv.value.hasWord("sm3", ' ');
            info.features.sm4 = kv.value.hasWord("sm4", ' ');
            info.features.asimddp = kv.value.hasWord("asimddp", ' ');
            info.features.sha512 = kv.value.hasWord("sha512", ' ');
            info.features.sve = kv.value.hasWord("sve", ' ');
            info.features.sve2 = kv.value.hasWord("sve2", ' ');
            info.features.i8mm = kv.value.hasWord("i8mm", ' ');
            info.features.bf16 = kv.value.hasWord("bf16", ' ');
            info.features.bti = kv.value.hasWord("bti", ' ');
            info.features.mte = kv.value.hasWord("mte", ' ');
        }
    }
    return info;
}

/// Parse Linux 32-bit ARM `/proc/cpuinfo` text into `ArmInfo`.
pub fn parseArmProcCpuinfo(content: []const u8): ArmInfo {
    let info = ArmInfo.empty();
    let reader = StackLineReader.init(content);

    while (line := reader.nextLine()) {
        let kv = parseAttributeKeyValue(line.data) orelse continue;
        if (kv.key.isEqual("CPU implementer")) {
            if (n := kv.value.parsePositiveNumber()) info.implementer = @intCast(n);
        } else if (kv.key.isEqual("CPU architecture")) {
            if (n := kv.value.parsePositiveNumber()) info.architecture = @intCast(n);
        } else if (kv.key.isEqual("CPU variant")) {
            if (n := kv.value.parsePositiveNumber()) info.variant = @intCast(n);
        } else if (kv.key.isEqual("CPU part")) {
            if (n := kv.value.parsePositiveNumber()) info.part = @intCast(n);
        } else if (kv.key.isEqual("CPU revision")) {
            if (n := kv.value.parsePositiveNumber()) info.revision = @intCast(n);
        } else if (kv.key.isEqual("Features")) {
            info.features.vfp = kv.value.hasWord("vfp", ' ');
            info.features.neon = kv.value.hasWord("neon", ' ');
            info.features.vfpv3 = kv.value.hasWord("vfpv3", ' ');
            info.features.vfpv4 = kv.value.hasWord("vfpv4", ' ');
            info.features.idiva = kv.value.hasWord("idiva", ' ');
            info.features.idivt = kv.value.hasWord("idivt", ' ');
            info.features.aes = kv.value.hasWord("aes", ' ');
            info.features.pmull = kv.value.hasWord("pmull", ' ');
            info.features.sha1 = kv.value.hasWord("sha1", ' ');
            info.features.sha2 = kv.value.hasWord("sha2", ' ');
            info.features.crc32 = kv.value.hasWord("crc32", ' ');
        }
    }
    return info;
}

/// Parse Linux RISC-V `/proc/cpuinfo` text into `RiscvInfo`.
pub fn parseRiscvProcCpuinfo(content: []const u8): RiscvInfo {
    let info = RiscvInfo.empty();
    let reader = StackLineReader.init(content);
    let saw_hart = false;

    while (line := reader.nextLine()) {
        if (line.isEmpty()) {
            if (saw_hart) break;
            continue;
        }
        let kv = parseAttributeKeyValue(line.data) orelse continue;
        if (kv.key.isEqual("processor") or kv.key.isEqual("hart")) {
            saw_hart = true;
        } else if (kv.key.isEqual("isa")) {
            info.features = parseRiscvIsaString(kv.value.data);
        } else if (kv.key.isEqual("uarch")) {
            * = copyViewToBuf(kv.value, &info.uarch);
        } else if (kv.key.isEqual("mvendorid")) {
            * = copyViewToBuf(kv.value, &info.vendor);
        }
    }
    return info;
}

/// Parse Linux s390x `/proc/cpuinfo` text into `S390xInfo`.
pub fn parseS390xProcCpuinfo(content: []const u8): S390xInfo {
    let info = S390xInfo.empty();
    let reader = StackLineReader.init(content);
    while (line := reader.nextLine()) {
        let kv = parseAttributeKeyValue(line.data) orelse continue;
        if (kv.key.isEqual("# processors")) {
            if (n := kv.value.parsePositiveNumber()) info.num_processors = @intCast(n);
        } else if (kv.key.isEqual("features")) {
            info.features.zarch = kv.value.hasWord("zarch", ' ');
            info.features.stfle = kv.value.hasWord("stfle", ' ');
            info.features.msa = kv.value.hasWord("msa", ' ');
            info.features.vx = kv.value.hasWord("vx", ' ');
            info.features.vxe = kv.value.hasWord("vxe", ' ');
            info.features.vxe2 = kv.value.hasWord("vxe2", ' ');
            info.features.nnpa = kv.value.hasWord("nnpa", ' ');
        }
    }
    return info;
}
