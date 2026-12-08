// CPU register metadata, DWARF register numbering, and canonical register lookups
// across x86, x86_64, ARM, ARM64, MIPS, PPC, and RISC-V.
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { Arch, CpuFamily } from "./types.cp";

/// Functional role of a CPU register in stack unwinding and crash reporting.
pub enum RegisterRole {
    general,
    instruction_pointer,
    stack_pointer,
    frame_pointer,
    link_register,
    flags,
    floating_point,
    vector,
    segment,
}

/// Static descriptor for a CPU register.
pub struct RegisterInfo {
    name: []const u8,
    dwarf_id: u16,
    size_bytes: u8,
    role: RegisterRole,

    pub static fn init(
        reg_name: []const u8,
        dwarf_num: u16,
        bytes: u8,
        reg_role: RegisterRole,
    ): RegisterInfo {
        return RegisterInfo {
            name: reg_name,
            dwarf_id: dwarf_num,
            size_bytes: bytes,
            role: reg_role,
        };
    }

    pub fn isSpecial(): bool {
        return _.role == RegisterRole.instruction_pointer
            || _.role == RegisterRole.stack_pointer
            || _.role == RegisterRole.frame_pointer
            || _.role == RegisterRole.link_register;
    }

    pub fn eql(other: RegisterInfo): bool {
        return _.dwarf_id == other.dwarf_id
            && _.size_bytes == other.size_bytes
            && _.role == other.role
            && std.mem.eql(u8, _.name, other.name);
    }
}

/// Canonical register value captured in a crash context.
pub struct RegisterValue {
    name: []const u8,
    value: u64,

    pub static fn init(reg_name: []const u8, val: u64): RegisterValue {
        return RegisterValue { name: reg_name, value: val };
    }

    pub fn formatHex(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(alloc, "0x{x}", .{ _.value });
    }
}

/// Lookup x86 (IA-32) register by DWARF register number.
pub fn x86RegisterByDwarf(dwarf_id: u16): RegisterInfo? {
    if (dwarf_id == 0) { return RegisterInfo.init("eax", 0, 4, RegisterRole.general); }
    if (dwarf_id == 1) { return RegisterInfo.init("ecx", 1, 4, RegisterRole.general); }
    if (dwarf_id == 2) { return RegisterInfo.init("edx", 2, 4, RegisterRole.general); }
    if (dwarf_id == 3) { return RegisterInfo.init("ebx", 3, 4, RegisterRole.general); }
    if (dwarf_id == 4) { return RegisterInfo.init("esp", 4, 4, RegisterRole.stack_pointer); }
    if (dwarf_id == 5) { return RegisterInfo.init("ebp", 5, 4, RegisterRole.frame_pointer); }
    if (dwarf_id == 6) { return RegisterInfo.init("esi", 6, 4, RegisterRole.general); }
    if (dwarf_id == 7) { return RegisterInfo.init("edi", 7, 4, RegisterRole.general); }
    if (dwarf_id == 8) { return RegisterInfo.init("eip", 8, 4, RegisterRole.instruction_pointer); }
    if (dwarf_id == 9) { return RegisterInfo.init("eflags", 9, 4, RegisterRole.flags); }
    if (dwarf_id == 40) { return RegisterInfo.init("es", 40, 2, RegisterRole.segment); }
    if (dwarf_id == 41) { return RegisterInfo.init("cs", 41, 2, RegisterRole.segment); }
    if (dwarf_id == 42) { return RegisterInfo.init("ss", 42, 2, RegisterRole.segment); }
    if (dwarf_id == 43) { return RegisterInfo.init("ds", 43, 2, RegisterRole.segment); }
    if (dwarf_id == 44) { return RegisterInfo.init("fs", 44, 2, RegisterRole.segment); }
    if (dwarf_id == 45) { return RegisterInfo.init("gs", 45, 2, RegisterRole.segment); }
    return null;
}

