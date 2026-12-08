// goblin/src/elf/core_regs.cp — ELF Core Dump NT_PRSTATUS, NT_PRPSINFO, and Register Set Parsers

import { GoblinError } from "../error.cp";
import { Endian, greadU8, greadI16, greadU16, greadI32, greadU32, greadI64, greadU64, greadSlice, checkedAdd } from "../container.cp";

pub struct TimeVal64 {
    pub tv_sec: i64;
    pub tv_usec: i64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !TimeVal64 {
        const tv_sec = try greadI64(bytes, offset, endian);
        const tv_usec = try greadI64(bytes, offset, endian);
        return TimeVal64{ tv_sec: tv_sec, tv_usec: tv_usec };
    }
}

pub struct ElfSigInfo {
    pub si_signo: i32;
    pub si_code: i32;
    pub si_errno: i32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !ElfSigInfo {
        const si_signo = try greadI32(bytes, offset, endian);
        const si_code = try greadI32(bytes, offset, endian);
        const si_errno = try greadI32(bytes, offset, endian);
        return ElfSigInfo{ si_signo: si_signo, si_code: si_code, si_errno: si_errno };
    }
}

/// Linux x86_64 `user_regs_struct` (27 x u64 = 216 bytes).
pub struct UserRegsX86_64 {
    pub r15: u64;
    pub r14: u64;
    pub r13: u64;
    pub r12: u64;
    pub rbp: u64;
    pub rbx: u64;
    pub r11: u64;
    pub r10: u64;
    pub r9: u64;
    pub r8: u64;
    pub rax: u64;
    pub rcx: u64;
    pub rdx: u64;
    pub rsi: u64;
    pub rdi: u64;
    pub orig_rax: u64;
    pub rip: u64;
    pub cs: u64;
    pub eflags: u64;
    pub rsp: u64;
    pub ss: u64;
    pub fs_base: u64;
    pub gs_base: u64;
    pub ds: u64;
    pub es: u64;
    pub fs: u64;
    pub gs: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !UserRegsX86_64 {
        const end = try checkedAdd(offset.*, 216);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const r15 = try greadU64(bytes, offset, endian);
        const r14 = try greadU64(bytes, offset, endian);
        const r13 = try greadU64(bytes, offset, endian);
        const r12 = try greadU64(bytes, offset, endian);
        const rbp = try greadU64(bytes, offset, endian);
        const rbx = try greadU64(bytes, offset, endian);
        const r11 = try greadU64(bytes, offset, endian);
        const r10 = try greadU64(bytes, offset, endian);
        const r9 = try greadU64(bytes, offset, endian);
        const r8 = try greadU64(bytes, offset, endian);
        const rax = try greadU64(bytes, offset, endian);
        const rcx = try greadU64(bytes, offset, endian);
        const rdx = try greadU64(bytes, offset, endian);
        const rsi = try greadU64(bytes, offset, endian);
        const rdi = try greadU64(bytes, offset, endian);
        const orig_rax = try greadU64(bytes, offset, endian);
        const rip = try greadU64(bytes, offset, endian);
        const cs = try greadU64(bytes, offset, endian);
        const eflags = try greadU64(bytes, offset, endian);
        const rsp = try greadU64(bytes, offset, endian);
        const ss = try greadU64(bytes, offset, endian);
        const fs_base = try greadU64(bytes, offset, endian);
        const gs_base = try greadU64(bytes, offset, endian);
        const ds = try greadU64(bytes, offset, endian);
        const es = try greadU64(bytes, offset, endian);
        const fs = try greadU64(bytes, offset, endian);
        const gs = try greadU64(bytes, offset, endian);
        return UserRegsX86_64{
            r15: r15, r14: r14, r13: r13, r12: r12, rbp: rbp, rbx: rbx,
            r11: r11, r10: r10, r9: r9, r8: r8, rax: rax, rcx: rcx,
            rdx: rdx, rsi: rsi, rdi: rdi, orig_rax: orig_rax, rip: rip,
            cs: cs, eflags: eflags, rsp: rsp, ss: ss, fs_base: fs_base,
            gs_base: gs_base, ds: ds, es: es, fs: fs, gs: gs,
        };
    }
}

/// Linux AArch64 `user_pt_regs` (34 x u64 = 272 bytes).
pub struct UserRegsAArch64 {
    pub regs: [31]u64;
    pub sp: u64;
    pub pc: u64;
    pub pstate: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !UserRegsAArch64 {
        const end = try checkedAdd(offset.*, 272);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let regs: [31]u64 = [0; 31];
        let i: usize = 0;
        while (i < 31) {
            regs[i] = try greadU64(bytes, offset, endian);
            i += 1;
        }
        const sp = try greadU64(bytes, offset, endian);
        const pc = try greadU64(bytes, offset, endian);
        const pstate = try greadU64(bytes, offset, endian);
        return UserRegsAArch64{ regs: regs, sp: sp, pc: pc, pstate: pstate };
    }
}

