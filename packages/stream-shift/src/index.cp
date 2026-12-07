// Source: npm/stream-shift@1.0.3 (https://github.com/mafintosh/stream-shift, MIT) | Upstream LOC: 21 -> CP LOC: 25 (119.0%)
pub struct ReadableState {
    pub object_mode: bool = false,
    pub buffer: [16]([]const u8) = [""; 16],
    pub buffer_len: usize = 0,
    pub buffer_index: usize = 0,
    pub length: usize = 0,
}

pub struct ReadableStream {
    pub readable_state: ReadableState? = null,
    pub is_duplex: bool = false,
    pub fn read(*_, size: usize?): ([]const u8)? {
        if (_.readable_state == null) return null;
        let rs = &_.readable_state.?;
        if (rs.buffer_index >= rs.buffer_len) return null;
        const chunk = rs.buffer[rs.buffer_index];
        rs.buffer_index += 1;
        const take = if (size != null && size.? < chunk.len) size.? else chunk.len;
        rs.length = if (rs.length >= take) rs.length - take else 0;
        return chunk[0..take];
    }
}
pub fn getStateLength(state: *const ReadableState): usize { return if (state.buffer_len > 0 && state.buffer_index < state.buffer_len) state.buffer[state.buffer_index].len else state.length; }
pub fn shift(stream: *ReadableStream): ([]const u8)? { if (stream.readable_state == null) return null; const rs = &stream.readable_state.?; return if (rs.object_mode || stream.is_duplex) stream.read(null) else stream.read(getStateLength(rs)); }
