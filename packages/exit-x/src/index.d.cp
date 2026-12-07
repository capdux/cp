// Type definitions for CP

import { ExitStream, ExitState, exitWithStreams, exit } from "../../exit/src/index.cp";
export class ExitXContext {
    state: ExitState,
    exit_hook_registered: bool,
    exit_hook_code: u8,
    stdout: ExitStream,
    stderr: ExitStream,
}

export fn drainAndExit(exit_code: u8, streams: &mut []ExitStream, ctx: &mut ExitXContext): bool;
export fn exitDefaultStdio(exit_code: u8, ctx: &mut ExitXContext): bool;
export fn exitWithHook(exit_code: u8, streams: &mut []ExitStream, ctx: &mut ExitXContext): u8;
export fn isAllDrained(streams: &[]ExitStream): bool;
export fn exitNow(exit_code: u8): noreturn;
