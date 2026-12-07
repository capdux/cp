// Type definitions for CP

export class ExitStream {
    buffer_size: usize,
    writable: bool,
    drained: bool,
    fn write(_: auto, data: &[]u8): usize;
    fn flush(_: auto);
}

export class ExitState {
    exit_code: u8,
    drain_count: usize,
    total_streams: usize,
    exited: bool,
}

export fn exitWithStreams(exit_code: u8, streams: &mut []ExitStream, state: &mut ExitState): bool;
export fn exit(exit_code: u8): noreturn;