/// Lookup x86_64 (AMD64) register by DWARF register number (System V ABI).
pub fn x8664RegisterByDwarf(dwarf_id: u16): RegisterInfo? {
    if (dwarf_id == 0) { return RegisterInfo.init("rax", 0, 8, RegisterRole.general); }
    if (dwarf_id == 1) { return RegisterInfo.init("rdx", 1, 8, RegisterRole.general); }
    if (dwarf_id == 2) { return RegisterInfo.init("rcx", 2, 8, RegisterRole.general); }
    if (dwarf_id == 3) { return RegisterInfo.init("rbx", 3, 8, RegisterRole.general); }
    if (dwarf_id == 4) { return RegisterInfo.init("rsi", 4, 8, RegisterRole.general); }
    if (dwarf_id == 5) { return RegisterInfo.init("rdi", 5, 8, RegisterRole.general); }
    if (dwarf_id == 6) { return RegisterInfo.init("rbp", 6, 8, RegisterRole.frame_pointer); }
    if (dwarf_id == 7) { return RegisterInfo.init("rsp", 7, 8, RegisterRole.stack_pointer); }
    if (dwarf_id == 8) { return RegisterInfo.init("r8", 8, 8, RegisterRole.general); }
    if (dwarf_id == 9) { return RegisterInfo.init("r9", 9, 8, RegisterRole.general); }
    if (dwarf_id == 10) { return RegisterInfo.init("r10", 10, 8, RegisterRole.general); }
    if (dwarf_id == 11) { return RegisterInfo.init("r11", 11, 8, RegisterRole.general); }
    if (dwarf_id == 12) { return RegisterInfo.init("r12", 12, 8, RegisterRole.general); }
    if (dwarf_id == 13) { return RegisterInfo.init("r13", 13, 8, RegisterRole.general); }
    if (dwarf_id == 14) { return RegisterInfo.init("r14", 14, 8, RegisterRole.general); }
    if (dwarf_id == 15) { return RegisterInfo.init("r15", 15, 8, RegisterRole.general); }
    if (dwarf_id == 16) { return RegisterInfo.init("rip", 16, 8, RegisterRole.instruction_pointer); }
    if (dwarf_id == 49) { return RegisterInfo.init("rflags", 49, 8, RegisterRole.flags); }
    return null;
}

/// Lookup ARM32 register by DWARF register number.
pub fn arm32RegisterByDwarf(dwarf_id: u16): RegisterInfo? {
    if (dwarf_id == 0) { return RegisterInfo.init("r0", 0, 4, RegisterRole.general); }
    if (dwarf_id == 1) { return RegisterInfo.init("r1", 1, 4, RegisterRole.general); }
    if (dwarf_id == 2) { return RegisterInfo.init("r2", 2, 4, RegisterRole.general); }
    if (dwarf_id == 3) { return RegisterInfo.init("r3", 3, 4, RegisterRole.general); }
    if (dwarf_id == 4) { return RegisterInfo.init("r4", 4, 4, RegisterRole.general); }
    if (dwarf_id == 5) { return RegisterInfo.init("r5", 5, 4, RegisterRole.general); }
    if (dwarf_id == 6) { return RegisterInfo.init("r6", 6, 4, RegisterRole.general); }
    if (dwarf_id == 7) { return RegisterInfo.init("r7", 7, 4, RegisterRole.frame_pointer); }
    if (dwarf_id == 8) { return RegisterInfo.init("r8", 8, 4, RegisterRole.general); }
    if (dwarf_id == 9) { return RegisterInfo.init("r9", 9, 4, RegisterRole.general); }
    if (dwarf_id == 10) { return RegisterInfo.init("r10", 10, 4, RegisterRole.general); }
    if (dwarf_id == 11) { return RegisterInfo.init("fp", 11, 4, RegisterRole.frame_pointer); }
    if (dwarf_id == 12) { return RegisterInfo.init("ip", 12, 4, RegisterRole.general); }
    if (dwarf_id == 13) { return RegisterInfo.init("sp", 13, 4, RegisterRole.stack_pointer); }
    if (dwarf_id == 14) { return RegisterInfo.init("lr", 14, 4, RegisterRole.link_register); }
    if (dwarf_id == 15) { return RegisterInfo.init("pc", 15, 4, RegisterRole.instruction_pointer); }
    if (dwarf_id == 128) { return RegisterInfo.init("cpsr", 128, 4, RegisterRole.flags); }
    return null;
}

