// goblin/src/pe/relocation_constants.cp — Extended COFF Architecture Relocation Constants & Iterator

import { GoblinError } from "../error.cp";
import { LE, preadU32, checkedAdd, checkedMul } from "../container.cp";
import { SectionTable, IMAGE_SCN_LNK_NRELOC_OVFL } from "./section_table.cp";
import {
    CoffRelocation,
    SIZEOF_COFF_RELOCATION,
    IMAGE_REL_I386_ABSOLUTE,
    IMAGE_REL_I386_DIR16,
    IMAGE_REL_I386_REL16,
    IMAGE_REL_I386_DIR32,
    IMAGE_REL_I386_DIR32NB,
    IMAGE_REL_I386_SEG12,
    IMAGE_REL_I386_SECTION,
    IMAGE_REL_I386_SECREL,
    IMAGE_REL_I386_TOKEN,
    IMAGE_REL_I386_SECREL7,
    IMAGE_REL_I386_REL32,
    IMAGE_REL_AMD64_ABSOLUTE,
    IMAGE_REL_AMD64_ADDR64,
    IMAGE_REL_AMD64_ADDR32,
    IMAGE_REL_AMD64_ADDR32NB,
    IMAGE_REL_AMD64_REL32,
    IMAGE_REL_AMD64_REL32_1,
    IMAGE_REL_AMD64_REL32_2,
    IMAGE_REL_AMD64_REL32_3,
    IMAGE_REL_AMD64_REL32_4,
    IMAGE_REL_AMD64_REL32_5,
    IMAGE_REL_AMD64_SECTION,
    IMAGE_REL_AMD64_SECREL,
    IMAGE_REL_AMD64_SECREL7,
    IMAGE_REL_AMD64_TOKEN,
    IMAGE_REL_AMD64_SREL32,
    IMAGE_REL_AMD64_PAIR,
    IMAGE_REL_AMD64_SSPAN32,
    IMAGE_REL_ARM64_ABSOLUTE,
    IMAGE_REL_ARM64_ADDR32,
    IMAGE_REL_ARM64_ADDR32NB,
    IMAGE_REL_ARM64_BRANCH26,
    IMAGE_REL_ARM64_PAGEBASE_REL21,
    IMAGE_REL_ARM64_REL21,
    IMAGE_REL_ARM64_PAGEOFFSET_12A,
    IMAGE_REL_ARM64_PAGEOFFSET_12L,
    IMAGE_REL_ARM64_SECREL,
    IMAGE_REL_ARM64_SECREL_LOW12A,
    IMAGE_REL_ARM64_SECREL_HIGH12A,
    IMAGE_REL_ARM64_SECREL_LOW12L,
    IMAGE_REL_ARM64_TOKEN,
    IMAGE_REL_ARM64_SECTION,
    IMAGE_REL_ARM64_ADDR64,
    IMAGE_REL_ARM64_BRANCH19,
    IMAGE_REL_ARM64_BRANCH14,
    IMAGE_REL_ARM64_REL32,
} from "./relocation.cp";
import {
    COFF_MACHINE_X86,
    COFF_MACHINE_X86_64,
    COFF_MACHINE_ARM,
    COFF_MACHINE_ARMNT,
    COFF_MACHINE_ARM64,
    COFF_MACHINE_MIPS16,
    COFF_MACHINE_MIPSFPU,
    COFF_MACHINE_POWERPC,
    COFF_MACHINE_RISCV32,
    COFF_MACHINE_RISCV64,
    COFF_MACHINE_LOONGARCH32,
    COFF_MACHINE_LOONGARCH64,
} from "./header.cp";

