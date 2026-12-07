// Type definitions for CP

export error SerdeNanosError { InvalidFormat, NegativeDuration, Overflow, UnexpectedEof, TrailingCharacters }

export class Duration {
    secs: u64,
    nanos: u32,
    fn zero(): Duration;
    fn new(secs: u64, nanos: u32): Duration;
    fn fromSecs(secs: u64): Duration;
    fn fromMillis(millis: u64): Duration;
    fn fromMicros(micros: u64): Duration;
    fn fromNanos(total_nanos: u64): Duration;
    fn asNanos(): u128;
    fn asNanosI64(): !i64;
    fn asSecs(): u64;
    fn subsecNanos(): u32;
    fn eql(other: Duration): bool;
}

export class SignedDuration {
    total_nanos: i64,
    fn zero(): SignedDuration;
    fn nanoseconds(nanos: i64): SignedDuration;
    fn seconds(secs: i64): !SignedDuration;
    fn numNanoseconds(): i64?;
    fn eql(other: SignedDuration): bool;
}

export class JsonSerializer {
    buf: std.ArrayList(u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): JsonSerializer;
    fn deinit(_: auto);
    fn serializeI64(_: auto, value: i64): !void;
    fn serializeNone(_: auto): !void;
    fn serializeSeqI64(_: auto, values: &[]i64): !void;
    fn toOwnedSlice(_: auto): ![]u8;
}

export class JsonDeserializer {
    input: &[]u8,
    pos: usize,
    fn init(input: &[]u8): JsonDeserializer;
    fn skipWhitespace(_: auto);
    fn expectEnd(_: auto): !void;
    fn consumeNull(_: auto): bool;
    fn deserializeI64(_: auto): !i64;
    fn deserializeU64(_: auto): !u64;
}

export fn serializeDuration(dur: Duration, serializer: &mut JsonSerializer): !void;
export fn serializeOptionDuration(opt_dur: Duration?, serializer: &mut JsonSerializer): !void;
export fn serializeSliceDuration(durations: &[]Duration, serializer: &mut JsonSerializer): !void;
export fn serializeSignedDuration(dur: SignedDuration, serializer: &mut JsonSerializer): !void;
export fn serializeOptionSignedDuration(opt_dur: SignedDuration?, serializer: &mut JsonSerializer): !void;
export fn serializeSliceSignedDuration(durations: &[]SignedDuration, serializer: &mut JsonSerializer): !void;
export fn deserializeDuration(deserializer: &mut JsonDeserializer): !Duration;
export fn deserializeOptionDuration(deserializer: &mut JsonDeserializer): !Duration?;
export fn deserializeVecDuration(allocator: std.mem.Allocator, deserializer: &mut JsonDeserializer): ![]Duration;
export fn deserializeSignedDuration(deserializer: &mut JsonDeserializer): !SignedDuration;
export fn deserializeOptionSignedDuration(deserializer: &mut JsonDeserializer): !SignedDuration?;
export fn deserializeVecSignedDuration(allocator: std.mem.Allocator, deserializer: &mut JsonDeserializer): ![]SignedDuration;
export fn toJson(allocator: std.mem.Allocator, dur: Duration): ![]u8;
export fn fromJson(input: &[]u8): !Duration;
