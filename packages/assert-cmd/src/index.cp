// Source: crates.io/assert_cmd@2.2.2 (https://github.com/assert-rs/assert_cmd.git, MIT OR Apache-2.0) | Upstream LOC: 2873 -> CP LOC: 2942 (102.4%)
// Easy command initialization and assertions for testing CLI applications.
// Pure CP port of crates.io/assert_cmd@2.2.2.

const std = @import("std");

export {
    ColorChoice,
    Palette,
    stripFormatting,
} from "./color.cp";

export {
    ExitStatusKind,
    ExitStatus,
    Output,
    OutputCauseKind,
    OutputError,
    OutputResultTag,
    OutputResult,
    checkOutputOk,
    writeDebugBytes,
    writeEscapedBytes,
    formatDebugBytes,
    formatUtf8Lossy,
} from "./output.cp";

export {
    EnvActionKind,
    EnvEntry,
    StdinKind,
    MockRunnerFn,
    Command,
} from "./cmd.cp";

export {
    CargoErrorKind,
    CargoError,
    exeSuffix,
    envBinExe,
    targetDir,
    joinPath2,
    joinPath3,
    parentDir,
    fileName,
    binFileName,
    cargoBin,
    CargoBinResult,
    cargoBinChecked,
    resolveBinaryInDirs,
    cargoBinCmd,
    findManifestDir,
} from "./cargo.cp";

export {
    CodePredicateKind,
    CodePredicateFn,
    CodePredicate,
    EqCodePredicate,
    InCodePredicate,
    OutputPredicateKind,
    BytesPredicateFn,
    StrPredicateFn,
    OutputPredicate,
    BytesContentOutputPredicate,
    StrContentOutputPredicate,
    AssertReason,
    ContextEntry,
    AssertError,
    AssertResult,
    Assert,
    assertOutput,
    assertCommand,
    globMatch,
} from "./assert.cp";

import { ExitStatus, Output } from "./output.cp";
import { Command } from "./cmd.cp";
import { Assert } from "./assert.cp";

/// Built-in fixture behavior mirroring `src/bin/bin_fixture.rs` in upstream `assert_cmd`.
/// Reads configuration from simulated env entries (`stdout`, `stderr`, `exit`, `sleep`)
/// and produces the corresponding `Output` without needing to spawn a helper binary.
pub struct BinFixtureConfig {
    stdout_text: []const u8,
    stderr_text: []const u8,
    exit_code: i32,
    echo_stdin: bool,

    pub static fn default(): BinFixtureConfig {
        return BinFixtureConfig {
            stdout_text: "",
            stderr_text: "",
            exit_code: 0,
            echo_stdin: false,
        };
    }

    pub fn run(alloc: std.mem.Allocator, stdin_data: ([]const u8)?): !Output {
        let out_buf = std.ArrayListUnmanaged(u8).empty;
        errdefer out_buf.deinit(alloc);
        if (_.stdout_text.len > 0) {
            try out_buf.appendSlice(alloc, _.stdout_text);
        }
        if (_.echo_stdin) {
            if (s := stdin_data) {
                try out_buf.appendSlice(alloc, s);
            }
        }
        const out_slice = try out_buf.toOwnedSlice(alloc);
        errdefer alloc.free(out_slice);
        const err_slice = try alloc.dupe(u8, _.stderr_text);
        return Output.fromOwnedBuffers(ExitStatus.fromCode(_.exit_code), out_slice, err_slice);
    }
}

/// Convenience helper: create a Command from a program name and slice of args.
pub fn commandWithArgs(alloc: std.mem.Allocator, program: []const u8, arg_list: []const []const u8): !Command {
    let cmd = try Command.init(alloc, program);
    errdefer cmd.deinit(alloc);
    * = try cmd.args(alloc, arg_list);
    return cmd;
}

/// Convenience helper: execute a command and return its Assert wrapper directly.
pub fn runAndAssert(alloc: std.mem.Allocator, program: []const u8, arg_list: []const []const u8): !Assert {
    let cmd = try commandWithArgs(alloc, program, arg_list);
    defer cmd.deinit(alloc);
    return try Assert.fromCommand(alloc, &cmd);
}