// ARM / Thumb Relocation Types
pub const IMAGE_REL_ARM_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_ARM_ADDR32: u16 = 0x0001;
pub const IMAGE_REL_ARM_ADDR32NB: u16 = 0x0002;
pub const IMAGE_REL_ARM_BRANCH24: u16 = 0x0003;
pub const IMAGE_REL_ARM_BRANCH11: u16 = 0x0004;
pub const IMAGE_REL_ARM_BLX24: u16 = 0x0008;
pub const IMAGE_REL_ARM_BLX11: u16 = 0x0009;
pub const IMAGE_REL_ARM_REL32: u16 = 0x000A;
pub const IMAGE_REL_ARM_SECTION: u16 = 0x000E;
pub const IMAGE_REL_ARM_SECREL: u16 = 0x000F;
pub const IMAGE_REL_ARM_MOV32A: u16 = 0x0010;
pub const IMAGE_REL_ARM_MOV32T: u16 = 0x0011;
pub const IMAGE_REL_ARM_BRANCH20T: u16 = 0x0012;
pub const IMAGE_REL_ARM_BRANCH24T: u16 = 0x0014;
pub const IMAGE_REL_ARM_BLX23T: u16 = 0x0015;

// MIPS Relocation Types
pub const IMAGE_REL_MIPS_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_MIPS_REFHALF: u16 = 0x0001;
pub const IMAGE_REL_MIPS_REFWORD: u16 = 0x0002;
pub const IMAGE_REL_MIPS_JMPADDR: u16 = 0x0003;
pub const IMAGE_REL_MIPS_REFHI: u16 = 0x0004;
pub const IMAGE_REL_MIPS_REFLO: u16 = 0x0005;
pub const IMAGE_REL_MIPS_GPREL: u16 = 0x0006;
pub const IMAGE_REL_MIPS_LITERAL: u16 = 0x0007;
pub const IMAGE_REL_MIPS_SECTION: u16 = 0x000A;
pub const IMAGE_REL_MIPS_SECREL: u16 = 0x000B;
pub const IMAGE_REL_MIPS_SECRELLO: u16 = 0x000C;
pub const IMAGE_REL_MIPS_SECRELHI: u16 = 0x000D;
pub const IMAGE_REL_MIPS_JMPADDR16: u16 = 0x0010;
pub const IMAGE_REL_MIPS_REFWORDNB: u16 = 0x0022;
pub const IMAGE_REL_MIPS_PAIR: u16 = 0x0025;

// PowerPC Relocation Types
pub const IMAGE_REL_PPC_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_PPC_ADDR64: u16 = 0x0001;
pub const IMAGE_REL_PPC_ADDR32: u16 = 0x0002;
pub const IMAGE_REL_PPC_ADDR24: u16 = 0x0003;
pub const IMAGE_REL_PPC_ADDR16: u16 = 0x0004;
pub const IMAGE_REL_PPC_ADDR14: u16 = 0x0005;
pub const IMAGE_REL_PPC_REL24: u16 = 0x0006;
pub const IMAGE_REL_PPC_REL14: u16 = 0x0007;
pub const IMAGE_REL_PPC_ADDR32NB: u16 = 0x000A;
pub const IMAGE_REL_PPC_SECREL: u16 = 0x000B;
pub const IMAGE_REL_PPC_SECTION: u16 = 0x000C;
pub const IMAGE_REL_PPC_SECREL16: u16 = 0x000F;
pub const IMAGE_REL_PPC_REFHI: u16 = 0x0010;
pub const IMAGE_REL_PPC_REFLO: u16 = 0x0011;
pub const IMAGE_REL_PPC_PAIR: u16 = 0x0012;
pub const IMAGE_REL_PPC_SECRELLO: u16 = 0x0013;
pub const IMAGE_REL_PPC_GPREL: u16 = 0x0015;
pub const IMAGE_REL_PPC_TOKEN: u16 = 0x0016;

// RISC-V Relocation Types
pub const IMAGE_REL_RISCV_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_RISCV_ADDR32: u16 = 0x0001;
pub const IMAGE_REL_RISCV_ADDR32NB: u16 = 0x0002;
pub const IMAGE_REL_RISCV_ADDR64: u16 = 0x0003;
pub const IMAGE_REL_RISCV_BRANCH: u16 = 0x0004;
pub const IMAGE_REL_RISCV_JAL: u16 = 0x0005;
pub const IMAGE_REL_RISCV_CALL: u16 = 0x0006;
pub const IMAGE_REL_RISCV_PCREL_HI20: u16 = 0x0007;
pub const IMAGE_REL_RISCV_PCREL_LO12I: u16 = 0x0008;
pub const IMAGE_REL_RISCV_PCREL_LO12S: u16 = 0x0009;
pub const IMAGE_REL_RISCV_HI20: u16 = 0x000A;
pub const IMAGE_REL_RISCV_LO12I: u16 = 0x000B;
pub const IMAGE_REL_RISCV_LO12S: u16 = 0x000C;
pub const IMAGE_REL_RISCV_SECTION: u16 = 0x000D;
pub const IMAGE_REL_RISCV_SECREL: u16 = 0x000E;

