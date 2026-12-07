// Source: crates.io/serde_nanos@0.1.4 (https://github.com/caspervonb/serde_nanos, MIT OR Apache-2.0) | Upstream LOC: 385 -> CP LOC: 323 (83.9%)
const std = @import("std");

pub const NANOS_PER_SEC: u64 = 1_000_000_000;
pub const NANOS_PER_MILLI: u64 = 1_000_000;
pub const NANOS_PER_MICRO: u64 = 1_000;

pub error SerdeNanosError {
    InvalidFormat,
    NegativeDuration,
    Overflow,
    UnexpectedEof,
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

    /// Return the total number of nanoseconds as signed `i64`.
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

/// Signed duration mirroring Rust `chrono::Duration` (signed nanoseconds).
pub struct SignedDuration {
    pub total_nanos: i64,

    /// Zero signed duration.
    pub static fn zero(): SignedDuration {
        return SignedDuration { total_nanos: 0 };
    }

    /// Construct a `SignedDuration` from nanoseconds.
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

    /// Return total nanoseconds if representable.
    pub fn numNanoseconds(): i64? {
        return _.total_nanos;
    }

    /// Equality comparison.
    pub fn eql(other: SignedDuration): bool {
        return _.total_nanos == other.total_nanos;
    }
}

/// JSON serializer for nanosecond durations (single values, optionals, and sequences).
pub struct JsonSerializer {
    pub buf: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): JsonSerializer {
        return JsonSerializer { buf: std.ArrayList(u8).empty, allocator: allocator };
    }

    pub fn deinit(*_) { _.buf.deinit(_.allocator); }

    pub fn serializeI64(*_, value: i64): !void {
        let tmp: [32]u8 = [0; 32];
        const s = std.fmt.bufPrint(&tmp, "{d}", .{value}) catch return SerdeNanosError.Overflow;
        try _.buf.appendSlice(_.allocator, s);
    }

    pub fn serializeNone(*_): !void { try _.buf.appendSlice(_.allocator, "null"); }

    pub fn serializeSeqI64(*_, values: []const i64): !void {
        try _.buf.append(_.allocator, '[');
        let i: usize = 0;
        while (i < values.len) {
            if (i > 0) { try _.buf.append(_.allocator, ','); }
            try _.serializeI64(values[i]);
            i += 1;
        }
        try _.buf.append(_.allocator, ']');
    }

    pub fn toOwnedSlice(*_): ![]u8 { return _.buf.toOwnedSlice(_.allocator); }
}

/// JSON deserializer for nanosecond durations (single values, optionals, and sequences).
pub struct JsonDeserializer {
    pub input: []const u8,
    pub pos: usize,

    pub static fn init(input: []const u8): JsonDeserializer {
        return JsonDeserializer { input: input, pos: 0 };
    }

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

    pub fn expectEnd(*_): !void {
        _.skipWhitespace();
        if (_.pos != _.input.len) { return SerdeNanosError.TrailingCharacters; }
    }

    pub fn consumeNull(*_): bool {
        _.skipWhitespace();
        if (_.pos + 4 <= _.input.len && std.mem.eql(u8, _.input[_.pos..(_.pos + 4)], "null")) {
            _.pos += 4;
            return true;
        }
        return false;
    }

    pub fn deserializeI64(*_): !i64 {
        _.skipWhitespace();
        if (_.pos >= _.input.len) { return SerdeNanosError.UnexpectedEof; }
        const start = _.pos;
        if (_.input[_.pos] == '-') { _.pos += 1; }
        const digits_start = _.pos;
        while (_.pos < _.input.len && _.input[_.pos] >= '0' && _.input[_.pos] <= '9') { _.pos += 1; }
        if (_.pos == digits_start) { return SerdeNanosError.InvalidFormat; }
        return std.fmt.parseInt(i64, _.input[start.._.pos], 10) catch SerdeNanosError.Overflow;
    }

    pub fn deserializeU64(*_): !u64 {
        _.skipWhitespace();
        if (_.pos >= _.input.len) { return SerdeNanosError.UnexpectedEof; }
        if (_.input[_.pos] == '-') { return SerdeNanosError.NegativeDuration; }
        const start = _.pos;
        while (_.pos < _.input.len && _.input[_.pos] >= '0' && _.input[_.pos] <= '9') { _.pos += 1; }
        if (_.pos == start) { return SerdeNanosError.InvalidFormat; }
        return std.fmt.parseInt(u64, _.input[start.._.pos], 10) catch SerdeNanosError.Overflow;
    }
}

