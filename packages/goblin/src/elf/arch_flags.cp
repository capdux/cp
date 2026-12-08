// goblin/src/elf/arch_flags.cp — ELF Architecture Flags, Arch Dynamic Tags, and EABI Build Attributes

import { GoblinError } from "../error.cp";
import { Endian, greadU8, greadU32, greadUleb128, preadCStr, checkedAdd } from "../container.cp";

// ARM e_flags
pub const EF_ARM_RELEXEC: u32 = 0x01;
pub const EF_ARM_HASENTRY: u32 = 0x02;
pub const EF_ARM_INTERWORK: u32 = 0x04;
pub const EF_ARM_APCS_26: u32 = 0x08;
pub const EF_ARM_APCS_FLOAT: u32 = 0x10;
pub const EF_ARM_PIC: u32 = 0x20;
pub const EF_ARM_ALIGN8: u32 = 0x40;
pub const EF_ARM_NEW_ABI: u32 = 0x80;
pub const EF_ARM_OLD_ABI: u32 = 0x100;
pub const EF_ARM_ABI_FLOAT_SOFT: u32 = 0x200;
pub const EF_ARM_ABI_FLOAT_HARD: u32 = 0x400;
pub const EF_ARM_EABIMASK: u32 = 0xff00_0000;
pub const EF_ARM_EABI_VER1: u32 = 0x0100_0000;
pub const EF_ARM_EABI_VER2: u32 = 0x0200_0000;
pub const EF_ARM_EABI_VER3: u32 = 0x0300_0000;
pub const EF_ARM_EABI_VER4: u32 = 0x0400_0000;
pub const EF_ARM_EABI_VER5: u32 = 0x0500_0000;

// RISC-V e_flags
pub const EF_RISCV_RVC: u32 = 0x0001;
pub const EF_RISCV_FLOAT_ABI: u32 = 0x0006;
pub const EF_RISCV_FLOAT_ABI_SOFT: u32 = 0x0000;
pub const EF_RISCV_FLOAT_ABI_SINGLE: u32 = 0x0002;
pub const EF_RISCV_FLOAT_ABI_DOUBLE: u32 = 0x0004;
pub const EF_RISCV_FLOAT_ABI_QUAD: u32 = 0x0006;
pub const EF_RISCV_RVE: u32 = 0x0008;
pub const EF_RISCV_TSO: u32 = 0x0010;

// MIPS e_flags
pub const EF_MIPS_NOREORDER: u32 = 0x0000_0001;
pub const EF_MIPS_PIC: u32 = 0x0000_0002;
pub const EF_MIPS_CPIC: u32 = 0x0000_0004;
pub const EF_MIPS_ABI2: u32 = 0x0000_0020;
pub const EF_MIPS_32BITMODE: u32 = 0x0000_0100;
pub const EF_MIPS_FP64: u32 = 0x0000_0200;
pub const EF_MIPS_NAN2008: u32 = 0x0000_0400;
pub const EF_MIPS_ABI_O32: u32 = 0x0000_1000;
pub const EF_MIPS_ABI_O64: u32 = 0x0000_2000;
pub const EF_MIPS_ABI_EABI32: u32 = 0x0000_3000;
pub const EF_MIPS_ABI_EABI64: u32 = 0x0000_4000;
pub const EF_MIPS_ARCH_1: u32 = 0x0000_0000;
pub const EF_MIPS_ARCH_2: u32 = 0x1000_0000;
pub const EF_MIPS_ARCH_3: u32 = 0x2000_0000;
pub const EF_MIPS_ARCH_4: u32 = 0x3000_0000;
pub const EF_MIPS_ARCH_5: u32 = 0x4000_0000;
pub const EF_MIPS_ARCH_32: u32 = 0x5000_0000;
pub const EF_MIPS_ARCH_64: u32 = 0x6000_0000;
pub const EF_MIPS_ARCH_32R2: u32 = 0x7000_0000;
pub const EF_MIPS_ARCH_64R2: u32 = 0x8000_0000;
pub const EF_MIPS_ARCH_32R6: u32 = 0x9000_0000;
pub const EF_MIPS_ARCH_64R6: u32 = 0xa000_0000;

// LoongArch e_flags
pub const EF_LARCH_ABI_SOFT_FLOAT: u32 = 0x01;
pub const EF_LARCH_ABI_SINGLE_FLOAT: u32 = 0x02;
pub const EF_LARCH_ABI_DOUBLE_FLOAT: u32 = 0x03;
pub const EF_LARCH_ABI_MODIFIER_MASK: u32 = 0x07;
pub const EF_LARCH_OBJABI_V1: u32 = 0x40;

// Architecture-specific dynamic tags
pub const DT_MIPS_RLD_VERSION: u64 = 0x7000_0001;
pub const DT_MIPS_TIME_STAMP: u64 = 0x7000_0002;
pub const DT_MIPS_ICHECKSUM: u64 = 0x7000_0003;
pub const DT_MIPS_IVERSION: u64 = 0x7000_0004;
pub const DT_MIPS_FLAGS: u64 = 0x7000_0005;
pub const DT_MIPS_BASE_ADDRESS: u64 = 0x7000_0006;
pub const DT_MIPS_LOCAL_GOTNO: u64 = 0x7000_000a;
pub const DT_MIPS_SYMTABNO: u64 = 0x7000_0011;
pub const DT_MIPS_UNREFEXTNO: u64 = 0x7000_0012;
pub const DT_MIPS_GOTSYM: u64 = 0x7000_0013;
pub const DT_MIPS_RLD_MAP: u64 = 0x7000_0016;
pub const DT_MIPS_PLTGOT: u64 = 0x7000_0032;
pub const DT_AARCH64_BTI_PLT: u64 = 0x7000_0001;
pub const DT_AARCH64_PAC_PLT: u64 = 0x7000_0003;
pub const DT_AARCH64_VARIANT_PCS: u64 = 0x7000_0005;
pub const DT_PPC_GOT: u64 = 0x7000_0000;
pub const DT_PPC_OPT: u64 = 0x7000_0001;
pub const DT_PPC64_GLINK: u64 = 0x7000_0000;
pub const DT_PPC64_OPD: u64 = 0x7000_0001;
pub const DT_PPC64_OPDSZ: u64 = 0x7000_0002;
pub const DT_PPC64_OPT: u64 = 0x7000_0003;
pub const DT_RISCV_VARIANT_CC: u64 = 0x7000_0001;