// LoongArch Relocation Types
pub const IMAGE_REL_LOONGARCH_ABSOLUTE: u16 = 0x0000;
pub const IMAGE_REL_LOONGARCH_MARK_LA: u16 = 0x0001;
pub const IMAGE_REL_LOONGARCH_MARK_PCREL: u16 = 0x0002;
pub const IMAGE_REL_LOONGARCH_ADDR32: u16 = 0x0003;
pub const IMAGE_REL_LOONGARCH_ADDR32NB: u16 = 0x0004;
pub const IMAGE_REL_LOONGARCH_ADDR64: u16 = 0x0005;
pub const IMAGE_REL_LOONGARCH_SECTION: u16 = 0x0006;
pub const IMAGE_REL_LOONGARCH_SECREL: u16 = 0x0007;
pub const IMAGE_REL_LOONGARCH_B16: u16 = 0x0008;
pub const IMAGE_REL_LOONGARCH_B21: u16 = 0x0009;
pub const IMAGE_REL_LOONGARCH_B26: u16 = 0x000A;

pub fn coffRelocTypeToStr(machine: u16, typ: u16): []const u8 {
    switch (machine) {
        COFF_MACHINE_X86 => {
            switch (typ) {
                IMAGE_REL_I386_ABSOLUTE => return "IMAGE_REL_I386_ABSOLUTE",
                IMAGE_REL_I386_DIR16 => return "IMAGE_REL_I386_DIR16",
                IMAGE_REL_I386_REL16 => return "IMAGE_REL_I386_REL16",
                IMAGE_REL_I386_DIR32 => return "IMAGE_REL_I386_DIR32",
                IMAGE_REL_I386_DIR32NB => return "IMAGE_REL_I386_DIR32NB",
                IMAGE_REL_I386_SEG12 => return "IMAGE_REL_I386_SEG12",
                IMAGE_REL_I386_SECTION => return "IMAGE_REL_I386_SECTION",
                IMAGE_REL_I386_SECREL => return "IMAGE_REL_I386_SECREL",
                IMAGE_REL_I386_TOKEN => return "IMAGE_REL_I386_TOKEN",
                IMAGE_REL_I386_SECREL7 => return "IMAGE_REL_I386_SECREL7",
                IMAGE_REL_I386_REL32 => return "IMAGE_REL_I386_REL32",
                else => return "IMAGE_REL_I386_UNKNOWN",
            }
        },
        COFF_MACHINE_X86_64 => {
            switch (typ) {
                IMAGE_REL_AMD64_ABSOLUTE => return "IMAGE_REL_AMD64_ABSOLUTE",
                IMAGE_REL_AMD64_ADDR64 => return "IMAGE_REL_AMD64_ADDR64",
                IMAGE_REL_AMD64_ADDR32 => return "IMAGE_REL_AMD64_ADDR32",
                IMAGE_REL_AMD64_ADDR32NB => return "IMAGE_REL_AMD64_ADDR32NB",
                IMAGE_REL_AMD64_REL32 => return "IMAGE_REL_AMD64_REL32",
                IMAGE_REL_AMD64_REL32_1 => return "IMAGE_REL_AMD64_REL32_1",
                IMAGE_REL_AMD64_REL32_2 => return "IMAGE_REL_AMD64_REL32_2",
                IMAGE_REL_AMD64_REL32_3 => return "IMAGE_REL_AMD64_REL32_3",
                IMAGE_REL_AMD64_REL32_4 => return "IMAGE_REL_AMD64_REL32_4",
                IMAGE_REL_AMD64_REL32_5 => return "IMAGE_REL_AMD64_REL32_5",
                IMAGE_REL_AMD64_SECTION => return "IMAGE_REL_AMD64_SECTION",
                IMAGE_REL_AMD64_SECREL => return "IMAGE_REL_AMD64_SECREL",
                IMAGE_REL_AMD64_SECREL7 => return "IMAGE_REL_AMD64_SECREL7",
                IMAGE_REL_AMD64_TOKEN => return "IMAGE_REL_AMD64_TOKEN",
                IMAGE_REL_AMD64_SREL32 => return "IMAGE_REL_AMD64_SREL32",
                IMAGE_REL_AMD64_PAIR => return "IMAGE_REL_AMD64_PAIR",
                IMAGE_REL_AMD64_SSPAN32 => return "IMAGE_REL_AMD64_SSPAN32",
                else => return "IMAGE_REL_AMD64_UNKNOWN",
            }
        },
        COFF_MACHINE_ARM64 => {
            switch (typ) {
                IMAGE_REL_ARM64_ABSOLUTE => return "IMAGE_REL_ARM64_ABSOLUTE",
                IMAGE_REL_ARM64_ADDR32 => return "IMAGE_REL_ARM64_ADDR32",
                IMAGE_REL_ARM64_ADDR32NB => return "IMAGE_REL_ARM64_ADDR32NB",
                IMAGE_REL_ARM64_BRANCH26 => return "IMAGE_REL_ARM64_BRANCH26",
                IMAGE_REL_ARM64_PAGEBASE_REL21 => return "IMAGE_REL_ARM64_PAGEBASE_REL21",
                IMAGE_REL_ARM64_REL21 => return "IMAGE_REL_ARM64_REL21",
                IMAGE_REL_ARM64_PAGEOFFSET_12A => return "IMAGE_REL_ARM64_PAGEOFFSET_12A",
                IMAGE_REL_ARM64_PAGEOFFSET_12L => return "IMAGE_REL_ARM64_PAGEOFFSET_12L",
                IMAGE_REL_ARM64_SECREL => return "IMAGE_REL_ARM64_SECREL",
                IMAGE_REL_ARM64_SECREL_LOW12A => return "IMAGE_REL_ARM64_SECREL_LOW12A",
                IMAGE_REL_ARM64_SECREL_HIGH12A => return "IMAGE_REL_ARM64_SECREL_HIGH12A",
                IMAGE_REL_ARM64_SECREL_LOW12L => return "IMAGE_REL_ARM64_SECREL_LOW12L",
                IMAGE_REL_ARM64_TOKEN => return "IMAGE_REL_ARM64_TOKEN",
                IMAGE_REL_ARM64_SECTION => return "IMAGE_REL_ARM64_SECTION",
                IMAGE_REL_ARM64_ADDR64 => return "IMAGE_REL_ARM64_ADDR64",
                IMAGE_REL_ARM64_BRANCH19 => return "IMAGE_REL_ARM64_BRANCH19",
                IMAGE_REL_ARM64_BRANCH14 => return "IMAGE_REL_ARM64_BRANCH14",
                IMAGE_REL_ARM64_REL32 => return "IMAGE_REL_ARM64_REL32",
                else => return "IMAGE_REL_ARM64_UNKNOWN",
            }
        },
        COFF_MACHINE_ARM, COFF_MACHINE_ARMNT => {
            switch (typ) {
                IMAGE_REL_ARM_ABSOLUTE => return "IMAGE_REL_ARM_ABSOLUTE",
                IMAGE_REL_ARM_ADDR32 => return "IMAGE_REL_ARM_ADDR32",
                IMAGE_REL_ARM_ADDR32NB => return "IMAGE_REL_ARM_ADDR32NB",
                IMAGE_REL_ARM_BRANCH24 => return "IMAGE_REL_ARM_BRANCH24",
                IMAGE_REL_ARM_BRANCH11 => return "IMAGE_REL_ARM_BRANCH11",
                IMAGE_REL_ARM_REL32 => return "IMAGE_REL_ARM_REL32",
                IMAGE_REL_ARM_SECTION => return "IMAGE_REL_ARM_SECTION",
                IMAGE_REL_ARM_SECREL => return "IMAGE_REL_ARM_SECREL",
                IMAGE_REL_ARM_MOV32A => return "IMAGE_REL_ARM_MOV32A",
                IMAGE_REL_ARM_MOV32T => return "IMAGE_REL_ARM_MOV32T",
                IMAGE_REL_ARM_BRANCH20T => return "IMAGE_REL_ARM_BRANCH20T",
                IMAGE_REL_ARM_BRANCH24T => return "IMAGE_REL_ARM_BRANCH24T",
                IMAGE_REL_ARM_BLX23T => return "IMAGE_REL_ARM_BLX23T",
                else => return "IMAGE_REL_ARM_UNKNOWN",
            }
        },
        COFF_MACHINE_RISCV32, COFF_MACHINE_RISCV64 => {
            switch (typ) {
                IMAGE_REL_RISCV_ABSOLUTE => return "IMAGE_REL_RISCV_ABSOLUTE",
                IMAGE_REL_RISCV_ADDR32 => return "IMAGE_REL_RISCV_ADDR32",
                IMAGE_REL_RISCV_ADDR32NB => return "IMAGE_REL_RISCV_ADDR32NB",
                IMAGE_REL_RISCV_ADDR64 => return "IMAGE_REL_RISCV_ADDR64",
                IMAGE_REL_RISCV_BRANCH => return "IMAGE_REL_RISCV_BRANCH",
                IMAGE_REL_RISCV_JAL => return "IMAGE_REL_RISCV_JAL",
                IMAGE_REL_RISCV_CALL => return "IMAGE_REL_RISCV_CALL",
                IMAGE_REL_RISCV_PCREL_HI20 => return "IMAGE_REL_RISCV_PCREL_HI20",
                IMAGE_REL_RISCV_PCREL_LO12I => return "IMAGE_REL_RISCV_PCREL_LO12I",
                IMAGE_REL_RISCV_PCREL_LO12S => return "IMAGE_REL_RISCV_PCREL_LO12S",
                IMAGE_REL_RISCV_HI20 => return "IMAGE_REL_RISCV_HI20",
                IMAGE_REL_RISCV_LO12I => return "IMAGE_REL_RISCV_LO12I",
                IMAGE_REL_RISCV_LO12S => return "IMAGE_REL_RISCV_LO12S",
                IMAGE_REL_RISCV_SECTION => return "IMAGE_REL_RISCV_SECTION",
                IMAGE_REL_RISCV_SECREL => return "IMAGE_REL_RISCV_SECREL",
                else => return "IMAGE_REL_RISCV_UNKNOWN",
            }
        },
        COFF_MACHINE_LOONGARCH32, COFF_MACHINE_LOONGARCH64 => {
            switch (typ) {
                IMAGE_REL_LOONGARCH_ABSOLUTE => return "IMAGE_REL_LOONGARCH_ABSOLUTE",
                IMAGE_REL_LOONGARCH_MARK_LA => return "IMAGE_REL_LOONGARCH_MARK_LA",
                IMAGE_REL_LOONGARCH_MARK_PCREL => return "IMAGE_REL_LOONGARCH_MARK_PCREL",
                IMAGE_REL_LOONGARCH_ADDR32 => return "IMAGE_REL_LOONGARCH_ADDR32",
                IMAGE_REL_LOONGARCH_ADDR32NB => return "IMAGE_REL_LOONGARCH_ADDR32NB",
                IMAGE_REL_LOONGARCH_ADDR64 => return "IMAGE_REL_LOONGARCH_ADDR64",
                IMAGE_REL_LOONGARCH_SECTION => return "IMAGE_REL_LOONGARCH_SECTION",
                IMAGE_REL_LOONGARCH_SECREL => return "IMAGE_REL_LOONGARCH_SECREL",
                IMAGE_REL_LOONGARCH_B16 => return "IMAGE_REL_LOONGARCH_B16",
                IMAGE_REL_LOONGARCH_B21 => return "IMAGE_REL_LOONGARCH_B21",
                IMAGE_REL_LOONGARCH_B26 => return "IMAGE_REL_LOONGARCH_B26",
                else => return "IMAGE_REL_LOONGARCH_UNKNOWN",
            }
        },
        COFF_MACHINE_MIPS16, COFF_MACHINE_MIPSFPU => {
            switch (typ) {
                IMAGE_REL_MIPS_ABSOLUTE => return "IMAGE_REL_MIPS_ABSOLUTE",
                IMAGE_REL_MIPS_REFHALF => return "IMAGE_REL_MIPS_REFHALF",
                IMAGE_REL_MIPS_REFWORD => return "IMAGE_REL_MIPS_REFWORD",
                IMAGE_REL_MIPS_JMPADDR => return "IMAGE_REL_MIPS_JMPADDR",
                IMAGE_REL_MIPS_REFHI => return "IMAGE_REL_MIPS_REFHI",
                IMAGE_REL_MIPS_REFLO => return "IMAGE_REL_MIPS_REFLO",
                IMAGE_REL_MIPS_GPREL => return "IMAGE_REL_MIPS_GPREL",
                IMAGE_REL_MIPS_SECTION => return "IMAGE_REL_MIPS_SECTION",
                IMAGE_REL_MIPS_SECREL => return "IMAGE_REL_MIPS_SECREL",
                else => return "IMAGE_REL_MIPS_UNKNOWN",
            }
        },
        COFF_MACHINE_POWERPC => {
            switch (typ) {
                IMAGE_REL_PPC_ABSOLUTE => return "IMAGE_REL_PPC_ABSOLUTE",
                IMAGE_REL_PPC_ADDR64 => return "IMAGE_REL_PPC_ADDR64",
                IMAGE_REL_PPC_ADDR32 => return "IMAGE_REL_PPC_ADDR32",
                IMAGE_REL_PPC_ADDR24 => return "IMAGE_REL_PPC_ADDR24",
                IMAGE_REL_PPC_ADDR16 => return "IMAGE_REL_PPC_ADDR16",
                IMAGE_REL_PPC_ADDR14 => return "IMAGE_REL_PPC_ADDR14",
                IMAGE_REL_PPC_REL24 => return "IMAGE_REL_PPC_REL24",
                IMAGE_REL_PPC_REL14 => return "IMAGE_REL_PPC_REL14",
                IMAGE_REL_PPC_ADDR32NB => return "IMAGE_REL_PPC_ADDR32NB",
                IMAGE_REL_PPC_SECREL => return "IMAGE_REL_PPC_SECREL",
                IMAGE_REL_PPC_SECTION => return "IMAGE_REL_PPC_SECTION",
                else => return "IMAGE_REL_PPC_UNKNOWN",
            }
        },
        else => return "IMAGE_REL_UNKNOWN",
    }
}