/// Linux x86_64 `elf_prstatus` (336 bytes).
pub struct PrStatusX86_64 {
    pub pr_info: ElfSigInfo;
    pub pr_cursig: i16;
    pub pr_sigpend: u64;
    pub pr_sighold: u64;
    pub pr_pid: i32;
    pub pr_ppid: i32;
    pub pr_pgrp: i32;
    pub pr_sid: i32;
    pub pr_utime: TimeVal64;
    pub pr_stime: TimeVal64;
    pub pr_cutime: TimeVal64;
    pub pr_cstime: TimeVal64;
    pub pr_reg: UserRegsX86_64;
    pub pr_fpvalid: i32;

    pub static fn parse(bytes: []const u8, endian: Endian): !PrStatusX86_64 {
        if (bytes.len < 336) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const pr_info = try ElfSigInfo.parse(bytes, *off, endian);
        const pr_cursig = try greadI16(bytes, *off, endian);
        off += 2; // padding
        const pr_sigpend = try greadU64(bytes, *off, endian);
        const pr_sighold = try greadU64(bytes, *off, endian);
        const pr_pid = try greadI32(bytes, *off, endian);
        const pr_ppid = try greadI32(bytes, *off, endian);
        const pr_pgrp = try greadI32(bytes, *off, endian);
        const pr_sid = try greadI32(bytes, *off, endian);
        const pr_utime = try TimeVal64.parse(bytes, *off, endian);
        const pr_stime = try TimeVal64.parse(bytes, *off, endian);
        const pr_cutime = try TimeVal64.parse(bytes, *off, endian);
        const pr_cstime = try TimeVal64.parse(bytes, *off, endian);
        const pr_reg = try UserRegsX86_64.parse(bytes, *off, endian);
        const pr_fpvalid = try greadI32(bytes, *off, endian);
        return PrStatusX86_64{
            pr_info: pr_info,
            pr_cursig: pr_cursig,
            pr_sigpend: pr_sigpend,
            pr_sighold: pr_sighold,
            pr_pid: pr_pid,
            pr_ppid: pr_ppid,
            pr_pgrp: pr_pgrp,
            pr_sid: pr_sid,
            pr_utime: pr_utime,
            pr_stime: pr_stime,
            pr_cutime: pr_cutime,
            pr_cstime: pr_cstime,
            pr_reg: pr_reg,
            pr_fpvalid: pr_fpvalid,
        };
    }
}

/// Linux 64-bit `elf_prpsinfo` (136 bytes).
pub struct PrPsInfo64 {
    pub pr_state: u8;
    pub pr_sname: u8;
    pub pr_zomb: u8;
    pub pr_nice: i8;
    pub pr_flag: u64;
    pub pr_uid: u32;
    pub pr_gid: u32;
    pub pr_pid: i32;
    pub pr_ppid: i32;
    pub pr_pgrp: i32;
    pub pr_sid: i32;
    pub pr_fname: [16]u8;
    pub pr_psargs: [80]u8;

    pub static fn parse(bytes: []const u8, endian: Endian): !PrPsInfo64 {
        if (bytes.len < 136) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const pr_state = try greadU8(bytes, *off);
        const pr_sname = try greadU8(bytes, *off);
        const pr_zomb = try greadU8(bytes, *off);
        const pr_nice_u = try greadU8(bytes, *off);
        const pr_nice: i8 = @bitCast(pr_nice_u);
        off += 4; // alignment padding on 64-bit
        const pr_flag = try greadU64(bytes, *off, endian);
        const pr_uid = try greadU32(bytes, *off, endian);
        const pr_gid = try greadU32(bytes, *off, endian);
        const pr_pid = try greadI32(bytes, *off, endian);
        const pr_ppid = try greadI32(bytes, *off, endian);
        const pr_pgrp = try greadI32(bytes, *off, endian);
        const pr_sid = try greadI32(bytes, *off, endian);
        const raw_fn = try greadSlice(bytes, *off, 16);
        let pr_fname: [16]u8 = [0; 16];
        @memcpy(pr_fname[0..16], raw_fn);
        const raw_args = try greadSlice(bytes, *off, 80);
        let pr_psargs: [80]u8 = [0; 80];
        @memcpy(pr_psargs[0..80], raw_args);
        return PrPsInfo64{
            pr_state: pr_state,
            pr_sname: pr_sname,
            pr_zomb: pr_zomb,
            pr_nice: pr_nice,
            pr_flag: pr_flag,
            pr_uid: pr_uid,
            pr_gid: pr_gid,
            pr_pid: pr_pid,
            pr_ppid: pr_ppid,
            pr_pgrp: pr_pgrp,
            pr_sid: pr_sid,
            pr_fname: pr_fname,
            pr_psargs: pr_psargs,
        };
    }

    pub fn fnameStr(*_): []const u8 {
        let len: usize = 0;
        while (len < 16 and _.pr_fname[len] != 0) {
            len += 1;
        }
        return _.pr_fname[0..len];
    }

    pub fn psargsStr(*_): []const u8 {
        let len: usize = 0;
        while (len < 80 and _.pr_psargs[len] != 0) {
            len += 1;
        }
        return _.pr_psargs[0..len];
    }
}
