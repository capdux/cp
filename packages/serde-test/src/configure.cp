// Readable and Compact configuration wrappers for serde-test.
// Mirrors crates.io/serde_test src/configure.rs.

const std = @import("std");
import { Token, TokenBuilder } from "./token.cp";
import { SerdeTestError, SerdeError } from "./error.cp";
import { Serializer, TokenRecorder } from "./ser.cp";
import { Deserializer } from "./de.cp";

pub enum ConfigureMode {
    Default,
    Readable,
    Compact,
}

/// Wrapper forcing `isHumanReadable() == true` during serialization/deserialization.
pub fn Readable(comptime T: type): type {
    return struct {
        pub value: T;

        pub static fn init(val: T): @This() {
            return @This(){ .value = val };
        }

        pub fn inner(): T {
            return _.value;
        }

        pub fn isHumanReadable(): bool {
            * = _;
            return true;
        }

        pub fn mode(): ConfigureMode {
            * = _;
            return .Readable;
        }

        pub fn eql(other: @This()): bool {
            if (@hasDecl(T, "eql")) {
                return _.value.eql(other.value);
            }
            return std.meta.eql(_.value, other.value);
        }

        pub fn serialize(ser: *Serializer): !void {
            const prev = ser.isHumanReadable();
            ser.setHumanReadable(true);
            defer ser.setHumanReadable(prev);
            return _.value.serialize(ser);
        }

        pub static fn deserialize(de: *Deserializer): !@This() {
            const prev = de.isHumanReadable();
            de.setHumanReadable(true);
            defer de.setHumanReadable(prev);
            const innerVal = try T.deserialize(de);
            return @This(){ .value = innerVal };
        }
    };
}

/// Wrapper forcing `isHumanReadable() == false` during serialization/deserialization.
pub fn Compact(comptime T: type): type {
    return struct {
        pub value: T;

        pub static fn init(val: T): @This() {
            return @This(){ .value = val };
        }

        pub fn inner(): T {
            return _.value;
        }

        pub fn isHumanReadable(): bool {
            * = _;
            return false;
        }

        pub fn mode(): ConfigureMode {
            * = _;
            return .Compact;
        }

        pub fn eql(other: @This()): bool {
            if (@hasDecl(T, "eql")) {
                return _.value.eql(other.value);
            }
            return std.meta.eql(_.value, other.value);
        }

        pub fn serialize(ser: *Serializer): !void {
            const prev = ser.isHumanReadable();
            ser.setHumanReadable(false);
            defer ser.setHumanReadable(prev);
            return _.value.serialize(ser);
        }

        pub static fn deserialize(de: *Deserializer): !@This() {
            const prev = de.isHumanReadable();
            de.setHumanReadable(false);
            defer de.setHumanReadable(prev);
            const innerVal = try T.deserialize(de);
            return @This(){ .value = innerVal };
        }
    };
}

/// Convenience helper equivalent to `value.readable()` in serde_test.
pub fn readable(value: anytype): Readable(@TypeOf(value)) {
    return Readable(@TypeOf(value)).init(value);
}

/// Convenience helper equivalent to `value.compact()` in serde_test.
pub fn compact(value: anytype): Compact(@TypeOf(value)) {
    return Compact(@TypeOf(value)).init(value);
}

/// ConfiguredSerializer wraps a Serializer with an explicit ConfigureMode.
pub struct ConfiguredSerializer {
    pub inner: Serializer;
    pub mode: ConfigureMode;

    pub static fn init(tokens: []const Token, mode: ConfigureMode): ConfiguredSerializer {
        const hr = switch (mode) {
            .Default => true,
            .Readable => true,
            .Compact => false,
        };
        return ConfiguredSerializer{
            .inner = Serializer.initWithMode(tokens, hr),
            .mode = mode,
        };
    }

    pub fn isHumanReadable(): bool {
        return _.inner.isHumanReadable();
    }

    pub fn remaining(): usize {
        return _.inner.remaining();
    }

    pub fn isFinished(): bool {
        return _.inner.isFinished();
    }

    pub fn lastError(): SerdeTestError {
        return _.inner.lastError;
    }
}

/// ConfiguredDeserializer wraps a Deserializer with an explicit ConfigureMode.
pub struct ConfiguredDeserializer {
    pub inner: Deserializer;
    pub mode: ConfigureMode;

    pub static fn init(tokens: []const Token, mode: ConfigureMode): ConfiguredDeserializer {
        const hr = switch (mode) {
            .Default => true,
            .Readable => true,
            .Compact => false,
        };
        return ConfiguredDeserializer{
            .inner = Deserializer.initWithMode(tokens, hr),
            .mode = mode,
        };
    }

