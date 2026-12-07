// Source: crates.io/serde_nanos@0.1.4 (https://github.com/caspervonb/serde_nanos, MIT OR Apache-2.0) | Upstream LOC: 385 -> CP LOC: 465 (120.8%)
//
// A serde wrapper that can be used to serialize timestamps and durations as
// nanoseconds.
//
// Often useful together with JSON serialization to communicate with JSON
// protocols.
//
// Ported 1:1 from Rust `serde_nanos` 0.1.4 to pure CP.
const std = @import("std");

/// Number of nanoseconds in one second (`1_000_000_000`).
pub const NANOS_PER_SEC: u64 = 1_000_000_000;

/// Number of nanoseconds in one millisecond (`1_000_000`).
pub const NANOS_PER_MILLI: u64 = 1_000_000;

/// Number of nanoseconds in one microsecond (`1_000`).
pub const NANOS_PER_MICRO: u64 = 1_000;

/// Errors that can occur during nanosecond serialization or deserialization.
pub error SerdeNanosError {
    /// Input does not represent a valid integer, null, or sequence.
    InvalidFormat,
    /// Encountered a negative nanosecond value when deserializing an unsigned `Duration`.
    NegativeDuration,
    /// Duration exceeds the representable `i64` nanosecond range.
    Overflow,
    /// Unexpected end of input while parsing JSON.
    UnexpectedEof,
    /// Trailing non-whitespace bytes after a parsed JSON value.
    TrailingCharacters,
}

/// Unsigned duration mirroring Rust `std::time::Duration` (seconds + subsec nanoseconds).
pub struct Duration {
    pub secs: u64,
    pub nanos: u32,

    /// Zero duration.
    pub static fn zero(): Duration {
        return Duration { secs: 0, nanos: 0 };
    }

    /// Construct a `Duration` from whole seconds and additional nanoseconds (normalizing overflow).
    pub static fn new(secs: u64, nanos: u32): Duration {
        const extra_secs = @as(u64, nanos) / NANOS_PER_SEC;
        const rem_nanos = @as(u32, @intCast(@as(u64, nanos) % NANOS_PER_SEC));
        return Duration {
            secs: secs + extra_secs,
            nanos: rem_nanos,
        };
    }

    /// Construct a `Duration` from a total count of seconds.
    pub static fn fromSecs(secs: u64): Duration {
        return Duration { secs: secs, nanos: 0 };
    }

    /// Construct a `Duration` from a total count of milliseconds.
    pub static fn fromMillis(millis: u64): Duration {
        return Duration {
            secs: millis / 1000,
            nanos: @as(u32, @intCast((millis % 1000) * NANOS_PER_MILLI)),
        };
    }

    /// Construct a `Duration` from a total count of microseconds.
    pub static fn fromMicros(micros: u64): Duration {
        return Duration {
            secs: micros / 1_000_000,
            nanos: @as(u32, @intCast((micros % 1_000_000) * NANOS_PER_MICRO)),
        };
    }

    /// Construct a `Duration` from a total count of nanoseconds (`u64`).
    pub static fn fromNanos(total_nanos: u64): Duration {
        return Duration {
            secs: total_nanos / NANOS_PER_SEC,
            nanos: @as(u32, @intCast(total_nanos % NANOS_PER_SEC)),
        };
    }

    /// Return the total number of nanoseconds as `u128`.
    pub fn asNanos(): u128 {
        return @as(u128, _.secs) * @as(u128, NANOS_PER_SEC) + @as(u128, _.nanos);
    }

    /// Return the total number of nanoseconds as signed `i64` (matching upstream `self.as_nanos() as i64`).
    pub fn asNanosI64(): !i64 {
        const total = _.asNanos();
        if (total > @as(u128, @intCast(std.math.maxInt(i64)))) {
            return SerdeNanosError.Overflow;
        }
        return @as(i64, @intCast(total));
    }

    /// Return whole seconds component.
    pub fn asSecs(): u64 {
        return _.secs;
    }

    /// Return subsecond nanoseconds component (`0..999_999_999`).
    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    /// Equality comparison.
    pub fn eql(other: Duration): bool {
        return _.secs == other.secs && _.nanos == other.nanos;
    }
}