/// Lookup ARM64 (AArch64) register by DWARF register number.
pub fn arm64RegisterByDwarf(dwarf_id: u16): RegisterInfo? {
    if (dwarf_id == 0) { return RegisterInfo.init("x0", 0, 8, RegisterRole.general); }
    if (dwarf_id == 1) { return RegisterInfo.init("x1", 1, 8, RegisterRole.general); }
    if (dwarf_id == 2) { return RegisterInfo.init("x2", 2, 8, RegisterRole.general); }
    if (dwarf_id == 3) { return RegisterInfo.init("x3", 3, 8, RegisterRole.general); }
    if (dwarf_id == 4) { return RegisterInfo.init("x4", 4, 8, RegisterRole.general); }
    if (dwarf_id == 5) { return RegisterInfo.init("x5", 5, 8, RegisterRole.general); }
    if (dwarf_id == 6) { return RegisterInfo.init("x6", 6, 8, RegisterRole.general); }
    if (dwarf_id == 7) { return RegisterInfo.init("x7", 7, 8, RegisterRole.general); }
    if (dwarf_id == 8) { return RegisterInfo.init("x8", 8, 8, RegisterRole.general); }
    if (dwarf_id == 9) { return RegisterInfo.init("x9", 9, 8, RegisterRole.general); }
    if (dwarf_id == 10) { return RegisterInfo.init("x10", 10, 8, RegisterRole.general); }
    if (dwarf_id == 11) { return RegisterInfo.init("x11", 11, 8, RegisterRole.general); }
    if (dwarf_id == 12) { return RegisterInfo.init("x12", 12, 8, RegisterRole.general); }
    if (dwarf_id == 13) { return RegisterInfo.init("x13", 13, 8, RegisterRole.general); }
    if (dwarf_id == 14) { return RegisterInfo.init("x14", 14, 8, RegisterRole.general); }
    if (dwarf_id == 15) { return RegisterInfo.init("x15", 15, 8, RegisterRole.general); }
    if (dwarf_id == 16) { return RegisterInfo.init("x16", 16, 8, RegisterRole.general); }
    if (dwarf_id == 17) { return RegisterInfo.init("x17", 17, 8, RegisterRole.general); }
    if (dwarf_id == 18) { return RegisterInfo.init("x18", 18, 8, RegisterRole.general); }
    if (dwarf_id == 19) { return RegisterInfo.init("x19", 19, 8, RegisterRole.general); }
    if (dwarf_id == 20) { return RegisterInfo.init("x20", 20, 8, RegisterRole.general); }
    if (dwarf_id == 21) { return RegisterInfo.init("x21", 21, 8, RegisterRole.general); }
    if (dwarf_id == 22) { return RegisterInfo.init("x22", 22, 8, RegisterRole.general); }
    if (dwarf_id == 23) { return RegisterInfo.init("x23", 23, 8, RegisterRole.general); }
    if (dwarf_id == 24) { return RegisterInfo.init("x24", 24, 8, RegisterRole.general); }
    if (dwarf_id == 25) { return RegisterInfo.init("x25", 25, 8, RegisterRole.general); }
    if (dwarf_id == 26) { return RegisterInfo.init("x26", 26, 8, RegisterRole.general); }
    if (dwarf_id == 27) { return RegisterInfo.init("x27", 27, 8, RegisterRole.general); }
    if (dwarf_id == 28) { return RegisterInfo.init("x28", 28, 8, RegisterRole.general); }
    if (dwarf_id == 29) { return RegisterInfo.init("fp", 29, 8, RegisterRole.frame_pointer); }
    if (dwarf_id == 30) { return RegisterInfo.init("lr", 30, 8, RegisterRole.link_register); }
    if (dwarf_id == 31) { return RegisterInfo.init("sp", 31, 8, RegisterRole.stack_pointer); }
    if (dwarf_id == 32) { return RegisterInfo.init("pc", 32, 8, RegisterRole.instruction_pointer); }
    if (dwarf_id == 33) { return RegisterInfo.init("cpsr", 33, 4, RegisterRole.flags); }
    return null;
}