// EABI Build Attributes format version ('A')
pub const EABI_ATTR_FORMAT_VERSION: u8 = 'A';
pub const EABI_TAG_FILE: u8 = 1;
pub const EABI_TAG_SECTION: u8 = 2;
pub const EABI_TAG_SYMBOL: u8 = 3;

// Common ARM / RISC-V Build Attribute tags
pub const TAG_CPU_RAW_NAME: u64 = 4;
pub const TAG_CPU_NAME: u64 = 5;
pub const TAG_CPU_ARCH: u64 = 6;
pub const TAG_CPU_ARCH_PROFILE: u64 = 7;
pub const TAG_ARM_ISA_USE: u64 = 8;
pub const TAG_THUMB_ISA_USE: u64 = 9;
pub const TAG_FP_ARCH: u64 = 10;
pub const TAG_ABI_PCS_WCHAR_T: u64 = 18;
pub const TAG_ABI_FP_DENORMAL: u64 = 20;
pub const TAG_ABI_FP_ROUNDING: u64 = 21;
pub const TAG_ABI_FP_EXCEPTIONS: u64 = 22;
pub const TAG_ABI_ALIGN_NEEDED: u64 = 24;
pub const TAG_ABI_ENUM_SIZE: u64 = 26;
pub const TAG_ABI_VFP_ARGS: u64 = 28;
pub const TAG_RISCV_STACK_ALIGN: u64 = 4;
pub const TAG_RISCV_ARCH: u64 = 5;
pub const TAG_RISCV_UNALIGNED_ACCESS: u64 = 6;
pub const TAG_RISCV_PRIV_SPEC: u64 = 8;
pub const TAG_RISCV_PRIV_SPEC_MINOR: u64 = 10;
pub const TAG_RISCV_PRIV_SPEC_REVISION: u64 = 12;

pub union(enum) ElfAttrValue {
    Uleb: u64,
    String: []const u8,
}

pub struct ElfBuildAttribute {
    pub tag: u64;
    pub value: ElfAttrValue;
}

/// Parsed `.ARM.attributes` / `.riscv.attributes` vendor subsection.
pub struct ElfBuildAttributes {
    pub vendor_name: []const u8;
    pub attributes: std.ArrayListUnmanaged(ElfBuildAttribute);
    pub allocator: std.mem.Allocator;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        endian: Endian,
    ): !ElfBuildAttributes {
        if (bytes.len < 6) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const ver = try greadU8(bytes, *off);
        if (ver != EABI_ATTR_FORMAT_VERSION) return GoblinError.BadMagic;

        const sec_len: usize = @as(usize, try greadU32(bytes, *off, endian));
        if (sec_len < 5 or 1 + sec_len > bytes.len) return GoblinError.Malformed;
        const sec_end = 1 + sec_len;

        const vendor = try preadCStr(bytes[off..sec_end], 0);
        off += vendor.len + 1;

        let attrs = std.ArrayListUnmanaged(ElfBuildAttribute).empty;
        errdefer attrs.deinit(allocator);

        if (off + 5 <= sec_end) {
            const sub_tag = try greadU8(bytes, *off);
            const sub_len: usize = @as(usize, try greadU32(bytes, *off, endian));
            * = sub_tag;
            const sub_end = if (off + sub_len - 5 <= sec_end) off + sub_len - 5 else sec_end;
            while (off < sub_end) {
                const tag = try greadUleb128(bytes, *off);
                // Per EABI spec: odd tags (except special cases) or tag 4/5 (CPU name/arch string) are NUL-terminated strings
                const is_str = (tag == TAG_CPU_RAW_NAME or tag == TAG_CPU_NAME or (tag > 32 and (tag & 1) == 1));
                if (is_str) {
                    const s = preadCStr(bytes[off..sub_end], 0) catch break;
                    off += s.len + 1;
                    attrs.append(allocator, ElfBuildAttribute{
                        tag: tag,
                        value: ElfAttrValue{ String: s },
                    }) catch return GoblinError.OutOfMemory;
                } else {
                    const v = try greadUleb128(bytes, *off);
                    attrs.append(allocator, ElfBuildAttribute{
                        tag: tag,
                        value: ElfAttrValue{ Uleb: v },
                    }) catch return GoblinError.OutOfMemory;
                }
            }
        }

        return ElfBuildAttributes{
            vendor_name: vendor,
            attributes: attrs,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.attributes.deinit(_.allocator);
    }
}

pub fn riscvFloatAbiStr(flags: u32): []const u8 {
    switch (flags & EF_RISCV_FLOAT_ABI) {
        EF_RISCV_FLOAT_ABI_SOFT => return "soft-float",
        EF_RISCV_FLOAT_ABI_SINGLE => return "single-float",
        EF_RISCV_FLOAT_ABI_DOUBLE => return "double-float",
        EF_RISCV_FLOAT_ABI_QUAD => return "quad-float",
        else => return "unknown",
    }
}

pub fn armEabiVersion(flags: u32): u8 {
    return @truncate((flags & EF_ARM_EABIMASK) >> 24);
}
