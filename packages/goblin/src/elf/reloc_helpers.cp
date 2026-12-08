// goblin/src/elf/reloc_helpers.cp — Cross-Architecture ELF Relocation Classification & Formatting

import { GoblinError } from "../error.cp";
import { Reloc } from "./reloc.cp";
import { EM_X86_64, EM_386, EM_AARCH64, EM_ARM, EM_RISCV, EM_LOONGARCH } from "./constants_header.cp";
import {
    R_X86_64_RELATIVE,
    R_X86_64_JUMP_SLOT,
    R_X86_64_GLOB_DAT,
    R_X86_64_COPY,
    R_X86_64_IRELATIVE,
    R_386_RELATIVE,
    R_386_JMP_SLOT,
    R_386_GLOB_DAT,
    R_386_COPY,
    R_386_IRELATIVE,
    R_AARCH64_RELATIVE,
    R_AARCH64_JUMP_SLOT,
    R_AARCH64_GLOB_DAT,
    R_AARCH64_COPY,
    R_AARCH64_IRELATIVE,
    R_ARM_RELATIVE,
    R_ARM_JUMP_SLOT,
    R_ARM_GLOB_DAT,
    R_ARM_COPY,
    R_ARM_IRELATIVE,
    R_RISCV_RELATIVE,
    R_RISCV_JUMP_SLOT,
    R_RISCV_COPY,
    R_RISCV_IRELATIVE,
    R_LARCH_RELATIVE,
    R_LARCH_JUMP_SLOT,
    R_LARCH_COPY,
    R_LARCH_IRELATIVE,
} from "./constants_reloc_a.cp";
import { rToStr } from "./constants_reloc_b.cp";

pub fn isRelativeReloc(r_type: u32, machine: u16): bool {
    switch (machine) {
        EM_X86_64 => return r_type == R_X86_64_RELATIVE,
        EM_386 => return r_type == R_386_RELATIVE,
        EM_AARCH64 => return r_type == R_AARCH64_RELATIVE,
        EM_ARM => return r_type == R_ARM_RELATIVE,
        EM_RISCV => return r_type == R_RISCV_RELATIVE,
        EM_LOONGARCH => return r_type == R_LARCH_RELATIVE,
        else => return false,
    }
}

pub fn isIrelativeReloc(r_type: u32, machine: u16): bool {
    switch (machine) {
        EM_X86_64 => return r_type == R_X86_64_IRELATIVE,
        EM_386 => return r_type == R_386_IRELATIVE,
        EM_AARCH64 => return r_type == R_AARCH64_IRELATIVE,
        EM_ARM => return r_type == R_ARM_IRELATIVE,
        EM_RISCV => return r_type == R_RISCV_IRELATIVE,
        EM_LOONGARCH => return r_type == R_LARCH_IRELATIVE,
        else => return false,
    }
}

pub fn isJumpSlotReloc(r_type: u32, machine: u16): bool {
    switch (machine) {
        EM_X86_64 => return r_type == R_X86_64_JUMP_SLOT,
        EM_386 => return r_type == R_386_JMP_SLOT,
        EM_AARCH64 => return r_type == R_AARCH64_JUMP_SLOT,
        EM_ARM => return r_type == R_ARM_JUMP_SLOT,
        EM_RISCV => return r_type == R_RISCV_JUMP_SLOT,
        EM_LOONGARCH => return r_type == R_LARCH_JUMP_SLOT,
        else => return false,
    }
}

pub fn isGlobDatReloc(r_type: u32, machine: u16): bool {
    switch (machine) {
        EM_X86_64 => return r_type == R_X86_64_GLOB_DAT,
        EM_386 => return r_type == R_386_GLOB_DAT,
        EM_AARCH64 => return r_type == R_AARCH64_GLOB_DAT,
        EM_ARM => return r_type == R_ARM_GLOB_DAT,
        else => return false,
    }
}

pub fn isCopyReloc(r_type: u32, machine: u16): bool {
    switch (machine) {
        EM_X86_64 => return r_type == R_X86_64_COPY,
        EM_386 => return r_type == R_386_COPY,
        EM_AARCH64 => return r_type == R_AARCH64_COPY,
        EM_ARM => return r_type == R_ARM_COPY,
        EM_RISCV => return r_type == R_RISCV_COPY,
        EM_LOONGARCH => return r_type == R_LARCH_COPY,
        else => return false,
    }
}

pub fn formatRelocSummary(r: Reloc, machine: u16, sym_name: []const u8, buf: []u8): ![]const u8 {
    const tstr = rToStr(r.r_type, machine);
    if (addend := r.r_addend) {
        return std.fmt.bufPrint(buf, "0x{x} {s} sym={s} addend={d}", .{ r.r_offset, tstr, sym_name, addend }) catch return GoblinError.BufferTooShort;
    }
    return std.fmt.bufPrint(buf, "0x{x} {s} sym={s}", .{ r.r_offset, tstr, sym_name }) catch return GoblinError.BufferTooShort;
}