/// Lookup RISC-V register by DWARF register number.
pub fn riscvRegisterByDwarf(dwarf_id: u16, size_bytes: u8): RegisterInfo? {
    if (dwarf_id == 0) { return RegisterInfo.init("zero", 0, size_bytes, RegisterRole.general); }
    if (dwarf_id == 1) { return RegisterInfo.init("ra", 1, size_bytes, RegisterRole.link_register); }
    if (dwarf_id == 2) { return RegisterInfo.init("sp", 2, size_bytes, RegisterRole.stack_pointer); }
    if (dwarf_id == 3) { return RegisterInfo.init("gp", 3, size_bytes, RegisterRole.general); }
    if (dwarf_id == 4) { return RegisterInfo.init("tp", 4, size_bytes, RegisterRole.general); }
    if (dwarf_id == 5) { return RegisterInfo.init("t0", 5, size_bytes, RegisterRole.general); }
    if (dwarf_id == 6) { return RegisterInfo.init("t1", 6, size_bytes, RegisterRole.general); }
    if (dwarf_id == 7) { return RegisterInfo.init("t2", 7, size_bytes, RegisterRole.general); }
    if (dwarf_id == 8) { return RegisterInfo.init("s0", 8, size_bytes, RegisterRole.frame_pointer); }
    if (dwarf_id == 9) { return RegisterInfo.init("s1", 9, size_bytes, RegisterRole.general); }
    if (dwarf_id == 10) { return RegisterInfo.init("a0", 10, size_bytes, RegisterRole.general); }
    if (dwarf_id == 11) { return RegisterInfo.init("a1", 11, size_bytes, RegisterRole.general); }
    if (dwarf_id == 12) { return RegisterInfo.init("a2", 12, size_bytes, RegisterRole.general); }
    if (dwarf_id == 13) { return RegisterInfo.init("a3", 13, size_bytes, RegisterRole.general); }
    if (dwarf_id == 14) { return RegisterInfo.init("a4", 14, size_bytes, RegisterRole.general); }
    if (dwarf_id == 15) { return RegisterInfo.init("a5", 15, size_bytes, RegisterRole.general); }
    if (dwarf_id == 16) { return RegisterInfo.init("a6", 16, size_bytes, RegisterRole.general); }
    if (dwarf_id == 17) { return RegisterInfo.init("a7", 17, size_bytes, RegisterRole.general); }
    if (dwarf_id == 32) { return RegisterInfo.init("pc", 32, size_bytes, RegisterRole.instruction_pointer); }
    return null;
}

/// Lookup a register descriptor by architecture and DWARF register ID.
pub fn registerByDwarfId(arch: Arch, dwarf_id: u16): RegisterInfo? {
    const fam = arch.cpuFamily();
    if (fam == CpuFamily.intel32) { return x86RegisterByDwarf(dwarf_id); }
    if (fam == CpuFamily.intel64) { return x8664RegisterByDwarf(dwarf_id); }
    if (fam == CpuFamily.arm32) { return arm32RegisterByDwarf(dwarf_id); }
    if (fam == CpuFamily.arm64) { return arm64RegisterByDwarf(dwarf_id); }
    if (fam == CpuFamily.riscv32) { return riscvRegisterByDwarf(dwarf_id, 4); }
    if (fam == CpuFamily.riscv64) { return riscvRegisterByDwarf(dwarf_id, 8); }
    return null;
}

/// Lookup a register's DWARF ID by architecture and canonical or alias name (case-insensitive).
pub fn registerByName(arch: Arch, reg_name: []const u8): RegisterInfo? {
    const fam = arch.cpuFamily();
    if (fam == CpuFamily.intel32) {
        let id: u16 = 0;
        while (id <= 45) {
            if (info := x86RegisterByDwarf(id)) {
                if (eqIgnoreCase(info.name, reg_name)) {
                    return info;
                }
            }
            id += 1;
        }
        return null;
    }
    if (fam == CpuFamily.intel64) {
        let id: u16 = 0;
        while (id <= 49) {
            if (info := x8664RegisterByDwarf(id)) {
                if (eqIgnoreCase(info.name, reg_name)) {
                    return info;
                }
            }
            id += 1;
        }
        return null;
    }
    if (fam == CpuFamily.arm32) {
        if (eqIgnoreCase(reg_name, "r11")) { return arm32RegisterByDwarf(11); }
        if (eqIgnoreCase(reg_name, "r12")) { return arm32RegisterByDwarf(12); }
        if (eqIgnoreCase(reg_name, "r13")) { return arm32RegisterByDwarf(13); }
        if (eqIgnoreCase(reg_name, "r14")) { return arm32RegisterByDwarf(14); }
        if (eqIgnoreCase(reg_name, "r15")) { return arm32RegisterByDwarf(15); }
        let id: u16 = 0;
        while (id <= 128) {
            if (info := arm32RegisterByDwarf(id)) {
                if (eqIgnoreCase(info.name, reg_name)) {
                    return info;
                }
            }
            id += 1;
        }
        return null;
    }
    if (fam == CpuFamily.arm64) {
        if (eqIgnoreCase(reg_name, "x29")) { return arm64RegisterByDwarf(29); }
        if (eqIgnoreCase(reg_name, "x30")) { return arm64RegisterByDwarf(30); }
        if (eqIgnoreCase(reg_name, "x31")) { return arm64RegisterByDwarf(31); }
        let id: u16 = 0;
        while (id <= 33) {
            if (info := arm64RegisterByDwarf(id)) {
                if (eqIgnoreCase(info.name, reg_name)) {
                    return info;
                }
            }
            id += 1;
        }
        return null;
    }
    if (fam == CpuFamily.riscv32 || fam == CpuFamily.riscv64) {
        const sz: u8 = if (fam == CpuFamily.riscv32) 4 else 8;
        if (eqIgnoreCase(reg_name, "fp")) { return riscvRegisterByDwarf(8, sz); }
        let id: u16 = 0;
        while (id <= 32) {
            if (info := riscvRegisterByDwarf(id, sz)) {
                if (eqIgnoreCase(info.name, reg_name)) {
                    return info;
                }
            }
            id += 1;
        }
        return null;
    }
    return null;
}