/// Signed duration mirroring Rust `chrono::Duration` (represented directly in signed nanoseconds).
pub struct SignedDuration {
    pub total_nanos: i64,

    /// Zero signed duration.
    pub static fn zero(): SignedDuration {
        return SignedDuration { total_nanos: 0 };
    }

    /// Construct a `SignedDuration` from nanoseconds (mirrors `chrono::Duration::nanoseconds`).
    pub static fn nanoseconds(nanos: i64): SignedDuration {
        return SignedDuration { total_nanos: nanos };
    }

    /// Construct a `SignedDuration` from seconds.
    pub static fn seconds(secs: i64): !SignedDuration {
        const res = @mulWithOverflow(secs, @as(i64, @intCast(NANOS_PER_SEC)));
        if (res[1] != 0) {
            return SerdeNanosError.Overflow;
        }
        return SignedDuration { total_nanos: res[0] };
    }

    /// Return total nanoseconds if representable (mirrors `chrono::Duration::num_nanoseconds`).
    pub fn numNanoseconds(): i64? {
        return _.total_nanos;
    }

    /// Equality comparison.
    pub fn eql(other: SignedDuration): bool {
        return _.total_nanos == other.total_nanos;
    }
}

/// JSON serializer for nanosecond durations (supports single values, optional values, and sequences).
pub struct JsonSerializer {
    pub buf: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,

    /// Create a new empty `JsonSerializer`.
    pub static fn init(allocator: std.mem.Allocator): JsonSerializer {
        return JsonSerializer {
            buf: std.ArrayList(u8).empty,
            allocator: allocator,
        };
    }

    /// Release the internal buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Serialize an `i64` integer in base 10.
    pub fn serializeI64(*_, value: i64): !void {
        let tmp: [32]u8 = [0; 32];
        const s = std.fmt.bufPrint(&tmp, "{d}", .{value}) catch return SerdeNanosError.Overflow;
        try _.buf.appendSlice(_.allocator, s);
    }

    /// Serialize JSON `null` (mirrors `Serializer::serialize_none`).
    pub fn serializeNone(*_): !void {
        try _.buf.appendSlice(_.allocator, "null");
    }

    /// Serialize a sequence of `i64` nanosecond values as a JSON array `[a,b,...]`.
    pub fn serializeSeqI64(*_, values: []const i64): !void {
        try _.buf.append(_.allocator, '[');
        let i: usize = 0;
        while (i < values.len) {
            if (i > 0) {
                try _.buf.append(_.allocator, ',');
            }
            try _.serializeI64(values[i]);
            i += 1;
        }
        try _.buf.append(_.allocator, ']');
    }

    /// Return the serialized bytes as an owned slice and reset the serializer buffer.
    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.allocator);
    }
}

/// JSON deserializer for nanosecond durations (supports single values, optional values, and sequences).
pub struct JsonDeserializer {
    pub input: []const u8,
    pub pos: usize,

    /// Create a new `JsonDeserializer` over a JSON UTF-8 slice.
    pub static fn init(input: []const u8): JsonDeserializer {
        return JsonDeserializer {
            input: input,
            pos: 0,
        };
    }

