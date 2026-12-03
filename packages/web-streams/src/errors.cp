// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/errors.cp — Core Error Set, States & Shared Types
// ============================================================================

pub err StreamError {
    Locked,
    NotLocked,
    Closed,
    Errored,
    Aborted,
    InvalidHighWaterMark,
    InvalidChunkSize,
    InvalidByobBuffer,
    InvalidState,
    Disturbed,
    OutOfMemory,
    CallbackError,
    SinkFailed,
    TransformFailed,
    SourceFailed,
}

pub enum ReadableState {
    Readable,
    Closed,
    Errored,
}

pub enum WritableState {
    Writable,
    Erroring,
    Closed,
    Errored,
}

pub struct StreamReadResult {
    value: ([]u8)? = null,
    done: bool = false,
}

pub struct ByobReadResult {
    bytes_read: usize = 0,
    done: bool = false,
}

pub struct PipeOptions {
    prevent_close: bool = false,
    prevent_abort: bool = false,
    prevent_cancel: bool = false,

    static fn default(): PipeOptions {
        return PipeOptions{
            prevent_close: false,
            prevent_abort: false,
            prevent_cancel: false,
        };
    }

    fn bits(): u8 {
        let b: u8 = 0;
        if (_.prevent_close) b |= 1;
        if (_.prevent_abort) b |= 2;
        if (_.prevent_cancel) b |= 4;
        return b;
    }

    static fn fromBits(raw_bits: u8): PipeOptions? {
        if ((raw_bits & ~u8(7)) != 0) return null;
        return PipeOptions{
            prevent_close: (raw_bits & 1) != 0,
            prevent_abort: (raw_bits & 2) != 0,
            prevent_cancel: (raw_bits & 4) != 0,
        };
    }
}
