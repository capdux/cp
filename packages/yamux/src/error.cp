// Error definitions for yamux header decoding, frame decoding, and connection operations.

/// Errors encountered while decoding a 12-byte Yamux frame header.
pub enum HeaderDecodeError {
    /// Unknown protocol version byte (Yamux requires version 0).
    version: u8,
    /// Unknown frame type byte (valid types: 0=Data, 1=WindowUpdate, 2=Ping, 3=GoAway).
    frame_type: u8,

    pub fn message(): []const u8 {
        return switch (_) {
            .version => "unknown yamux protocol version",
            .frame_type => "unknown yamux frame type",
        };
    }
}

/// Errors encountered while decoding a complete Yamux frame.
pub enum FrameDecodeError {
    /// Header decoding failed.
    header: HeaderDecodeError,
    /// Payload length exceeded the configured maximum frame size.
    frame_too_large: usize,
    /// Underlying transport reached EOF mid-frame.
    unexpected_eof: void,
    /// Underlying I/O error.
    io: void,
    /// Memory allocation failed.
    out_of_memory: void,

    pub fn message(): []const u8 {
        return switch (_) {
            .header => |h| h.message(),
            .frame_too_large => "yamux frame payload exceeds maximum allowed size",
            .unexpected_eof => "unexpected EOF while decoding yamux frame",
            .io => "i/o error while decoding yamux frame",
            .out_of_memory => "out of memory while decoding yamux frame",
        };
    }
}

/// GoAway termination status codes defined by the Yamux specification.
pub enum GoAwayCode {
    /// Normal session termination (code 0).
    Normal,
    /// Protocol violation detected (code 1).
    ProtocolError,
    /// Internal implementation error (code 2).
    InternalError,

    pub fn toU32(): u32 {
        return switch (_) {
            GoAwayCode.Normal => 0,
            GoAwayCode.ProtocolError => 1,
            GoAwayCode.InternalError => 2,
        };
    }

    pub static fn fromU32(code: u32): GoAwayCode {
        return switch (code) {
            0 => GoAwayCode.Normal,
            1 => GoAwayCode.ProtocolError,
            else => GoAwayCode.InternalError,
        };
    }
}

/// Connection-level errors matching `yamux::ConnectionError`.
pub enum ConnectionError {
    /// Underlying I/O error.
    io: void,
    /// Decoding a Yamux message frame failed.
    decode: FrameDecodeError,
    /// The whole range of stream IDs has been exhausted.
    no_more_stream_ids: void,
    /// Operation failed because the connection is closed.
    closed: void,
    /// Maximum number of concurrent streams reached.
    too_many_streams: void,
    /// Window update credit is invalid (e.g., overflow or underflow).
    invalid_window_update: void,
    /// Stream was not found or already removed.
    stream_not_found: u32,
    /// Stream is closed for the requested direction.
    stream_closed: u32,
    /// Stream was reset by peer or locally.
    stream_reset: u32,
    /// Protocol violation on wire frame.
    protocol_error: []const u8,
    /// Memory allocation failed.
    out_of_memory: void,

    pub fn message(): []const u8 {
        return switch (_) {
            .io => "i/o error",
            .decode => |d| d.message(),
            .no_more_stream_ids => "number of stream ids has been exhausted",
            .closed => "connection is closed",
            .too_many_streams => "maximum number of streams reached",
            .invalid_window_update => "invalid window update for the current flow control window",
            .stream_not_found => "stream not found",
            .stream_closed => "stream is closed",
            .stream_reset => "stream was reset",
            .protocol_error => |msg| msg,
            .out_of_memory => "out of memory",
        };
    }

    pub fn isClosed(): bool {
        return switch (_) {
            .closed => true,
            else => false,
        };
    }
}
