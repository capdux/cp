// CPU microarchitecture lookup tables (Intel, AMD, ARM, Apple Silicon),
// instruction set feature decoder, and cross-platform CPU/sensor parsers.
// Ported from systeminformation/lib/cpu.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    splitKeyValue,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toInt,
    toU16,
    toU32,
    toU64,
    toFloat,
    parseHexU16,
    roundTo,
} from "./util.cp";
import { CpuData, CpuTemperatureData, normalizeCpuManufacturer, parseSpeedFromBrand } from "./cpu.cp";

// ============================================================================
// Intel, AMD, and ARM Microarchitecture Lookup Tables
// ============================================================================

pub struct CpuArchEntry {
    pub family: u16,
    pub model: u16,
    pub codename: []const u8,
    pub socket: []const u8,
}

pub const INTEL_MICROARCHS: []const CpuArchEntry = &.{
    .{ .family = 6, .model = 42, .codename = "Sandy Bridge", .socket = "LGA1155" },
    .{ .family = 6, .model = 45, .codename = "Sandy Bridge-EP", .socket = "LGA2011" },
    .{ .family = 6, .model = 58, .codename = "Ivy Bridge", .socket = "LGA1155" },
    .{ .family = 6, .model = 62, .codename = "Ivy Bridge-EP", .socket = "LGA2011" },
    .{ .family = 6, .model = 60, .codename = "Haswell", .socket = "LGA1150" },
    .{ .family = 6, .model = 63, .codename = "Haswell-EP", .socket = "LGA2011-3" },
    .{ .family = 6, .model = 69, .codename = "Haswell-ULT", .socket = "BGA1168" },
    .{ .family = 6, .model = 70, .codename = "Haswell-GT3e", .socket = "BGA1364" },
    .{ .family = 6, .model = 61, .codename = "Broadwell", .socket = "LGA1150" },
    .{ .family = 6, .model = 79, .codename = "Broadwell-EP", .socket = "LGA2011-3" },
    .{ .family = 6, .model = 78, .codename = "Skylake-U/Y", .socket = "BGA1356" },
    .{ .family = 6, .model = 94, .codename = "Skylake-S/H", .socket = "LGA1151" },
    .{ .family = 6, .model = 85, .codename = "Skylake-SP / Cascade Lake", .socket = "LGA3647" },
    .{ .family = 6, .model = 142, .codename = "Kaby Lake / Whiskey Lake / Comet Lake-U", .socket = "BGA1356" },
    .{ .family = 6, .model = 158, .codename = "Kaby Lake / Coffee Lake", .socket = "LGA1151" },
    .{ .family = 6, .model = 165, .codename = "Comet Lake-S/H", .socket = "LGA1200" },
    .{ .family = 6, .model = 166, .codename = "Comet Lake-U", .socket = "BGA1528" },
    .{ .family = 6, .model = 126, .codename = "Ice Lake-U/Y", .socket = "BGA1526" },
    .{ .family = 6, .model = 106, .codename = "Ice Lake-SP", .socket = "LGA4189" },
    .{ .family = 6, .model = 108, .codename = "Ice Lake-D", .socket = "BGA2227" },
    .{ .family = 6, .model = 140, .codename = "Tiger Lake-U", .socket = "BGA1449" },
    .{ .family = 6, .model = 141, .codename = "Tiger Lake-H", .socket = "BGA1787" },
    .{ .family = 6, .model = 167, .codename = "Rocket Lake", .socket = "LGA1200" },
    .{ .family = 6, .model = 151, .codename = "Alder Lake-S", .socket = "LGA1700" },
    .{ .family = 6, .model = 154, .codename = "Alder Lake-P/U", .socket = "BGA1744" },
    .{ .family = 6, .model = 183, .codename = "Raptor Lake-S", .socket = "LGA1700" },
    .{ .family = 6, .model = 186, .codename = "Raptor Lake-P", .socket = "BGA1744" },
    .{ .family = 6, .model = 191, .codename = "Raptor Lake-HX", .socket = "BGA1964" },
    .{ .family = 6, .model = 143, .codename = "Sapphire Rapids", .socket = "LGA4677" },
    .{ .family = 6, .model = 207, .codename = "Emerald Rapids", .socket = "LGA4677" },
    .{ .family = 6, .model = 170, .codename = "Meteor Lake", .socket = "BGA2049" },
    .{ .family = 6, .model = 173, .codename = "Granite Rapids", .socket = "LGA7529" },
    .{ .family = 6, .model = 175, .codename = "Sierra Forest", .socket = "LGA7529" },
    .{ .family = 6, .model = 189, .codename = "Lunar Lake", .socket = "BGA2833" },
    .{ .family = 6, .model = 198, .codename = "Arrow Lake-S", .socket = "LGA1851" },
    .{ .family = 6, .model = 197, .codename = "Arrow Lake-H", .socket = "BGA2049" },
};

