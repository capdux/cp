// Type definitions for CP

export class ReadableState {
    object_mode: bool,
    buffer: [16]&[]u8,
    buffer_len: usize,
    buffer_index: usize,
    length: usize,
}

export class ReadableStream {
    readable_state: ReadableState?,
    is_duplex: bool,
    fn read(_: auto, size: usize?): (&[]u8)?;
}

export fn getStateLength(state: &ReadableState): usize;
export fn shift(stream: &mut ReadableStream): (&[]u8)?;
