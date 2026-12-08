// Type definitions for CP

import { eqIgnoreCase, trim } from "cap:ascii";
export enum CpuBits {
    bits16 = 16,
    bits32 = 32,
    bits64 = 64
}

export enum TargetArch {
    x86,
    x86_64,
    arm,
    aarch64,
    wasm32,
    wasm64,
    riscv32,
    riscv64,
    mips,
    mips64,
    powerpc,
    powerpc64,
    avr,
    msp430,
    other
}

export class TargetOverride {
    bits: CpuBits?,
    fn none(): TargetOverride;
    fn force(bits: CpuBits): TargetOverride;
    fn parse(spec: &[]u8): TargetOverride ! CpuBitsError;
}

export class TargetProfile {
    pointer_width: u32,
    arch: TargetArch,
    has_arm_v7: bool,
    override_cfg: TargetOverride,
    fn init(pointer_width: u32, arch: TargetArch, has_arm_v7: bool): TargetProfile;
    fn withOverride(bits: CpuBits): TargetProfile;
    fn current(): TargetProfile;
    fn enables64BitPromotion(): bool;
    fn detect(): CpuBits ! CpuBitsError;
}

export fn comptimeHasArmV7(): bool;
export fn comptimeEnable64Bit(): bool;
export fn detectCurrentBits(): CpuBits;
export fn is16Bit(): bool;
export fn is32Bit(): bool;
export fn is64Bit(): bool;
export fn select3(comptime T: type, bits: CpuBits, v16: T, v32: T, v64: T): T;
export fn selectCurrent(comptime T: type, v16: T, v32: T, v64: T): T;
export fn select16Or32Vs64(comptime T: type, bits: CpuBits, v16_or_32: T, v64: T): T;
export fn select16Vs32Or64(comptime T: type, bits: CpuBits, v16: T, v32_or_64: T): T;
export fn selectOnly(comptime T: type, bits: CpuBits, target_bits: CpuBits, value: T): T?;
export fn CfgBranch(comptime T: type): type;
export fn cfgIfSelect(comptime T: type, branches: &[]CfgBranch(T), fallback: T): T;
export fn selectForProfile(comptime T: type, profile: TargetProfile, v16: T, v32: T, v64: T): T ! CpuBitsError;
