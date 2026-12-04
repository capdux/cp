// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HTTP/2 framed writer & bidirectional Codec (`h2::codec::FramedWrite`, `h2::Codec`).
// Includes migrated `limited_write_buf!` macro (`src/codec/framed_write.rs:15`).

import {
    HEADER_LEN,
    FrameSize,
    Reason,
    StreamId,
} from "./frame_core.cp";
import {
    Data,
    GoAway,
    Ping,
    Priority,
    Reset,
    WindowUpdate,
} from "./frame_control.cp";
import {
    DEFAULT_MAX_FRAME_SIZE,
    MAX_MAX_FRAME_SIZE,
    Settings,
} from "./frame_settings.cp";
import {
    Headers,
    PushPromise,
} from "./frame_headers.cp";
import {
    ProtoError,
    SendError,
    UserError,
} from "./error.cp";
import {
    Encoder,
    encoderDefault,
    encoderUpdateMaxSize,
} from "./hpack_encoder.cp";
import {
    DecodedFrame,
    FramedRead,
    framedReadDecode,
    framedReadNew,
} from "./codec_framed_read.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Default maximum send buffer size (`400 KiB` in upstream `h2`; `64 KiB` inline ring buffer here).
pub const DEFAULT_MAX_SEND_BUFFER_SIZE: usize = 65536;
/// Minimum write threshold before forcing a flush (`16 KiB` = 1 default HTTP/2 frame).
pub const WRITE_BUF_FLUSH_THRESHOLD: usize = 16384;
/// Maximum bytes flushed in a single vectored write call (prevents starvation).
pub const MAX_SINGLE_WRITE_BYTES: usize = 16384;

/// Migrated from Rust `macro_rules! limited_write_buf!` (`src/codec/framed_write.rs:15`).
///
/// Computes the capped slice length to write to the underlying transport from a queued
/// write buffer of `available` bytes, bounded by `max_write_size`.
pub fn limitedWriteBuf(available: usize, max_write_size: usize): usize {
    if (available <= max_write_size) {
        return available;
    }
    return max_write_size;
}

/// Outgoing frame buffer & HPACK encoder (`h2::codec::FramedWrite`).
@[Copy, Clone, Debug]
pub struct FramedWrite {
    /// Stateful HPACK encoder for outgoing `HEADERS` and `PUSH_PROMISE` frames.
    pub hpack: Encoder;
    /// Negotiated maximum outgoing frame payload size (peer's `SETTINGS_MAX_FRAME_SIZE`).
    pub max_frame_size: u32 = DEFAULT_MAX_FRAME_SIZE;
    /// Linear outgoing wire buffer.
    pub buf: [65536]u8 = [0; 65536];
    /// Read cursor (bytes already flushed to transport).
    pub read_pos: usize = 0;
    /// Write cursor (end of queued wire bytes).
    pub write_pos: usize = 0;
    /// Last encoded DATA frame length (for flow-control accounting).
    pub last_data_len: usize = 0;
    /// Total frames buffered since creation.
    pub frames_buffered: u64 = 0;
}

/// Creates a new [`FramedWrite`] with RFC 9113 default settings.
pub fn framedWriteNew(): FramedWrite {
    const empty_buf: [65536]u8 = [0; 65536];
    return FramedWrite{
        hpack: encoderDefault(),
        max_frame_size: DEFAULT_MAX_FRAME_SIZE,
        buf: empty_buf,
        read_pos: 0,
        write_pos: 0,
        last_data_len: 0,
        frames_buffered: 0,
    };
}

/// Returns the number of queued, unflushed wire bytes in `fw`.
pub fn framedWriteBufferedLen(fw: *FramedWrite): usize {
    return fw.write_pos - fw.read_pos;
}

/// Returns true if `fw` has space to buffer another frame without exceeding the flush threshold.
pub fn framedWriteHasCapacity(fw: *FramedWrite): bool {
    return framedWriteBufferedLen(fw) < WRITE_BUF_FLUSH_THRESHOLD;
}

/// Compacts `fw.buf` when `read_pos > 0` so trailing capacity can be reclaimed.
pub fn framedWriteCompact(fw: *FramedWrite) {
    if (fw.read_pos == 0) {
        return;
    }
    const rem = fw.write_pos - fw.read_pos;
    if (rem == 0) {
        fw.read_pos = 0;
        fw.write_pos = 0;
        return;
    }
    let i: usize = 0;
    while (i < rem) {
        fw.buf[i] = fw.buf[fw.read_pos + i];
        i += 1;
    }
    fw.read_pos = 0;
    fw.write_pos = rem;
}

/// Updates the maximum outgoing frame payload size (peer's `SETTINGS_MAX_FRAME_SIZE`).
pub fn framedWriteSetMaxFrameSize(fw: *FramedWrite, size: u32): bool {
    if (size < DEFAULT_MAX_FRAME_SIZE || size > MAX_MAX_FRAME_SIZE) {
        return false;
    }
    fw.max_frame_size = size;
    return true;
}

