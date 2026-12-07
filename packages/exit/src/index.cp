// Source: npm/exit@0.1.2 (https://github.com/cowboy/node-exit, MIT) | Upstream LOC: 41 -> CP LOC: 42 (102.4%)
const std = @import("std");

pub struct ExitStream {
    pub buffer_size: usize = 0,
    pub writable: bool = true,
    pub drained: bool = false,

    pub fn write(*_, data: []const u8): usize {
        if (!_.writable) return 0;
        _.buffer_size += data.len;
        return data.len;
    }

    pub fn flush(*_) {
        _.buffer_size = 0;
        _.drained = true;
    }
}

pub struct ExitState {
    pub exit_code: u8 = 0,
    pub drain_count: usize = 0,
    pub total_streams: usize = 0,
    pub exited: bool = false,
}

pub fn exitWithStreams(exit_code: u8, streams: *[]ExitStream, state: *ExitState): bool {
    state.exit_code = exit_code;
    state.drain_count = 0;
    state.total_streams = streams.*.len;
    state.exited = false;
    for (i of 0..streams.*.len) {
        if (streams.*[i].buffer_size == 0) { streams.*[i].drained = true; } else { streams.*[i].flush(); }
        state.drain_count += 1;
        streams.*[i].writable = false;
    }
    if (state.drain_count == streams.*.len) { state.exited = true; }
    return state.exited;
}

pub fn exit(exit_code: u8): noreturn { std.process.exit(exit_code); }