/// Returns the canonical stack pointer register name for `arch`.
pub fn spRegisterName(arch: Arch): ([]const u8)? {
    const fam = arch.cpuFamily();
    if (fam == CpuFamily.intel32) { return "esp"; }
    if (fam == CpuFamily.intel64) { return "rsp"; }
    if (fam == CpuFamily.arm32 || fam == CpuFamily.arm64
        || fam == CpuFamily.riscv32 || fam == CpuFamily.riscv64)
    {
        return "sp";
    }
    if (fam == CpuFamily.mips32 || fam == CpuFamily.mips64) { return "sp"; }
    if (fam == CpuFamily.ppc32 || fam == CpuFamily.ppc64) { return "r1"; }
    return null;
}

/// Returns the canonical frame pointer register name for `arch`.
pub fn fpRegisterName(arch: Arch): ([]const u8)? {
    const fam = arch.cpuFamily();
    if (fam == CpuFamily.intel32) { return "ebp"; }
    if (fam == CpuFamily.intel64) { return "rbp"; }
    if (fam == CpuFamily.arm32 || fam == CpuFamily.arm64) { return "fp"; }
    if (fam == CpuFamily.riscv32 || fam == CpuFamily.riscv64) { return "s0"; }
    if (fam == CpuFamily.mips32 || fam == CpuFamily.mips64) { return "fp"; }
    return null;
}

/// Returns the canonical link register name for `arch` (if the ISA has one).
pub fn lrRegisterName(arch: Arch): ([]const u8)? {
    const fam = arch.cpuFamily();
    if (fam == CpuFamily.arm32 || fam == CpuFamily.arm64 || fam == CpuFamily.ppc32 || fam == CpuFamily.ppc64) {
        return "lr";
    }
    if (fam == CpuFamily.riscv32 || fam == CpuFamily.riscv64 || fam == CpuFamily.mips32 || fam == CpuFamily.mips64) {
        return "ra";
    }
    return null;
}

/// Compact register bank storing up to 32 named register values for crash frame inspection.
pub struct RegisterSet {
    arch: Arch,
    entries: [32]RegisterValue,
    count: usize,

    pub static fn init(arch: Arch): RegisterSet {
        return RegisterSet {
            arch: arch,
            entries: std.mem.zeroes([32]RegisterValue),
            count: 0,
        };
    }

    pub fn set(*_, reg_name: []const u8, val: u64): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (eqIgnoreCase(_.entries[i].name, reg_name)) {
                _.entries[i].value = val;
                return true;
            }
            i += 1;
        }
        if (_.count >= 32) {
            return false;
        }
        _.entries[_.count] = RegisterValue.init(reg_name, val);
        _.count += 1;
        return true;
    }

    pub fn get(reg_name: []const u8): u64? {
        let i: usize = 0;
        while (i < _.count) {
            if (eqIgnoreCase(_.entries[i].name, reg_name)) {
                return _.entries[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn ipValue(): u64? {
        if (ip_name := _.arch.cpuFamily().ipRegisterName()) {
            return _.get(ip_name);
        }
        return null;
    }

    pub fn spValue(): u64? {
        if (sp_name := spRegisterName(_.arch)) {
            return _.get(sp_name);
        }
        return null;
    }

    pub fn len(): usize {
        return _.count;
    }
}
