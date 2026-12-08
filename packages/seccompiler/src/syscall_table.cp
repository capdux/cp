// Unified architecture-aware Linux syscall table lookup.
// Mirrors crates.io/seccompiler src/syscall_table/mod.rs.

import { TargetArch } from "./bpf.cp";
import { lookupX86_64, lookupNameX86_64, SYSCALLS_X86_64 } from "./syscall_x86_64.cp";
import { lookupAarch64, lookupNameAarch64, SYSCALLS_AARCH64 } from "./syscall_aarch64.cp";
import { lookupRiscv64, lookupNameRiscv64, SYSCALLS_RISCV64 } from "./syscall_riscv64.cp";

/// Architecture-dispatched Linux syscall name <-> number resolver.
pub struct SyscallTable {
    pub arch: TargetArch;

    pub static fn init(arch: TargetArch): SyscallTable {
        return SyscallTable{ .arch = arch };
    }

    pub fn getSyscall(name: string): i64? {
        return switch (_.arch) {
            .X86_64 => lookupX86_64(name),
            .Aarch64 => lookupAarch64(name),
            .Riscv64 => lookupRiscv64(name),
        };
    }

    pub fn getSyscallName(nr: i64): string? {
        return switch (_.arch) {
            .X86_64 => lookupNameX86_64(nr),
            .Aarch64 => lookupNameAarch64(nr),
            .Riscv64 => lookupNameRiscv64(nr),
        };
    }

    pub fn count(): usize {
        return switch (_.arch) {
            .X86_64 => SYSCALLS_X86_64.len,
            .Aarch64 => SYSCALLS_AARCH64.len,
            .Riscv64 => SYSCALLS_RISCV64.len,
        };
    }
}