    pub fn isHumanReadable(): bool {
        return _.inner.isHumanReadable();
    }

    pub fn remaining(): usize {
        return _.inner.remaining();
    }

    pub fn isFinished(): bool {
        return _.inner.isFinished();
    }

    pub fn lastError(): SerdeTestError {
        return _.inner.lastError;
    }
}

/// Primitive Serde helper wrappers for testing standard scalar types directly with assertTokens.
pub struct SerBool {
    pub v: bool;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeBool(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerBool {
        return SerBool{ .v = try de.deserializeBool() };
    }

    pub fn eql(other: SerBool): bool {
        return _.v == other.v;
    }
}

pub struct SerI32 {
    pub v: i32;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeI32(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerI32 {
        return SerI32{ .v = try de.deserializeI32() };
    }

    pub fn eql(other: SerI32): bool {
        return _.v == other.v;
    }
}

pub struct SerI64 {
    pub v: i64;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeI64(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerI64 {
        return SerI64{ .v = try de.deserializeI64() };
    }

    pub fn eql(other: SerI64): bool {
        return _.v == other.v;
    }
}

pub struct SerU32 {
    pub v: u32;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeU32(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerU32 {
        return SerU32{ .v = try de.deserializeU32() };
    }

    pub fn eql(other: SerU32): bool {
        return _.v == other.v;
    }
}

pub struct SerU64 {
    pub v: u64;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeU64(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerU64 {
        return SerU64{ .v = try de.deserializeU64() };
    }

    pub fn eql(other: SerU64): bool {
        return _.v == other.v;
    }
}

pub struct SerF64 {
    pub v: f64;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeF64(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerF64 {
        return SerF64{ .v = try de.deserializeF64() };
    }

    pub fn eql(other: SerF64): bool {
        return _.v == other.v or (std.math.isNan(_.v) and std.math.isNan(other.v));
    }
}

pub struct SerChar {
    pub v: u21;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeChar(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerChar {
        return SerChar{ .v = try de.deserializeChar() };
    }

    pub fn eql(other: SerChar): bool {
        return _.v == other.v;
    }
}

pub struct SerStr {
    pub v: string;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeStr(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerStr {
        return SerStr{ .v = try de.deserializeStr() };
    }

    pub fn eql(other: SerStr): bool {
        return std.mem.eql(u8, _.v, other.v);
    }
}

pub struct SerBytes {
    pub v: []const u8;

    pub fn serialize(ser: *Serializer): !void {
        return ser.serializeBytes(_.v);
    }

    pub static fn deserialize(de: *Deserializer): !SerBytes {
        return SerBytes{ .v = try de.deserializeBytes() };
    }

    pub fn eql(other: SerBytes): bool {
        return std.mem.eql(u8, _.v, other.v);
    }
}

pub struct SerUnit {
    pub fn serialize(ser: *Serializer): !void {
        * = _;
        return ser.serializeUnit();
    }

    pub static fn deserialize(de: *Deserializer): !SerUnit {
        try de.deserializeUnit();
        return SerUnit{};
    }

    pub fn eql(other: SerUnit): bool {
        * = _;
        * = other;
        return true;
    }
}

/// Wrapper that serializes differently depending on `isHumanReadable()` (for testing Readable/Compact).
pub struct AdaptiveValue {
    pub id: u32;
    pub label: string;

    pub fn serialize(ser: *Serializer): !void {
        if (ser.isHumanReadable()) {
            return ser.serializeStr(_.label);
        }
        return ser.serializeU32(_.id);
    }

    pub static fn deserialize(de: *Deserializer): !AdaptiveValue {
        if (de.isHumanReadable()) {
            const lbl = try de.deserializeStr();
            return AdaptiveValue{ .id = 0, .label = lbl };
        }
        const id = try de.deserializeU32();
        return AdaptiveValue{ .id = id, .label = "" };
    }

    pub fn eql(other: AdaptiveValue): bool {
        return _.id == other.id and std.mem.eql(u8, _.label, other.label);
    }
}

/// Records a token stream by serializing a value via TokenRecorder helpers.
pub fn recordPrimitives(allocator: std.mem.Allocator, tokens: []const Token): !TokenBuilder {
    let tb = TokenBuilder.init(allocator);
    errdefer tb.deinit();
    let i: usize = 0;
    while (i < tokens.len) : (i += 1) {
        try tb.push(tokens[i]);
    }
    return tb;
}

pub fn createRecorder(allocator: std.mem.Allocator, mode: ConfigureMode): TokenRecorder {
    const hr = switch (mode) {
        .Default => true,
        .Readable => true,
        .Compact => false,
    };
    return TokenRecorder.initWithMode(allocator, hr);
}
