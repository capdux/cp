// error-chain/src/quick_main.cp — ExitCode and quick_main runner utilities
const std = @import("std");
import { ChainError, ChainResult } from "./chain.cp";

/// Process exit status abstraction mirroring `error_chain::ExitCode`.
pub struct ExitCode {
    status: i32,

    pub static fn fromInt(status_code: i32): ExitCode {
        return ExitCode { status: status_code };
    }

    pub static fn ok(): ExitCode {
        return ExitCode { status: 0 };
    }

    pub static fn failure(): ExitCode {
        return ExitCode { status: 1 };
    }

    pub static fn fromBool(success: bool): ExitCode {
        return ExitCode { status: if (success) 0 else 1 };
    }

    pub fn code(): i32 {
        return _.status;
    }

    pub fn isSuccess(): bool {
        return _.status == 0;
    }
}

/// Outcome returned by `runQuickMainWithBuf` for testable CLI dispatch without calling `exit()`.
pub struct QuickMainOutcome {
    exit_code: i32,
    stderr_output: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.stderr_output.len > 0) {
            unsafe { alloc.free(_.stderr_output); }
            _.stderr_output = "";
        }
    }
}

/// Evaluate a `ChainResult<ExitCode>` into an exit code and formatted `DisplayChain` stderr buffer.
pub fn runQuickMainWithBuf(
    alloc: std.mem.Allocator,
    res: *ChainResult<ExitCode>,
): !QuickMainOutcome {
    if (ok_code := res.ok_val) {
        return QuickMainOutcome {
            exit_code: ok_code.code(),
            stderr_output: "",
        };
    }
    if (res.err_val != null) {
        const formatted = try res.err_val.?.formatChainAlloc(alloc);
        return QuickMainOutcome {
            exit_code: 1,
            stderr_output: formatted,
        };
    }
    return QuickMainOutcome {
        exit_code: 0,
        stderr_output: "",
    };
}

/// Evaluate a `ChainResult<ExitCode>`, printing the formatted error chain to stderr on failure
/// and returning the integer exit code.
pub fn runQuickMain(alloc: std.mem.Allocator, res: *ChainResult<ExitCode>): i32 {
    let outcome = runQuickMainWithBuf(alloc, res) catch return 1;
    defer outcome.deinit(alloc);
    if (outcome.stderr_output.len > 0) {
        std.debug.print("{s}", .{outcome.stderr_output});
    }
    return outcome.exit_code;
}