    /// Skip ASCII whitespace characters.
    pub fn skipWhitespace(*_) {
        while (_.pos < _.input.len) {
            const c = _.input[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    /// Ensure no trailing non-whitespace bytes remain.
    pub fn expectEnd(*_): !void {
        _.skipWhitespace();
        if (_.pos != _.input.len) {
            return SerdeNanosError.TrailingCharacters;
        }
    }

    /// Check whether the next non-whitespace token is JSON `null` and consume it if so.
    pub fn consumeNull(*_): bool {
        _.skipWhitespace();
        if (_.pos + 4 <= _.input.len && std.mem.eql(u8, _.input[_.pos..(_.pos + 4)], "null")) {
            _.pos += 4;
            return true;
        }
        return false;
    }

    /// Parse a JSON signed 64-bit integer.
    pub fn deserializeI64(*_): !i64 {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return SerdeNanosError.UnexpectedEof;
        }
        const start = _.pos;
        if (_.input[_.pos] == '-') {
            _.pos += 1;
        }
        const digits_start = _.pos;
        while (_.pos < _.input.len && _.input[_.pos] >= '0' && _.input[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos == digits_start) {
            return SerdeNanosError.InvalidFormat;
        }
        return std.fmt.parseInt(i64, _.input[start.._.pos], 10) catch SerdeNanosError.Overflow;
    }

    /// Parse a JSON unsigned 64-bit integer.
    pub fn deserializeU64(*_): !u64 {
        _.skipWhitespace();
        if (_.pos >= _.input.len) {
            return SerdeNanosError.UnexpectedEof;
        }
        if (_.input[_.pos] == '-') {
            return SerdeNanosError.NegativeDuration;
        }
        const start = _.pos;
        while (_.pos < _.input.len && _.input[_.pos] >= '0' && _.input[_.pos] <= '9') {
            _.pos += 1;
        }
        if (_.pos == start) {
            return SerdeNanosError.InvalidFormat;
        }
        return std.fmt.parseInt(u64, _.input[start.._.pos], 10) catch SerdeNanosError.Overflow;
    }
}

/// Serialize a `Duration` as an `i64` nanosecond count using `serializer`.
/// Mirrors `serde_nanos::serialize` for `std::time::Duration`.
pub fn serializeDuration(dur: Duration, serializer: *JsonSerializer): !void {
    const nanos = try dur.asNanosI64();
    try serializer.serializeI64(nanos);
}

/// Serialize an `Duration?` as an `i64` nanosecond count or JSON `null`.
/// Mirrors `serde_nanos::serialize` for `Option<std::time::Duration>`.
pub fn serializeOptionDuration(opt_dur: Duration?, serializer: *JsonSerializer): !void {
    if (d := opt_dur) {
        try serializeDuration(d, serializer);
    } else {
        try serializer.serializeNone();
    }
}

/// Serialize a slice of `Duration` values as a JSON array of `i64` nanoseconds.
/// Mirrors `serde_nanos::serialize` for `Vec<std::time::Duration>`.
pub fn serializeSliceDuration(durations: []const Duration, serializer: *JsonSerializer): !void {
    try serializer.buf.append(serializer.allocator, '[');
    let i: usize = 0;
    while (i < durations.len) {
        if (i > 0) {
            try serializer.buf.append(serializer.allocator, ',');
        }
        const nanos = try durations[i].asNanosI64();
        try serializer.serializeI64(nanos);
        i += 1;
    }
    try serializer.buf.append(serializer.allocator, ']');
}

/// Serialize a `SignedDuration` (chrono-compatible) as an `i64` nanosecond count.
pub fn serializeSignedDuration(dur: SignedDuration, serializer: *JsonSerializer): !void {
    const nanos = dur.numNanoseconds() ?? return SerdeNanosError.Overflow;
    try serializer.serializeI64(nanos);
}

/// Serialize a `SignedDuration?` as an `i64` nanosecond count or JSON `null`.
pub fn serializeOptionSignedDuration(opt_dur: SignedDuration?, serializer: *JsonSerializer): !void {
    if (d := opt_dur) {
        try serializeSignedDuration(d, serializer);
    } else {
        try serializer.serializeNone();
    }
}

/// Serialize a slice of `SignedDuration` values as a JSON array of `i64` nanoseconds.
pub fn serializeSliceSignedDuration(durations: []const SignedDuration, serializer: *JsonSerializer): !void {
    try serializer.buf.append(serializer.allocator, '[');
    let i: usize = 0;
    while (i < durations.len) {
        if (i > 0) {
            try serializer.buf.append(serializer.allocator, ',');
        }
        const nanos = durations[i].numNanoseconds() ?? return SerdeNanosError.Overflow;
        try serializer.serializeI64(nanos);
        i += 1;
    }
    try serializer.buf.append(serializer.allocator, ']');
}

/// Deserialize a `Duration` from a nanosecond integer via `deserializer`.
/// Mirrors `serde_nanos::deserialize` for `std::time::Duration`.
pub fn deserializeDuration(deserializer: *JsonDeserializer): !Duration {
    const nanos = try deserializer.deserializeU64();
    return Duration.fromNanos(nanos);
}

/// Deserialize a `Duration?` from a nanosecond integer or JSON `null`.
/// Mirrors `OptionVisitor` in `serde_nanos::de`.
pub fn deserializeOptionDuration(deserializer: *JsonDeserializer): !Duration? {
    if (deserializer.consumeNull()) {
        return null;
    }
    return try deserializeDuration(deserializer);
}

/// Deserialize an owned slice of `Duration` values from a JSON array of nanoseconds.
/// Mirrors `VecVisitor` in `serde_nanos::de`.
pub fn deserializeVecDuration(allocator: std.mem.Allocator, deserializer: *JsonDeserializer): ![]Duration {
    deserializer.skipWhitespace();
    if (deserializer.pos >= deserializer.input.len || deserializer.input[deserializer.pos] != '[') {
        return SerdeNanosError.InvalidFormat;
    }
    deserializer.pos += 1;

    let list = std.ArrayList(Duration).empty;
    errdefer list.deinit(allocator);

    deserializer.skipWhitespace();
    if (deserializer.pos < deserializer.input.len && deserializer.input[deserializer.pos] == ']') {
        deserializer.pos += 1;
        return list.toOwnedSlice(allocator);
    }

    while (true) {
        const d = try deserializeDuration(deserializer);
        try list.append(allocator, d);
        deserializer.skipWhitespace();
        if (deserializer.pos >= deserializer.input.len) {
            return SerdeNanosError.UnexpectedEof;
        }
        const ch = deserializer.input[deserializer.pos];
        if (ch == ',') {
            deserializer.pos += 1;
        } else if (ch == ']') {
            deserializer.pos += 1;
            break;
        } else {
            return SerdeNanosError.InvalidFormat;
        }
    }

    return list.toOwnedSlice(allocator);
}

/// Deserialize a `SignedDuration` (chrono-compatible) from a signed nanosecond integer.
pub fn deserializeSignedDuration(deserializer: *JsonDeserializer): !SignedDuration {
    const nanos = try deserializer.deserializeI64();
    return SignedDuration.nanoseconds(nanos);
}

/// Deserialize a `SignedDuration?` from a signed nanosecond integer or JSON `null`.
pub fn deserializeOptionSignedDuration(deserializer: *JsonDeserializer): !SignedDuration? {
    if (deserializer.consumeNull()) {
        return null;
    }
    return try deserializeSignedDuration(deserializer);
}

/// Deserialize an owned slice of `SignedDuration` values from a JSON array of signed nanoseconds.
pub fn deserializeVecSignedDuration(allocator: std.mem.Allocator, deserializer: *JsonDeserializer): ![]SignedDuration {
    deserializer.skipWhitespace();
    if (deserializer.pos >= deserializer.input.len || deserializer.input[deserializer.pos] != '[') {
        return SerdeNanosError.InvalidFormat;
    }
    deserializer.pos += 1;

    let list = std.ArrayList(SignedDuration).empty;
    errdefer list.deinit(allocator);

    deserializer.skipWhitespace();
    if (deserializer.pos < deserializer.input.len && deserializer.input[deserializer.pos] == ']') {
        deserializer.pos += 1;
        return list.toOwnedSlice(allocator);
    }

    while (true) {
        const d = try deserializeSignedDuration(deserializer);
        try list.append(allocator, d);
        deserializer.skipWhitespace();
        if (deserializer.pos >= deserializer.input.len) {
            return SerdeNanosError.UnexpectedEof;
        }
        const ch = deserializer.input[deserializer.pos];
        if (ch == ',') {
            deserializer.pos += 1;
        } else if (ch == ']') {
            deserializer.pos += 1;
            break;
        } else {
            return SerdeNanosError.InvalidFormat;
        }
    }

    return list.toOwnedSlice(allocator);
}

/// Convenience helper: serialize a `Duration` directly to an owned JSON nanosecond string.
pub fn toJson(allocator: std.mem.Allocator, dur: Duration): ![]u8 {
    let ser = JsonSerializer.init(allocator);
    errdefer ser.deinit();
    try serializeDuration(dur, &ser);
    return ser.toOwnedSlice();
}

/// Convenience helper: deserialize a `Duration` directly from a JSON nanosecond string.
pub fn fromJson(input: []const u8): !Duration {
    let de = JsonDeserializer.init(input);
    const d = try deserializeDuration(&de);
    try de.expectEnd();
    return d;
}
