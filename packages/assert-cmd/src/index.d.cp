// Type definitions for CP

import { ExitStatus, Output } from "./output.cp";
import { Command } from "./cmd.cp";
import { Assert } from "./assert.cp";
export class BinFixtureConfig {
    stdout_text: &[]u8,
    stderr_text: &[]u8,
    exit_code: i32,
    echo_stdin: bool,
    fn default(): BinFixtureConfig;
    fn run(alloc: std.mem.Allocator, stdin_data: (&[]u8)?): !Output;
}

export fn commandWithArgs(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Command;
export fn runAndAssert(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Assert;
