// goblin/src/mach/thread_state.cp — Mach-O LC_THREAD / LC_UNIXTHREAD CPU Register State Parsers

import { GoblinError } from "../error.cp";
import { Endian, greadU32, greadU64, checkedAdd } from "../container.cp";
import { X86_THREAD_STATE32, X86_THREAD_STATE64, ARM_THREAD_STATE, ARM_THREAD_STATE64 } from "./chained_fixups.cp";

/// x86 32-bit Mach-O thread register state (16 x u32 = 64 bytes).
pub struct MachX86ThreadState32 {
    pub eax: u32;
    pub ebx: u32;
    pub ecx: u32;
    pub edx: u32;
    pub edi: u32;
    pub esi: u32;
    pub ebp: u32;
    pub esp: u32;
    pub ss: u32;
    pub eflags: u32;
    pub eip: u32;
    pub cs: u32;
    pub ds: u32;
    pub es: u32;
    pub fs: u32;
    pub gs: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !MachX86ThreadState32 {
        const end = try checkedAdd(offset.*, 64);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const eax = try greadU32(bytes, offset, endian);
        const ebx = try greadU32(bytes, offset, endian);
        const ecx = try greadU32(bytes, offset, endian);
        const edx = try greadU32(bytes, offset, endian);
        const edi = try greadU32(bytes, offset, endian);
        const esi = try greadU32(bytes, offset, endian);
        const ebp = try greadU32(bytes, offset, endian);
        const esp = try greadU32(bytes, offset, endian);
        const ss = try greadU32(bytes, offset, endian);
        const eflags = try greadU32(bytes, offset, endian);
        const eip = try greadU32(bytes, offset, endian);
        const cs = try greadU32(bytes, offset, endian);
        const ds = try greadU32(bytes, offset, endian);
        const es = try greadU32(bytes, offset, endian);
        const fs = try greadU32(bytes, offset, endian);
        const gs = try greadU32(bytes, offset, endian);
        return MachX86ThreadState32{
            eax: eax, ebx: ebx, ecx: ecx, edx: edx, edi: edi, esi: esi,
            ebp: ebp, esp: esp, ss: ss, eflags: eflags, eip: eip, cs: cs,
            ds: ds, es: es, fs: fs, gs: gs,
        };
    }
}

/// x86_64 Mach-O thread register state (21 x u64 = 168 bytes).
pub struct MachX86ThreadState64 {
    pub rax: u64;
    pub rbx: u64;
    pub rcx: u64;
    pub rdx: u64;
    pub rdi: u64;
    pub rsi: u64;
    pub rbp: u64;
    pub rsp: u64;
    pub r8: u64;
    pub r9: u64;
    pub r10: u64;
    pub r11: u64;
    pub r12: u64;
    pub r13: u64;
    pub r14: u64;
    pub r15: u64;
    pub rip: u64;
    pub rflags: u64;
    pub cs: u64;
    pub fs: u64;
    pub gs: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !MachX86ThreadState64 {
        const end = try checkedAdd(offset.*, 168);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const rax = try greadU64(bytes, offset, endian);
        const rbx = try greadU64(bytes, offset, endian);
        const rcx = try greadU64(bytes, offset, endian);
        const rdx = try greadU64(bytes, offset, endian);
        const rdi = try greadU64(bytes, offset, endian);
        const rsi = try greadU64(bytes, offset, endian);
        const rbp = try greadU64(bytes, offset, endian);
        const rsp = try greadU64(bytes, offset, endian);
        const r8 = try greadU64(bytes, offset, endian);
        const r9 = try greadU64(bytes, offset, endian);
        const r10 = try greadU64(bytes, offset, endian);
        const r11 = try greadU64(bytes, offset, endian);
        const r12 = try greadU64(bytes, offset, endian);
        const r13 = try greadU64(bytes, offset, endian);
        const r14 = try greadU64(bytes, offset, endian);
        const r15 = try greadU64(bytes, offset, endian);
        const rip = try greadU64(bytes, offset, endian);
        const rflags = try greadU64(bytes, offset, endian);
        const cs = try greadU64(bytes, offset, endian);
        const fs = try greadU64(bytes, offset, endian);
        const gs = try greadU64(bytes, offset, endian);
        return MachX86ThreadState64{
            rax: rax, rbx: rbx, rcx: rcx, rdx: rdx, rdi: rdi, rsi: rsi,
            rbp: rbp, rsp: rsp, r8: r8, r9: r9, r10: r10, r11: r11,
            r12: r12, r13: r13, r14: r14, r15: r15, rip: rip, rflags: rflags,
            cs: cs, fs: fs, gs: gs,
        };
    }
}

/// ARM64 Mach-O thread register state (272 bytes).
pub struct MachArmThreadState64 {
    pub x: [29]u64;
    pub fp: u64;
    pub lr: u64;
    pub sp: u64;
    pub pc: u64;
    pub cpsr: u32;
    pub pad: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !MachArmThreadState64 {
        const end = try checkedAdd(offset.*, 272);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let x: [29]u64 = [0; 29];
        let i: usize = 0;
        while (i < 29) {
            x[i] = try greadU64(bytes, offset, endian);
            i += 1;
        }
        const fp = try greadU64(bytes, offset, endian);
        const lr = try greadU64(bytes, offset, endian);
        const sp = try greadU64(bytes, offset, endian);
        const pc = try greadU64(bytes, offset, endian);
        const cpsr = try greadU32(bytes, offset, endian);
        const pad = try greadU32(bytes, offset, endian);
        return MachArmThreadState64{
            x: x, fp: fp, lr: lr, sp: sp, pc: pc, cpsr: cpsr, pad: pad,
        };
    }
}

pub union(enum) MachThreadState {
    X86_32: MachX86ThreadState32,
    X86_64: MachX86ThreadState64,
    Arm64: MachArmThreadState64,
    Unknown: u32,
}

/// Parses a Mach-O thread state block starting at the flavor/count header.
pub fn parseMachThreadState(bytes: []const u8, offset: usize, endian: Endian): !MachThreadState {
    if (offset + 8 > bytes.len) return GoblinError.BufferTooShort;
    let cur: usize = offset + 0;
    const flavor = try greadU32(bytes, *cur, endian);
    * = try greadU32(bytes, *cur, endian); // count
    switch (flavor) {
        X86_THREAD_STATE32 => return MachThreadState{ X86_32: try MachX86ThreadState32.parse(bytes, *cur, endian) },
        X86_THREAD_STATE64 => return MachThreadState{ X86_64: try MachX86ThreadState64.parse(bytes, *cur, endian) },
        ARM_THREAD_STATE64 => return MachThreadState{ Arm64: try MachArmThreadState64.parse(bytes, *cur, endian) },
        else => return MachThreadState{ Unknown: flavor },
    }
}
