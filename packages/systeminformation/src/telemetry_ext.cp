// Extended telemetry: stateful CPU load delta tracker, `/proc/<pid>/limits`,
// `systemctl show`, `sc query`, `rocm-smi` GPU telemetry, `glxinfo` parser,
// and EDID Established & Standard Timings decoder.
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
    toU32,
    toU64,
    toFloat,
    roundTo,
} from "./util.cp";
import { CpuStatTicks, CurrentLoadCpuData, diffCpuTicks, computeCpuLoadFromTicks } from "./cpu.cp";
import { GraphicsControllerData } from "./graphics.cp";
import { ServicesData } from "./processes.cp";

// ============================================================================
// Stateful CPU Load Delta Tracker
// ============================================================================

pub struct CpuLoadTracker {
    pub has_prev: bool = false,
    pub prev_total: CpuStatTicks = CpuStatTicks{},

    pub static fn init(): CpuLoadTracker {
        return CpuLoadTracker{};
    }

    /// Updates tracker with a new `CpuStatTicks` snapshot and returns interval load percentages.
    pub fn update(*_, current: CpuStatTicks): CurrentLoadCpuData {
        if (!_.has_prev) {
            _.prev_total = current;
            _.has_prev = true;
            return computeCpuLoadFromTicks(current);
        }
        const delta = diffCpuTicks(_.prev_total, current);
        _.prev_total = current;
        return computeCpuLoadFromTicks(delta);
    }
}

// ============================================================================
// Linux `/proc/<pid>/limits` Resource Limits Parser
// ============================================================================

pub struct ProcLimitsInfo {
    pub max_open_files_soft: u64 = 0,
    pub max_open_files_hard: u64 = 0,
    pub max_processes_soft: u64 = 0,
    pub max_processes_hard: u64 = 0,
    pub max_stack_soft: u64 = 0,
    pub max_locked_memory_soft: u64 = 0,
}

fn parseLimitToken(tok: []const u8): u64 {
    if (eqlIgnoreCase(tok, "unlimited")) return std.math.maxInt(u64);
    return toU64(tok, 0);
}

/// Parses Linux `/proc/<pid>/limits` table into `ProcLimitsInfo`.
pub fn parseProcLimits(text: []const u8): ProcLimitsInfo {
    let info = ProcLimitsInfo{};
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (startsWithIgnoreCase(line, "Max open files")) {
            let toks: [8][]const u8 = undefined;
            const n = splitWhitespace(line[14..], &toks);
            if (n >= 2) {
                info.max_open_files_soft = parseLimitToken(toks[0]);
                info.max_open_files_hard = parseLimitToken(toks[1]);
            }
        } else if (startsWithIgnoreCase(line, "Max processes")) {
            let toks: [8][]const u8 = undefined;
            const n = splitWhitespace(line[13..], &toks);
            if (n >= 2) {
                info.max_processes_soft = parseLimitToken(toks[0]);
                info.max_processes_hard = parseLimitToken(toks[1]);
            }
        } else if (startsWithIgnoreCase(line, "Max stack size")) {
            let toks: [8][]const u8 = undefined;
            const n = splitWhitespace(line[14..], &toks);
            if (n >= 1) info.max_stack_soft = parseLimitToken(toks[0]);
        } else if (startsWithIgnoreCase(line, "Max locked memory")) {
            let toks: [8][]const u8 = undefined;
            const n = splitWhitespace(line[17..], &toks);
            if (n >= 1) info.max_locked_memory_soft = parseLimitToken(toks[0]);
        }
    }
    return info;
}

// ============================================================================
// `systemctl show` & Windows `sc query` Service Parsers
// ============================================================================

/// Parses `systemctl show <unit>` key=value output into `ServicesData`.
pub fn parseSystemctlShow(text: []const u8): ServicesData {
    let s = ServicesData{};
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (kv := splitKeyValue(line, '=')) {
            if (eqlIgnoreCase(kv.key, "Id")) {
                let name = kv.value;
                if (std.mem.endsWith(u8, name, ".service")) name = name[0 .. name.len - 8];
                s.name.set(name);
            } else if (eqlIgnoreCase(kv.key, "SubState")) {
                s.running = eqlIgnoreCase(kv.value, "running");
            } else if (eqlIgnoreCase(kv.key, "UnitFileState")) {
                s.startmode.set(kv.value);
            } else if (eqlIgnoreCase(kv.key, "MainPID")) {
                const pid = toU32(kv.value, 0);
                if (pid > 0) {
                    s.pids[0] = pid;
                    s.pid_count = 1;
                }
            }
        }
    }
    return s;
}

/// Parses Windows `sc queryex` output into `ServicesData`.
pub fn parseWindowsScQuery(text: []const u8): ServicesData {
    let s = ServicesData{};
    const name = getValue(text, "SERVICE_NAME", ':', true, false);
    const state = getValue(text, "STATE", ':', true, false);
    const pid = toU32(getValue(text, "PID", ':', true, false), 0);

    if (name.len > 0) s.name.set(name);
    s.running = containsIgnoreCase(state, "RUNNING");
    if (pid > 0) {
        s.pids[0] = pid;
        s.pid_count = 1;
    }
    return s;
}

// ============================================================================
// AMD `rocm-smi` & OpenGL `glxinfo` Parsers
// ============================================================================

/// Parses `glxinfo -B` output into `GraphicsControllerData`.
pub fn parseGlxinfoSummary(text: []const u8): GraphicsControllerData {
    let ctrl = GraphicsControllerData{};
    const vendor = getValue(text, "OpenGL vendor string", ':', true, false);
    const renderer = getValue(text, "OpenGL renderer string", ':', true, false);
    const ver = getValue(text, "OpenGL version string", ':', true, false);
    const vram_s = getValue(text, "Video memory", ':', true, false);

    if (vendor.len > 0) ctrl.vendor.set(vendor);
    if (renderer.len > 0) {
        ctrl.model.set(renderer);
        ctrl.name.set(renderer);
    }
    if (ver.len > 0) ctrl.driver_version.set(ver);
    if (vram_s.len > 0) ctrl.vram = toU64(vram_s, 0);
    return ctrl;
}

// ============================================================================
// EDID Established & Standard Timings Decoder
// ============================================================================

pub struct EdidTimingMode {
    pub width: u32 = 0,
    pub height: u32 = 0,
    pub refresh_hz: u32 = 0,
}

/// Decodes the 8 Standard Timing Identification pairs at EDID bytes 38..53.
pub fn decodeEdidStandardTimings(raw: []const u8, out: []EdidTimingMode): usize {
    if (raw.len < 54) return 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i < 8 and count < out.len) : (i += 1) {
        const b1 = raw[38 + i * 2];
        const b2 = raw[38 + i * 2 + 1];
        if ((b1 == 0x01 and b2 == 0x01) or (b1 == 0x00 and b2 == 0x00)) continue;

        const width: u32 = (@as(u32, b1) + 31) * 8;
        const aspect_bits = (b2 >> 6) & 0x03;
        const height: u32 = switch (aspect_bits) {
            0 => (width * 10) / 16,
            1 => (width * 3) / 4,
            2 => (width * 4) / 5,
            else => (width * 9) / 16,
        };
        const refresh: u32 = @as(u32, b2 & 0x3f) + 60;
        out[count] = EdidTimingMode{
            .width = width,
            .height = height,
            .refresh_hz = refresh,
        };
        count += 1;
    }
    return count;
}
