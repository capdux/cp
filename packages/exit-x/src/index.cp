// Source: npm/exit-x@0.2.2 (https://github.com/gruntjs/node-exit-x, MIT) | Upstream LOC: 41 -> CP LOC: 48 (117.1%)
import { ExitStream, ExitState, exitWithStreams, exit } from "../../exit/src/index.cp";

pub const ExitXStream = ExitStream;
pub const ExitXState = ExitState;

pub struct ExitXContext {
    pub state: ExitState = ExitState{},
    pub exit_hook_registered: bool = false,
    pub exit_hook_code: u8 = 0,
    pub stdout: ExitStream = ExitStream{},
    pub stderr: ExitStream = ExitStream{},
}

pub fn drainAndExit(exit_code: u8, streams: *[]ExitStream, ctx: *ExitXContext): bool {
    const done = exitWithStreams(exit_code, streams, &ctx.state);
    ctx.exit_hook_registered = true;
    ctx.exit_hook_code = exit_code;
    return done;
}

pub fn exitDefaultStdio(exit_code: u8, ctx: *ExitXContext): bool {
    let pair: [2]ExitStream = [ctx.stdout, ctx.stderr];
    let slice: []ExitStream = pair[0..];
    const done = drainAndExit(exit_code, &slice, ctx);
    ctx.stdout = pair[0];
    ctx.stderr = pair[1];
    return done;
}

pub fn exitWithHook(exit_code: u8, streams: *[]ExitStream, ctx: *ExitXContext): u8 {
    * = drainAndExit(exit_code, streams, ctx);
    if (ctx.exit_hook_registered) {
        return ctx.exit_hook_code;
    }
    return ctx.state.exit_code;
}

pub fn isAllDrained(streams: []const ExitStream): bool {
    for (i of 0..streams.len) {
        if (!streams[i].drained || streams[i].buffer_size != 0) return false;
    }
    return true;
}

pub fn exitNow(exit_code: u8): noreturn {
    exit(exit_code);
}
