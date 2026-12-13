// packages/generator/src/stack_overflow.cp — Unix sigaltstack / SIGSEGV & Windows VEH stack overflow guards
// Ported 1:1 from crates.io/generator@0.8.13 (src/stack/overflow_unix.rs & src/stack/overflow_windows.rs)

import {
    OverflowFaultKind,
    OverflowEvent,
    SIGSEGV,
    SIGBUS,
    DEFAULT_PAGE_SIZE,
} from "./stack.cp";
import {
    ExceptionPointers,
    EXCEPTION_CONTINUE_EXECUTION,
    EXCEPTION_CONTINUE_SEARCH,
    STATUS_STACK_OVERFLOW,
    STATUS_GUARD_PAGE_VIOLATION,
    STATUS_ACCESS_VIOLATION,
    WinThreadStackLimits,
} from "./windows_bindings.cp";
import { Context, GenError } from "./rt.cp";

/// Minimum alternate signal stack size for Unix `sigaltstack` (64 KiB).
pub const UNIX_SIGSTKSZ: usize = 64 * 1024;

/// Unix `siginfo_t` subset needed for guard-page fault inspection.
pub struct UnixSigInfo {
    pub si_signo: i32;
    pub si_errno: i32;
    pub si_code: i32;
    pub si_addr: usize;

    pub static fn segfault(addr: usize): UnixSigInfo {
        return UnixSigInfo {
            si_signo: SIGSEGV,
            si_errno: 0,
            si_code: 2, // SEGV_ACCERR
            si_addr: addr,
        };
    }

    pub static fn busError(addr: usize): UnixSigInfo {
        return UnixSigInfo {
            si_signo: SIGBUS,
            si_errno: 0,
            si_code: 2, // BUS_ADRERR
            si_addr: addr,
        };
    }

    pub fn isMemoryFault(): bool {
        return _.si_signo == SIGSEGV || _.si_signo == SIGBUS;
    }
}

/// Alternate signal stack descriptor (mirrors POSIX `stack_t`).
pub struct AltSignalStack {
    pub base_addr: usize;
    pub size_bytes: usize;
    pub flags: i32;
    pub installed: bool;

    pub static fn create(size_bytes: usize): AltSignalStack {
        const sz = if (size_bytes < UNIX_SIGSTKSZ) { UNIX_SIGSTKSZ } else { size_bytes };
        return AltSignalStack {
            base_addr: 0x10000000,
            size_bytes: sz,
            flags: 0,
            installed: true,
        };
    }

    pub fn disable(*_) {
        _.installed = false;
        _.flags = 2; // SS_DISABLE
    }

    pub fn isInstalled(): bool {
        return _.installed;
    }
}

/// Outcome of evaluating a Unix signal or Windows VEH exception against an active generator context.
pub struct OverflowDispatchResult {
    pub handled: bool;
    pub disposition: i32;
    pub event: OverflowEvent;
    pub delivered_error: GenError?;

    pub static fn unhandled(): OverflowDispatchResult {
        return OverflowDispatchResult {
            handled: false,
            disposition: EXCEPTION_CONTINUE_SEARCH,
            event: OverflowEvent.none(),
            delivered_error: null,
        };
    }

    pub static fn recovered(event: OverflowEvent): OverflowDispatchResult {
        return OverflowDispatchResult {
            handled: true,
            disposition: EXCEPTION_CONTINUE_EXECUTION,
            event: event,
            delivered_error: GenError.StackErr,
        };
    }
}

/// Unix signal handler controller (mirrors `src/stack/overflow_unix.rs`).
pub struct UnixOverflowGuard {
    pub alt_stack: AltSignalStack;
    pub sigsegv_installed: bool;
    pub sigbus_installed: bool;
    pub handled_count: usize;

    pub static fn install(): UnixOverflowGuard {
        return UnixOverflowGuard {
            alt_stack: AltSignalStack.create(UNIX_SIGSTKSZ),
            sigsegv_installed: true,
            sigbus_installed: true,
            handled_count: 0,
        };
    }

    /// Evaluates an incoming `UnixSigInfo` against the active generator `Context`.
    /// If `si_addr` falls within `[ctx.stack_guard_low, ctx.stack_guard_high)`, marks
    /// `ctx.overflowed = true`, records `GenError.StackErr`, and returns recovered.
    pub fn handleSignal(*_, info: UnixSigInfo, ctx: *Context): OverflowDispatchResult {
        if (!info.isMemoryFault()) {
            return OverflowDispatchResult.unhandled();
        }
        if (!ctx.isGenerator()) {
            return OverflowDispatchResult.unhandled();
        }
        if (ctx.isInStackGuard(info.si_addr)) {
            ctx.overflowed = true;
            ctx.setError(GenError.StackErr, "generator stack overflow detected in Unix guard page");
            _.handled_count += 1;
            const guard_words = (ctx.stack_guard_high - ctx.stack_guard_low) / 8;
            const ev = OverflowEvent.guardViolation(
                info.si_addr,
                ctx.stack_guard_low,
                ctx.stack_guard_high,
                guard_words,
            );
            return OverflowDispatchResult.recovered(ev);
        }
        return OverflowDispatchResult.unhandled();
    }

    pub fn isReady(): bool {
        return _.alt_stack.isInstalled() && _.sigsegv_installed && _.sigbus_installed;
    }
}

/// Windows Vectored Exception Handler controller (mirrors `src/stack/overflow_windows.rs`).
pub struct WindowsOverflowGuard {
    pub veh_registered: bool;
    pub guarantee_stack_bytes: usize;
    pub handled_count: usize;

    pub static fn install(): WindowsOverflowGuard {
        return WindowsOverflowGuard {
            veh_registered: true,
            guarantee_stack_bytes: DEFAULT_PAGE_SIZE * 4,
            handled_count: 0,
        };
    }

    /// Evaluates a Windows `ExceptionPointers` event against the active generator `Context`
    /// and thread stack limits.
    pub fn handleException(
        *_,
        ptrs: *ExceptionPointers,
        ctx: *Context,
        limits: WinThreadStackLimits,
    ): OverflowDispatchResult {
        if (!_.veh_registered || !ctx.isGenerator()) {
            return OverflowDispatchResult.unhandled();
        }
        const code = ptrs.record.exception_code;
        if (code != STATUS_STACK_OVERFLOW && code != STATUS_GUARD_PAGE_VIOLATION && code != STATUS_ACCESS_VIOLATION) {
            return OverflowDispatchResult.unhandled();
        }
        const fault_addr = ptrs.record.faultingAddress();
        const in_guard = ctx.isInStackGuard(fault_addr);
        const in_limits = limits.containsAddress(fault_addr) && !limits.isInCommittedRange(fault_addr);
        if (in_guard || in_limits || code == STATUS_STACK_OVERFLOW) {
            ctx.overflowed = true;
            ctx.setError(GenError.StackErr, "generator stack overflow detected in Windows VEH handler");
            _.handled_count += 1;
            const ev = OverflowEvent {
                kind: OverflowFaultKind.GuardPageViolation,
                fault_address: fault_addr,
                guard_low: ctx.stack_guard_low,
                guard_high: ctx.stack_guard_high,
                stack_total_words: limits.reservedBytes() / 8,
                recovered: true,
            };
            ptrs.context.redirectToHandler(0xDEAD0001, limits.stack_base as u64, STATUS_STACK_OVERFLOW as u64);
            return OverflowDispatchResult.recovered(ev);
        }
        return OverflowDispatchResult.unhandled();
    }

    pub fn uninstall(*_) {
        _.veh_registered = false;
    }
}
