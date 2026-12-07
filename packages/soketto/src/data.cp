// WebSocket data types: Data, Incoming, ByteSlice125, CloseCode, and CloseReason.
// Mirrors soketto/src/data.rs and CloseReason in connection.rs.
const std = @import("std");

pub error DataError {
    SliceTooLarge,
    InvalidCloseFrame,
    InvalidCloseCode,
    InvalidUtf8,
}

/// Standard RFC 6455 WebSocket Close status codes (Section 7.4.1).
pub const CLOSE_NORMAL: u16 = 1000;
pub const CLOSE_GOING_AWAY: u16 = 1001;
pub const CLOSE_PROTOCOL_ERROR: u16 = 1002;
pub const CLOSE_UNSUPPORTED_DATA: u16 = 1003;
pub const CLOSE_NO_STATUS: u16 = 1005;
pub const CLOSE_ABNORMAL: u16 = 1006;
pub const CLOSE_INVALID_PAYLOAD: u16 = 1007;
pub const CLOSE_POLICY_VIOLATION: u16 = 1008;
pub const CLOSE_MESSAGE_TOO_BIG: u16 = 1009;
pub const CLOSE_MANDATORY_EXTENSION: u16 = 1010;
pub const CLOSE_INTERNAL_ERROR: u16 = 1011;
pub const CLOSE_SERVICE_RESTART: u16 = 1012;
pub const CLOSE_TRY_AGAIN_LATER: u16 = 1013;
pub const CLOSE_BAD_GATEWAY: u16 = 1014;
pub const CLOSE_TLS_HANDSHAKE: u16 = 1015;

/// Returns true if `code` is a valid close status code allowed on the wire per RFC 6455 Section 7.4.
pub fn isValidCloseCode(code: u16): bool {
    if (code < 1000) return false;
    if (code >= 1000 && code <= 1003) return true;
    if (code >= 1007 && code <= 1014) return true;
    if (code >= 3000 && code <= 4999) return true;
    return false;
}

/// A WebSocket close reason containing a 16-bit status code and an optional UTF-8 description.
pub struct CloseReason {
    pub code: u16,
    pub description: []const u8,

    pub static fn new(code: u16, description: []const u8): DataError!CloseReason {
        if (!isValidCloseCode(code)) return DataError.InvalidCloseCode;
        if (description.len > 123) return DataError.SliceTooLarge;
        if (!std.unicode.utf8ValidateSlice(description)) return DataError.InvalidUtf8;
        return CloseReason { code: code, description: description };
    }

    /// Parses a Close frame payload (0 bytes -> null, 1 byte -> error, >= 2 bytes -> code + UTF-8 reason).
    pub static fn parsePayload(payload: []const u8): DataError!CloseReason? {
        if (payload.len == 0) return null;
        if (payload.len == 1) return DataError.InvalidCloseFrame;
        if (payload.len > 125) return DataError.SliceTooLarge;
        const code = std.mem.readInt(u16, payload[0..2], .big);
        if (!isValidCloseCode(code)) return DataError.InvalidCloseCode;
        const desc = payload[2..];
        if (!std.unicode.utf8ValidateSlice(desc)) return DataError.InvalidUtf8;
        return CloseReason { code: code, description: desc };
    }

    /// Encodes the close reason into `dst` (must be at least `2 + description.len` bytes).
    pub fn encodePayload(dst: []u8): DataError!usize {
        const needed = 2 + _.description.len;
        if (needed > 125 || dst.len < needed) return DataError.SliceTooLarge;
        std.mem.writeInt(u16, dst[0..2], _.code, .big);
        if (_.description.len > 0) {
            @memcpy(dst[2..needed], _.description);
        }
        return needed;
    }

    pub fn eql(other: CloseReason): bool {
        return _.code == other.code && std.mem.eql(u8, _.description, other.description);
    }
}

/// A byte slice guaranteed to be at most 125 bytes long (for Ping, Pong, and Close frames).
pub struct ByteSlice125 {
    pub bytes: []const u8,

    pub static fn new(slice: []const u8): DataError!ByteSlice125 {
        if (slice.len > 125) return DataError.SliceTooLarge;
        return ByteSlice125 { bytes: slice };
    }

    pub static fn empty(): ByteSlice125 {
        return ByteSlice125 { bytes: "" };
    }

    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }
}

/// Discriminator for WebSocket application data frames (Text vs Binary).
pub enum DataKind {
    Binary,
    Text,
}

/// Received WebSocket application message payload metadata & slice.
pub struct Data {
    pub kind: DataKind,
    pub bytes: []const u8,

    pub static fn binary(b: []const u8): Data {
        return Data { kind: .Binary, bytes: b };
    }

    pub static fn text(s: []const u8): Data {
        return Data { kind: .Text, bytes: s };
    }

    pub fn isBinary(): bool {
        return _.kind == .Binary;
    }

    pub fn isText(): bool {
        return _.kind == .Text;
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    pub fn asText(): ([]const u8)? {
        if (_.kind == .Text) return _.bytes;
        return null;
    }
}

/// Kind of incoming WebSocket event returned by `Receiver`.
pub enum IncomingKind {
    Data,
    Pong,
    Closed,
}

/// An incoming WebSocket event: application data, pong control frame, or peer close.
pub struct Incoming {
    pub kind: IncomingKind,
    pub data: Data,
    pub pong: []const u8,
    pub close_reason: CloseReason?,

    pub static fn fromData(d: Data): Incoming {
        return Incoming {
            kind: .Data,
            data: d,
            pong: "",
            close_reason: null,
        };
    }

    pub static fn fromPong(p: []const u8): Incoming {
        return Incoming {
            kind: .Pong,
            data: Data.binary(""),
            pong: p,
            close_reason: null,
        };
    }

    pub static fn fromClose(reason: CloseReason?): Incoming {
        return Incoming {
            kind: .Closed,
            data: Data.binary(""),
            pong: "",
            close_reason: reason,
        };
    }

    pub fn isData(): bool { return _.kind == .Data; }
    pub fn isPong(): bool { return _.kind == .Pong; }
    pub fn isClosed(): bool { return _.kind == .Closed; }
}
