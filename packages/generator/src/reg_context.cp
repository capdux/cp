// packages/generator/src/reg_context.cp — Register context abstraction
// Ported 1:1 from crates.io/generator@0.8.13 (src/reg_context.rs)

import {
    Registers,
    TargetArch,
    initializeCallFrame,
    swapRegisters,
} from "./arch_detail.cp";
import { Stack } from "./stack.cp";

/// Holds the saved CPU register context while a generator or scheduler is suspended.
/// Mirrors upstream `generator::reg_context::RegContext`.
pub struct RegContext {
    /// Architectural register snapshot.
    pub regs: Registers;

    /// Creates a fresh, all-zero register context.
    /// Valid as the save target (`out_context`) of `swap`.
    pub static fn empty(): RegContext {
        return RegContext {
            regs: Registers.new(),
        };
    }

    /// Creates a fresh, all-zero register context for a specific target architecture.
    pub static fn emptyForArch(arch: TargetArch): RegContext {
        return RegContext {
            regs: Registers.forArch(arch),
        };
    }

    /// Creates and initializes a register context for `entry_pc(arg0, arg1)` on `stack`.
    pub static fn new(entry_pc: usize, arg0: usize, arg1: usize, stack: Stack): RegContext {
        let ctx = RegContext.empty();
        ctx.initWith(entry_pc, arg0, arg1, stack);
        return ctx;
    }

    /// Prefetches the saved stack pointer into cache.
    pub fn prefetch() {
        _.regs.prefetch();
    }

    /// Initializes the generator call frame inside this register context.
    pub fn initWith(*_, entry_pc: usize, arg0: usize, arg1: usize, stack: Stack) {
        initializeCallFrame(*_.regs, entry_pc, arg0, arg1, stack);
    }

    /// Suspends the current execution context into `out_context` and resumes `in_context`.
    pub static fn swap(out_context: *RegContext, in_context: RegContext) {
        swapRegisters(*out_context.regs, in_context.regs);
    }

    /// Loads `to_context` discarding the current scratch register context.
    pub static fn load(to_context: RegContext) {
        let scratch = Registers.new();
        swapRegisters(*scratch, to_context.regs);
    }

    /// Returns true if this register context has been initialized or saved.
    pub fn isInitialized(): bool {
        return _.regs.initialized;
    }

    /// Returns the saved stack pointer value.
    pub fn sp(): usize {
        return _.regs.sp();
    }

    /// Returns the saved program counter / entry point value.
    pub fn pc(): usize {
        return _.regs.pc();
    }

    /// Returns the number of swaps recorded on this context.
    pub fn swapCount(): u64 {
        return _.regs.swap_generation;
    }

    /// Resets this register context back to empty state.
    pub fn reset(*_) {
        _.regs.clear();
    }
}