pub const AMD_MICROARCHS: []const CpuArchEntry = &.{
    .{ .family = 21, .model = 1, .codename = "Bulldozer", .socket = "AM3+" },
    .{ .family = 21, .model = 2, .codename = "Piledriver", .socket = "AM3+" },
    .{ .family = 21, .model = 48, .codename = "Steamroller", .socket = "FM2+" },
    .{ .family = 21, .model = 96, .codename = "Excavator", .socket = "AM4" },
    .{ .family = 23, .model = 1, .codename = "Zen (Summit Ridge / Naples)", .socket = "AM4 / SP3" },
    .{ .family = 23, .model = 8, .codename = "Zen+ (Pinnacle Ridge)", .socket = "AM4" },
    .{ .family = 23, .model = 17, .codename = "Zen (Raven Ridge)", .socket = "AM4 / FP5" },
    .{ .family = 23, .model = 24, .codename = "Zen+ (Picasso)", .socket = "AM4 / FP5" },
    .{ .family = 23, .model = 49, .codename = "Zen 2 (Rome / Castle Peak)", .socket = "SP3 / sTRX4" },
    .{ .family = 23, .model = 96, .codename = "Zen 2 (Renoir)", .socket = "AM4 / FP6" },
    .{ .family = 23, .model = 104, .codename = "Zen 2 (Lucienne)", .socket = "FP6" },
    .{ .family = 23, .model = 113, .codename = "Zen 2 (Matisse)", .socket = "AM4" },
    .{ .family = 25, .model = 1, .codename = "Zen 3 (Milan)", .socket = "SP3" },
    .{ .family = 25, .model = 8, .codename = "Zen 3 (Chagall)", .socket = "sWRX8" },
    .{ .family = 25, .model = 33, .codename = "Zen 3 (Vermeer)", .socket = "AM4" },
    .{ .family = 25, .model = 64, .codename = "Zen 3+ (Rembrandt)", .socket = "FP7" },
    .{ .family = 25, .model = 68, .codename = "Zen 3+ (Rembrandt-R)", .socket = "FP7" },
    .{ .family = 25, .model = 80, .codename = "Zen 3 (Cezanne)", .socket = "AM4 / FP6" },
    .{ .family = 25, .model = 17, .codename = "Zen 4 (Genoa)", .socket = "SP5" },
    .{ .family = 25, .model = 24, .codename = "Zen 4 (Storm Peak)", .socket = "sTR5" },
    .{ .family = 25, .model = 97, .codename = "Zen 4 (Raphael)", .socket = "AM5" },
    .{ .family = 25, .model = 116, .codename = "Zen 4 (Phoenix)", .socket = "FP8" },
    .{ .family = 25, .model = 120, .codename = "Zen 4 (Phoenix2)", .socket = "FP8" },
    .{ .family = 25, .model = 160, .codename = "Zen 4c (Bergamo)", .socket = "SP5" },
    .{ .family = 26, .model = 2, .codename = "Zen 5 (Turin)", .socket = "SP5" },
    .{ .family = 26, .model = 17, .codename = "Zen 5c (Turin Dense)", .socket = "SP5" },
    .{ .family = 26, .model = 36, .codename = "Zen 5 (Strix Point)", .socket = "FP8" },
    .{ .family = 26, .model = 68, .codename = "Zen 5 (Granite Ridge)", .socket = "AM5" },
};

pub struct ArmPartEntry {
    pub implementer: u16,
    pub part: u16,
    pub name: []const u8,
}