/// Updates the HPACK encoder's maximum dynamic table size (peer's `SETTINGS_HEADER_TABLE_SIZE`).
pub fn framedWriteUpdateHeaderTableSize(fw: *FramedWrite, size: usize) {
    encoderUpdateMaxSize(&fw.hpack, size);
}

/// Buffers raw bytes (such as the 24-byte HTTP/2 client connection preface) into `fw`.
pub fn framedWriteRawBytes(fw: *FramedWrite, data: []const u8): bool {
    framedWriteCompact(fw);
    if (fw.write_pos + data.len > DEFAULT_MAX_SEND_BUFFER_SIZE) {
        return false;
    }
    let i: usize = 0;
    while (i < data.len) {
        fw.buf[fw.write_pos + i] = data[i];
        i += 1;
    }
    fw.write_pos += data.len;
    return true;
}

/// Buffers a `DATA` frame into `fw`. Returns `null` on success or `SendError` if payload exceeds max frame size.
pub fn framedWriteBufferData(fw: *FramedWrite, frame: Data): SendError? {
    if (frame.payload().len > (fw.max_frame_size as usize)) {
        return SendError.user(UserError.PayloadTooBig);
    }
    framedWriteCompact(fw);
    const written = frame.encodeChunk(fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.last_data_len = frame.payload().len;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `HEADERS` frame (with automatic `CONTINUATION` splitting) into `fw`.
pub fn framedWriteBufferHeaders(fw: *FramedWrite, frame: Headers): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(&fw.hpack, fw.max_frame_size as usize, fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `PUSH_PROMISE` frame into `fw`.
pub fn framedWriteBufferPushPromise(fw: *FramedWrite, frame: PushPromise): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(&fw.hpack, fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `SETTINGS` frame into `fw`.
pub fn framedWriteBufferSettings(fw: *FramedWrite, frame: Settings): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `PING` (or `PONG`) frame into `fw`.
pub fn framedWriteBufferPing(fw: *FramedWrite, frame: Ping): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `GOAWAY` frame into `fw`.
pub fn framedWriteBufferGoAway(fw: *FramedWrite, frame: GoAway): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `WINDOW_UPDATE` frame into `fw`.
pub fn framedWriteBufferWindowUpdate(fw: *FramedWrite, frame: WindowUpdate): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `RST_STREAM` frame into `fw`.
pub fn framedWriteBufferReset(fw: *FramedWrite, frame: Reset): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Buffers a `PRIORITY` frame into `fw`.
pub fn framedWriteBufferPriority(fw: *FramedWrite, frame: Priority): SendError? {
    framedWriteCompact(fw);
    const written = frame.encode(fw.buf[0..DEFAULT_MAX_SEND_BUFFER_SIZE], fw.write_pos);
    if (written == 0) {
        return SendError.user(UserError.PayloadTooBig);
    }
    fw.write_pos += written;
    fw.frames_buffered += 1;
    return null;
}

/// Drains up to `dst.len` (capped by `limitedWriteBuf`) queued wire bytes from `fw` into `dst`.
pub fn framedWriteFlushInto(fw: *FramedWrite, dst: []u8): usize {
    const avail = framedWriteBufferedLen(fw);
    if (avail == 0 || dst.len == 0) {
        return 0;
    }
    const capped = limitedWriteBuf(avail, MAX_SINGLE_WRITE_BYTES);
    const n = if (capped <= dst.len) capped else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = fw.buf[fw.read_pos + i];
        i += 1;
    }
    fw.read_pos += n;
    if (fw.read_pos == fw.write_pos) {
        fw.read_pos = 0;
        fw.write_pos = 0;
    }
    return n;
}

/// Bidirectional HTTP/2 frame codec combining [`FramedRead`] and [`FramedWrite`] (`h2::Codec`).
@[Copy, Clone, Debug]
pub struct Codec {
    /// Incoming frame reader & HPACK decoder.
    pub reader: FramedRead;
    /// Outgoing frame writer & HPACK encoder.
    pub writer: FramedWrite;
    /// True once transport EOF or fatal write error has occurred.
    pub closed: bool = false;
}

/// Creates a new bidirectional [`Codec`] with RFC 9113 defaults.
pub fn codecNew(): Codec {
    return Codec{
        reader: framedReadNew(),
        writer: framedWriteNew(),
        closed: false,
    };
}

/// Decodes the next frame from raw incoming transport bytes `src`.
pub fn codecReadFrame(codec: *Codec, src: []const u8): DecodedFrame {
    return framedReadDecode(&codec.reader, src);
}

/// Flushes queued outgoing wire bytes from `codec` into `dst`.
pub fn codecFlushInto(codec: *Codec, dst: []u8): usize {
    return framedWriteFlushInto(&codec.writer, dst);
}

/// Returns the number of queued outgoing bytes waiting to be flushed.
pub fn codecPendingWriteLen(codec: *Codec): usize {
    return framedWriteBufferedLen(&codec.writer);
}
