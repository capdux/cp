// Type definitions for CP

import { Vec } from "cap:collections";
export enum ActorErrorKind {
    None,
    MissingClosingBracket,
    MissingOpeningBracket,
    SkippedPartsOverlap,
    InvalidTokenBytes,
    InvalidTimestamp,
    OutOfMemory
}

export class ActorError {
    kind: ActorErrorKind,
    message: &[]u8,
    input: &[]u8,
    fn ok(): ActorError;
    fn make(kind: ActorErrorKind, message: &[]u8, input: &[]u8): ActorError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class TimeBuf {
    buf: [TIME_BUF_CAPACITY]u8,
    len: usize,
    fn default(): TimeBuf;
    fn asStr(): &[]u8;
}

export class TimeResult {
    ok: bool,
    value: Time,
    err: ActorError,
    fn success(v: Time): TimeResult;
    fn failure(e: ActorError): TimeResult;
}

export class Time {
    seconds: SecondsSinceUnixEpoch,
    offset: OffsetInSeconds,
    fn default(): Time;
    fn new(seconds: SecondsSinceUnixEpoch, offset: OffsetInSeconds): Time;
    fn parse(raw: &[]u8): TimeResult;
    fn toStr(time_buf: &mut TimeBuf): &[]u8;
    fn size(): usize;
    fn eql(other: Time): bool;
    fn cmp(other: Time): i32;
}

export class TokenResult {
    ok: bool,
    value: &[]u8,
    err: ActorError,
}

export class IdentityRefResult {
    ok: bool,
    value: IdentityRef,
    err: ActorError,
}

export class SignatureRefResult {
    ok: bool,
    value: SignatureRef,
    err: ActorError,
}

export class SignatureResult {
    ok: bool,
    value: Signature,
    err: ActorError,
}

export class IdentityRef {
    name: &[]u8,
    email: &[]u8,
    fn default(): IdentityRef;
    fn new(name: &[]u8, email: &[]u8): IdentityRef;
    fn fromSignatureRef(sig: SignatureRef): IdentityRef;
    fn fromBytes(data: &[]u8): IdentityRefResult;
    fn fromBytesConsuming(data: &mut &[]u8): IdentityRefResult;
    fn toOwned(): Identity;
    fn trim(): IdentityRef;
    fn writeTo(out: &mut []u8): ActorError;
    fn size(): usize;
    fn eql(other: IdentityRef): bool;
    fn cmp(other: IdentityRef): i32;
}

export class Identity {
    name: []u8,
    email: []u8,
    fn default(): Identity;
    fn new(name: &[]u8, email: &[]u8): Identity;
    fn fromRef(other: IdentityRef): Identity;
    fn fromSignature(sig: Signature): Identity;
    fn deinit(_: auto);
    fn clone(): Identity;
    fn toRef(): IdentityRef;
    fn writeTo(out: &mut []u8): ActorError;
    fn size(): usize;
    fn eql(other: Identity): bool;
}

export class SignatureRef {
    name: &[]u8,
    email: &[]u8,
    time: &[]u8,
    fn default(): SignatureRef;
    fn new(name: &[]u8, email: &[]u8, time: &[]u8): SignatureRef;
    fn fromBytes(data: &[]u8): SignatureRefResult;
    fn fromBytesConsuming(data: &mut &[]u8): SignatureRefResult;
    fn toOwned(): SignatureResult;
    fn toOwnedLossy(): Signature;
    fn trim(): SignatureRef;
    fn actor(): IdentityRef;
    fn seconds(): SecondsSinceUnixEpoch;
    fn parseTime(): TimeResult;
    fn writeTo(out: &mut []u8): ActorError;
    fn size(): usize;
    fn eql(other: SignatureRef): bool;
    fn cmp(other: SignatureRef): i32;
}

export class Signature {
    name: []u8,
    email: []u8,
    time: Time,
    fn default(): Signature;
    fn new(name: &[]u8, email: &[]u8, time: Time): Signature;
    fn fromRef(other: SignatureRef): Signature;
    fn deinit(_: auto);
    fn clone(): Signature;
    fn toRef(time_buf: &mut TimeBuf): SignatureRef;
    fn actor(): IdentityRef;
    fn writeTo(out: &mut []u8): ActorError;
    fn size(): usize;
    fn eql(other: Signature): bool;
}

export fn validatedToken(token: &[]u8): TokenResult;
export fn isTimeByte(b: u8): bool;
export fn decodeIdentity(input: &mut &[]u8): IdentityRefResult;
export fn decode(input: &mut &[]u8): SignatureRefResult;
export fn appendBytes(dst: &mut []u8, src: &[]u8);
export fn trimAsciiWhitespace(s: &[]u8): &[]u8;
export fn isAsciiWhitespace(b: u8): bool;
export fn cmpBytes(a: &[]u8, b: &[]u8): i32;
export fn parseSignedI64Strict(s: &[]u8): i64?;
export fn parseRawTime(raw: &[]u8): TimeResult;