pub const ARM_CPU_PARTS: []const ArmPartEntry = &.{
    .{ .implementer = 0x41, .part = 0xd03, .name = "ARM Cortex-A53" },
    .{ .implementer = 0x41, .part = 0xd04, .name = "ARM Cortex-A35" },
    .{ .implementer = 0x41, .part = 0xd05, .name = "ARM Cortex-A55" },
    .{ .implementer = 0x41, .part = 0xd06, .name = "ARM Cortex-A65" },
    .{ .implementer = 0x41, .part = 0xd07, .name = "ARM Cortex-A57" },
    .{ .implementer = 0x41, .part = 0xd08, .name = "ARM Cortex-A72" },
    .{ .implementer = 0x41, .part = 0xd09, .name = "ARM Cortex-A73" },
    .{ .implementer = 0x41, .part = 0xd0a, .name = "ARM Cortex-A75" },
    .{ .implementer = 0x41, .part = 0xd0b, .name = "ARM Cortex-A76" },
    .{ .implementer = 0x41, .part = 0xd0c, .name = "ARM Neoverse N1" },
    .{ .implementer = 0x41, .part = 0xd0d, .name = "ARM Cortex-A77" },
    .{ .implementer = 0x41, .part = 0xd40, .name = "ARM Neoverse V1" },
    .{ .implementer = 0x41, .part = 0xd41, .name = "ARM Cortex-A78" },
    .{ .implementer = 0x41, .part = 0xd44, .name = "ARM Cortex-X1" },
    .{ .implementer = 0x41, .part = 0xd46, .name = "ARM Cortex-A510" },
    .{ .implementer = 0x41, .part = 0xd47, .name = "ARM Cortex-A710" },
    .{ .implementer = 0x41, .part = 0xd48, .name = "ARM Cortex-X2" },
    .{ .implementer = 0x41, .part = 0xd49, .name = "ARM Neoverse N2" },
    .{ .implementer = 0x41, .part = 0xd4d, .name = "ARM Cortex-A715" },
    .{ .implementer = 0x41, .part = 0xd4e, .name = "ARM Cortex-X3" },
    .{ .implementer = 0x41, .part = 0xd4f, .name = "ARM Neoverse V2" },
    .{ .implementer = 0x41, .part = 0xd80, .name = "ARM Cortex-A520" },
    .{ .implementer = 0x41, .part = 0xd81, .name = "ARM Cortex-A720" },
    .{ .implementer = 0x41, .part = 0xd82, .name = "ARM Cortex-X4" },
    .{ .implementer = 0x41, .part = 0xd84, .name = "ARM Neoverse V3" },
    .{ .implementer = 0x41, .part = 0xd85, .name = "ARM Cortex-X925" },
    .{ .implementer = 0x41, .part = 0xd87, .name = "ARM Cortex-A725" },
    .{ .implementer = 0x41, .part = 0xd8e, .name = "ARM Neoverse N3" },
    .{ .implementer = 0x51, .part = 0x800, .name = "Qualcomm Kryo 2xx Gold" },
    .{ .implementer = 0x51, .part = 0x802, .name = "Qualcomm Kryo 3xx Gold" },
    .{ .implementer = 0x51, .part = 0x804, .name = "Qualcomm Kryo 4xx Gold" },
    .{ .implementer = 0x51, .part = 0x001, .name = "Qualcomm Oryon" },
    .{ .implementer = 0x61, .part = 0x022, .name = "Apple M1 Icestorm" },
    .{ .implementer = 0x61, .part = 0x023, .name = "Apple M1 Firestorm" },
    .{ .implementer = 0x61, .part = 0x032, .name = "Apple M2 Blizzard" },
    .{ .implementer = 0x61, .part = 0x033, .name = "Apple M2 Avalanche" },
    .{ .implementer = 0x61, .part = 0x048, .name = "Apple M3 Sawtooth" },
    .{ .implementer = 0x61, .part = 0x049, .name = "Apple M3 Everest" },
    .{ .implementer = 0xc0, .part = 0xac3, .name = "Ampere-1" },
    .{ .implementer = 0xc0, .part = 0xac4, .name = "Ampere-1A" },
    .{ .implementer = 0x46, .part = 0x001, .name = "Fujitsu A64FX" },
};

/// Looks up Intel microarchitecture codename and socket by CPUID family/model.
pub fn lookupIntelMicroarch(family: u16, model: u16): CpuArchEntry? {
    for (entry of INTEL_MICROARCHS) {
        if (entry.family == family and entry.model == model) return entry;
    }
    return null;
}

/// Looks up AMD microarchitecture codename and socket by CPUID family/model.
pub fn lookupAmdMicroarch(family: u16, model: u16): CpuArchEntry? {
    for (entry of AMD_MICROARCHS) {
        if (entry.family == family and entry.model == model) return entry;
    }
    return null;
}

/// Looks up ARM CPU core name by MIDR implementer and part number.
pub fn lookupArmCpuPart(implementer: u16, part: u16): []const u8 {
    for (entry of ARM_CPU_PARTS) {
        if (entry.implementer == implementer and entry.part == part) return entry.name;
    }
    return "";
}

// ============================================================================
// CPU Feature / Instruction Set Flags Decoder
// ============================================================================