/// Iterator over a COFF section's relocations, supporting `IMAGE_SCN_LNK_NRELOC_OVFL` extended counts.
pub struct CoffRelocationIterator {
    pub data: []const u8;
    pub count: usize;
    pub index: usize;

    pub static fn parse(bytes: []const u8, section: SectionTable): !CoffRelocationIterator {
        if (section.number_of_relocations == 0) {
            return CoffRelocationIterator{ data: "", count: 0, index: 0 };
        }
        let start: usize = @as(usize, section.pointer_to_relocations);
        let count: usize = @as(usize, section.number_of_relocations);

        if (section.number_of_relocations == 0xffff and (section.characteristics & IMAGE_SCN_LNK_NRELOC_OVFL) != 0) {
            if (start + SIZEOF_COFF_RELOCATION > bytes.len) return GoblinError.BufferTooShort;
            const actual_count = try preadU32(bytes, start, LE);
            if (actual_count == 0) return CoffRelocationIterator{ data: "", count: 0, index: 0 };
            start += SIZEOF_COFF_RELOCATION;
            count = @as(usize, actual_count) - 1;
        }

        const total = try checkedMul(count, SIZEOF_COFF_RELOCATION);
        const end = try checkedAdd(start, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        return CoffRelocationIterator{
            data: bytes[start..end],
            count: count,
            index: 0,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn next(*_): !(CoffRelocation?) {
        if (_.index >= _.count) return null;
        let off = _.index * SIZEOF_COFF_RELOCATION;
        const r = try CoffRelocation.parse(_.data, *off);
        _.index += 1;
        return r;
    }
}