pub fn serializeDuration(dur: Duration, serializer: *JsonSerializer): !void {
    try serializer.serializeI64(try dur.asNanosI64());
}

pub fn serializeOptionDuration(opt_dur: Duration?, serializer: *JsonSerializer): !void {
    if (d := opt_dur) { try serializeDuration(d, serializer); } else { try serializer.serializeNone(); }
}

pub fn serializeSliceDuration(durations: []const Duration, serializer: *JsonSerializer): !void {
    try serializer.buf.append(serializer.allocator, '[');
    let i: usize = 0;
    while (i < durations.len) {
        if (i > 0) { try serializer.buf.append(serializer.allocator, ','); }
        try serializeDuration(durations[i], serializer);
        i += 1;
    }
    try serializer.buf.append(serializer.allocator, ']');
}

pub fn serializeSignedDuration(dur: SignedDuration, serializer: *JsonSerializer): !void {
    const nanos = dur.numNanoseconds() ?? return SerdeNanosError.Overflow;
    try serializer.serializeI64(nanos);
}

pub fn serializeOptionSignedDuration(opt_dur: SignedDuration?, serializer: *JsonSerializer): !void {
    if (d := opt_dur) { try serializeSignedDuration(d, serializer); } else { try serializer.serializeNone(); }
}

pub fn serializeSliceSignedDuration(durations: []const SignedDuration, serializer: *JsonSerializer): !void {
    try serializer.buf.append(serializer.allocator, '[');
    let i: usize = 0;
    while (i < durations.len) {
        if (i > 0) { try serializer.buf.append(serializer.allocator, ','); }
        try serializeSignedDuration(durations[i], serializer);
        i += 1;
    }
    try serializer.buf.append(serializer.allocator, ']');
}

pub fn deserializeDuration(deserializer: *JsonDeserializer): !Duration {
    return Duration.fromNanos(try deserializer.deserializeU64());
}

pub fn deserializeOptionDuration(deserializer: *JsonDeserializer): !Duration? {
    if (deserializer.consumeNull()) { return null; }
    return try deserializeDuration(deserializer);
}

pub fn deserializeSignedDuration(deserializer: *JsonDeserializer): !SignedDuration {
    return SignedDuration.nanoseconds(try deserializer.deserializeI64());
}

pub fn deserializeOptionSignedDuration(deserializer: *JsonDeserializer): !SignedDuration? {
    if (deserializer.consumeNull()) { return null; }
    return try deserializeSignedDuration(deserializer);
}

fn deserializeVec(comptime T: type, allocator: std.mem.Allocator, de: *JsonDeserializer, parseItem: *const fn (*JsonDeserializer) !T): ![]T {
    de.skipWhitespace();
    if (de.pos >= de.input.len || de.input[de.pos] != '[') { return SerdeNanosError.InvalidFormat; }
    de.pos += 1;
    let list = std.ArrayList(T).empty;
    errdefer list.deinit(allocator);
    de.skipWhitespace();
    if (de.pos < de.input.len && de.input[de.pos] == ']') {
        de.pos += 1;
        return list.toOwnedSlice(allocator);
    }
    while (true) {
        try list.append(allocator, try parseItem(de));
        de.skipWhitespace();
        if (de.pos >= de.input.len) { return SerdeNanosError.UnexpectedEof; }
        const ch = de.input[de.pos];
        if (ch == ',') {
            de.pos += 1;
        } else if (ch == ']') {
            de.pos += 1;
            break;
        } else {
            return SerdeNanosError.InvalidFormat;
        }
    }
    return list.toOwnedSlice(allocator);
}

pub fn deserializeVecDuration(allocator: std.mem.Allocator, deserializer: *JsonDeserializer): ![]Duration {
    return deserializeVec(Duration, allocator, deserializer, &deserializeDuration);
}

pub fn deserializeVecSignedDuration(allocator: std.mem.Allocator, deserializer: *JsonDeserializer): ![]SignedDuration {
    return deserializeVec(SignedDuration, allocator, deserializer, &deserializeSignedDuration);
}

pub fn toJson(allocator: std.mem.Allocator, dur: Duration): ![]u8 {
    let ser = JsonSerializer.init(allocator);
    errdefer ser.deinit();
    try serializeDuration(dur, &ser);
    return ser.toOwnedSlice();
}

pub fn fromJson(input: []const u8): !Duration {
    let de = JsonDeserializer.init(input);
    const d = try deserializeDuration(&de);
    try de.expectEnd();
    return d;
}