pub struct CpuFeatureSummary {
    pub sse: bool = false,
    pub sse2: bool = false,
    pub sse3: bool = false,
    pub ssse3: bool = false,
    pub sse4_1: bool = false,
    pub sse4_2: bool = false,
    pub avx: bool = false,
    pub avx2: bool = false,
    pub avx512f: bool = false,
    pub fma: bool = false,
    pub aes: bool = false,
    pub sha: bool = false,
    pub bmi1: bool = false,
    pub bmi2: bool = false,
    pub vmx: bool = false,
    pub svm: bool = false,
    pub neon: bool = false,
    pub sve: bool = false,
    pub sve2: bool = false,
    pub crc32: bool = false,
    pub pmull: bool = false,
    pub flag_count: u32 = 0,
}

/// Decodes a space-separated `/proc/cpuinfo` `flags` or `Features` string into `CpuFeatureSummary`.
pub fn decodeCpuFlags(flags_str: []const u8): CpuFeatureSummary {
    let s = CpuFeatureSummary{};
    let it = std.mem.tokenizeAny(u8, flags_str, " \t\r\n");
    while (tok := it.next()) {
        s.flag_count += 1;
        if (eqlIgnoreCase(tok, "sse")) s.sse = true
        else if (eqlIgnoreCase(tok, "sse2")) s.sse2 = true
        else if (eqlIgnoreCase(tok, "pni") or eqlIgnoreCase(tok, "sse3")) s.sse3 = true
        else if (eqlIgnoreCase(tok, "ssse3")) s.ssse3 = true
        else if (eqlIgnoreCase(tok, "sse4_1") or eqlIgnoreCase(tok, "sse4.1")) s.sse4_1 = true
        else if (eqlIgnoreCase(tok, "sse4_2") or eqlIgnoreCase(tok, "sse4.2")) s.sse4_2 = true
        else if (eqlIgnoreCase(tok, "avx")) s.avx = true
        else if (eqlIgnoreCase(tok, "avx2")) s.avx2 = true
        else if (eqlIgnoreCase(tok, "avx512f")) s.avx512f = true
        else if (eqlIgnoreCase(tok, "fma")) s.fma = true
        else if (eqlIgnoreCase(tok, "aes") or eqlIgnoreCase(tok, "aesni")) s.aes = true
        else if (eqlIgnoreCase(tok, "sha_ni") or eqlIgnoreCase(tok, "sha1") or eqlIgnoreCase(tok, "sha2")) s.sha = true
        else if (eqlIgnoreCase(tok, "bmi1")) s.bmi1 = true
        else if (eqlIgnoreCase(tok, "bmi2")) s.bmi2 = true
        else if (eqlIgnoreCase(tok, "vmx")) s.vmx = true
        else if (eqlIgnoreCase(tok, "svm")) s.svm = true
        else if (eqlIgnoreCase(tok, "asimd") or eqlIgnoreCase(tok, "neon")) s.neon = true
        else if (eqlIgnoreCase(tok, "sve")) s.sve = true
        else if (eqlIgnoreCase(tok, "sve2")) s.sve2 = true
        else if (eqlIgnoreCase(tok, "crc32")) s.crc32 = true
        else if (eqlIgnoreCase(tok, "pmull")) s.pmull = true;
    }
    return s;
}

// ============================================================================
// Cross-platform CPU & Sensor Output Parsers (`lscpu`, `sensors`, Windows WMI)
// ============================================================================

