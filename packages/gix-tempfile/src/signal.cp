// packages/gix-tempfile/src/signal.cp — Signal handler configuration and termination cleanup

const std = @import("std");
const builtin = @import("builtin");
import { cleanupTempfilesSignalSafe } from "./registry.cp";

/// Define how termination signal handlers behave when a signal arrives.
pub enum SignalMode: usize {
    None = 0,
    DeleteTempfilesOnTermination = 1,
    DeleteTempfilesOnTerminationAndRestoreDefaultBehaviour = 2,

    pub static fn default(): SignalMode {
        if (builtin.is_test) {
            return SignalMode.DeleteTempfilesOnTermination;
        }
        return SignalMode.DeleteTempfilesOnTerminationAndRestoreDefaultBehaviour;
    }

    pub fn asUsize(): usize {
        return @intFromEnum(_);
    }

    pub static fn fromUsize(val: usize): SignalMode {
        return switch (val) {
            1 => SignalMode.DeleteTempfilesOnTermination,
            2 => SignalMode.DeleteTempfilesOnTerminationAndRestoreDefaultBehaviour,
            else => SignalMode.None,
        };
    }
}

/// Standard POSIX termination signals monitored by `gix-tempfile`.
pub const TERM_SIGNALS: [3]std.posix.SIG = [
    std.posix.SIG.TERM,
    std.posix.SIG.INT,
    std.posix.SIG.HUP,
];

let SIGNAL_MODE: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let SIGNALS_INSTALLED: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

pub fn currentSignalMode(): SignalMode {
    return SignalMode.fromUsize(SIGNAL_MODE.load(.seq_cst));
}

pub fn isSignalHandlerInstalled(): bool {
    return SIGNALS_INSTALLED.load(.seq_cst);
}

pub fn resetSignalState() {
    SIGNAL_MODE.store(SignalMode.None.asUsize(), .seq_cst);
    SIGNALS_INSTALLED.store(false, .seq_cst);
}

fn posixSignalHandler(sig: std.posix.SIG) callconv(.c) {
    cleanupTempfilesSignalSafe();
    const restore_val = SignalMode.DeleteTempfilesOnTerminationAndRestoreDefaultBehaviour.asUsize();
    if (SIGNAL_MODE.load(.seq_cst) == restore_val) {
        if (builtin.os.tag != .windows) {
            const dfl_act: std.posix.Sigaction = .{
                .handler = .{ .handler = std.posix.SIG.DFL },
                .mask = std.posix.sigemptyset(),
                .flags = 0,
            };
            std.posix.sigaction(sig, &dfl_act, null);
            * = std.c.raise(sig);
        }
    }
}

pub fn cleanupTempfilesNix(sig: std.posix.SIG) {
    cleanupTempfilesSignalSafe();
    const restore_val = SignalMode.DeleteTempfilesOnTerminationAndRestoreDefaultBehaviour.asUsize();
    if (SIGNAL_MODE.load(.seq_cst) == restore_val and builtin.os.tag != .windows) {
        * = std.c.raise(sig);
    }
}

pub fn cleanupTempfilesWindows() {
    cleanupTempfilesSignalSafe();
}

/// Initialize signal handlers and registry state before creating the first tempfile.
pub fn setup(mode: SignalMode) {
    SIGNAL_MODE.store(mode.asUsize(), .seq_cst);
    if (mode == SignalMode.None) return;
    if (SIGNALS_INSTALLED.swap(true, .seq_cst)) return;
    if (builtin.os.tag != .windows) {
        const act: std.posix.Sigaction = .{
            .handler = .{ .handler = posixSignalHandler },
            .mask = std.posix.sigemptyset(),
            .flags = 0,
        };
        for (i of 0..TERM_SIGNALS.len) {
            std.posix.sigaction(TERM_SIGNALS[i], &act, null);
        }
    }
}