/// Parses Linux `lscpu` output into `CpuData`.
pub fn parseLscpuOutput(text: []const u8): CpuData {
    let data = CpuData{};
    const vendor = getValue(text, "Vendor ID", ':', true, false);
    const model_name = getValue(text, "Model name", ':', true, false);
    const family = getValue(text, "CPU family", ':', true, false);
    const model = getValue(text, "Model", ':', true, false);
    const stepping = getValue(text, "Stepping", ':', true, false);
    const cpus = toU32(getValue(text, "CPU(s)", ':', true, false), 0);
    const sockets = toU32(getValue(text, "Socket(s)", ':', true, false), 1);
    const cores_per_sock = toU32(getValue(text, "Core(s) per socket", ':', true, false), 0);
    const max_mhz = toFloat(getValue(text, "CPU max MHz", ':', true, false), 0.0);
    const min_mhz = toFloat(getValue(text, "CPU min MHz", ':', true, false), 0.0);
    const virt = getValue(text, "Virtualization", ':', true, false);
    const flags = getValue(text, "Flags", ':', true, false);

    if (vendor.len > 0) data.vendor.set(vendor);
    if (model_name.len > 0) data.brand.set(model_name);
    data.manufacturer.set(normalizeCpuManufacturer(vendor, model_name));
    if (family.len > 0) data.family.set(family);
    if (model.len > 0) data.model.set(model);
    if (stepping.len > 0) data.stepping.set(stepping);
    data.cores = cpus;
    data.processors = if (sockets > 0) sockets else 1;
    data.physical_cores = if (cores_per_sock > 0) cores_per_sock * data.processors else cpus;
    data.performance_cores = data.physical_cores;
    if (max_mhz > 0.0) data.speed_max = roundTo(max_mhz / 1000.0, 2);
    if (min_mhz > 0.0) data.speed_min = roundTo(min_mhz / 1000.0, 2);
    const brand_sp = parseSpeedFromBrand(model_name);
    data.speed = if (brand_sp > 0.0) brand_sp else data.speed_max;
    data.virtualization = virt.len > 0;
    if (flags.len > 0) data.flags.set(flags);

    // Enrich socket from microarchitecture table
    const fam_num = toU16(family, 0);
    const mod_num = toU16(model, 0);
    if (data.manufacturer.eqlIgnoreCase("Intel")) {
        if (arch := lookupIntelMicroarch(fam_num, mod_num)) {
            data.socket.set(arch.socket);
        }
    } else if (data.manufacturer.eqlIgnoreCase("AMD")) {
        if (arch := lookupAmdMicroarch(fam_num, mod_num)) {
            data.socket.set(arch.socket);
        }
    }
    return data;
}

/// Parses Linux `lm-sensors` (`sensors`) output into `CpuTemperatureData`.
pub fn parseLmSensorsOutput(text: []const u8): CpuTemperatureData {
    let out = CpuTemperatureData{};
    let sum_core: f64 = 0.0;

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;

        const is_pkg = startsWithIgnoreCase(line, "Package id") or startsWithIgnoreCase(line, "Tctl") or startsWithIgnoreCase(line, "Tdie");
        const is_core = startsWithIgnoreCase(line, "Core ");
        if (!is_pkg and !is_core) continue;

        const colon = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const val_part = trimSpaces(line[colon + 1 ..]);
        const temp = roundTo(toFloat(val_part, -1.0), 1);
        if (temp <= 0.0 or temp > 150.0) continue;

        if (is_pkg) {
            if (out.main < 0.0) out.main = temp;
            if (out.socket_count < out.socket.len) {
                out.socket[out.socket_count] = temp;
                out.socket_count += 1;
            }
            if (temp > out.max) out.max = temp;
        } else if (is_core) {
            if (out.core_count < out.cores.len) {
                out.cores[out.core_count] = temp;
                out.core_count += 1;
            }
            sum_core += temp;
            if (temp > out.max) out.max = temp;
        }
    }

    if (out.main < 0.0 and out.core_count > 0) {
        out.main = roundTo(sum_core / @as(f64, @floatFromInt(out.core_count)), 1);
    }
    return out;
}

/// Parses Windows `Win32_Processor` key-value text into `CpuData`.
pub fn parseWindowsCpu(text: []const u8): CpuData {
    let data = CpuData{};
    const name = getValue(text, "Name", ':', true, false);
    const mfg = getValue(text, "Manufacturer", ':', true, false);
    const socket = getValue(text, "SocketDesignation", ':', true, false);
    const cores = toU32(getValue(text, "NumberOfCores", ':', true, false), 0);
    const logical = toU32(getValue(text, "NumberOfLogicalProcessors", ':', true, false), 0);
    const max_clk = toFloat(getValue(text, "MaxClockSpeed", ':', true, false), 0.0);
    const l2_kb = toU64(getValue(text, "L2CacheSize", ':', true, false), 0);
    const l3_kb = toU64(getValue(text, "L3CacheSize", ':', true, false), 0);
    const virt = getValue(text, "VirtualizationFirmwareEnabled", ':', true, false);

    if (name.len > 0) data.brand.set(name);
    if (mfg.len > 0) data.vendor.set(mfg);
    data.manufacturer.set(normalizeCpuManufacturer(mfg, name));
    if (socket.len > 0) data.socket.set(socket);
    data.physical_cores = cores;
    data.cores = if (logical > 0) logical else cores;
    data.performance_cores = cores;
    if (max_clk > 0.0) {
        data.speed = roundTo(max_clk / 1000.0, 2);
        data.speed_max = data.speed;
    }
    data.cache.l2 = l2_kb * 1024;
    data.cache.l3 = l3_kb * 1024;
    data.virtualization = eqlIgnoreCase(virt, "True");
    return data;
}
