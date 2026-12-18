// Source: crates.io/gix-actor@0.45.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 446 -> CP LOC: 534 (119.7%)
const std = @import("std");
import { CpVec } from "cap:col";

pub type SecondsSinceUnixEpoch = i64;
pub type OffsetInSeconds = i32;
pub const TIME_BUF_CAPACITY: usize = 64;

pub enum ActorErrorKind {
    None,
    MissingClosingBracket,
    MissingOpeningBracket,
    SkippedPartsOverlap,
    InvalidTokenBytes,
    InvalidTimestamp,
    OutOfMemory,
}

pub struct ActorError {
    pub kind: ActorErrorKind,
    pub message: []const u8,
    pub input: []const u8,

    pub static fn ok() -> ActorError {
        return ActorError{ kind: ActorErrorKind.None, message: "", input: "" };
    }

    pub static fn make(kind: ActorErrorKind, message: []const u8, input: []const u8) -> ActorError {
        return ActorError{ kind: kind, message: message, input: input };
    }

    pub fn isOk() -> bool {
        return _.kind == ActorErrorKind.None;
    }

    pub fn isErr() -> bool {
        return _.kind != ActorErrorKind.None;
    }
}

pub struct TimeBuf {
    pub buf: [TIME_BUF_CAPACITY]u8,
    pub len: usize,

    pub static fn default() -> TimeBuf {
        return TimeBuf{ buf: @splat(0), len: 0 };
    }

    pub fn asStr() -> []const u8 {
        return _.buf[0.._.len];
    }
}

pub struct TimeResult {
    pub ok: bool,
    pub value: Time,
    pub err: ActorError,

    pub static fn success(v: Time) -> TimeResult {
        return TimeResult{ ok: true, value: v, err: ActorError.ok() };
    }

    pub static fn failure(e: ActorError) -> TimeResult {
        return TimeResult{ ok: false, value: Time.default(), err: e };
    }
}

pub struct Time {
    pub seconds: SecondsSinceUnixEpoch,
    pub offset: OffsetInSeconds,

    pub static fn default() -> Time {
        return Time{ seconds: 0, offset: 0 };
    }

    pub static fn new(seconds: SecondsSinceUnixEpoch, offset: OffsetInSeconds) -> Time {
        return Time{ seconds: seconds, offset: offset };
    }

    pub static fn parse(raw: []const u8) -> TimeResult {
        return parseRawTime(raw);
    }

    pub fn toStr(time_buf: *TimeBuf) -> []const u8 {
        let off_neg = _.offset < 0;
        let abs_off: u64 = @intCast(if (off_neg) { -@as(i64, _.offset) } else { @as(i64, _.offset) });
        let total_mins: u64 = abs_off / 60;
        let sign_ch: u8 = if (off_neg) { '-' } else { '+' };
        let formatted = std.fmt.bufPrint(
            time_buf.buf[0..TIME_BUF_CAPACITY],
            "{d} {c}{d:0>2}{d:0>2}",
            .{ _.seconds, sign_ch, total_mins / 60, total_mins % 60 },
        ) catch {
            time_buf.len = 0;
            return "";
        };
        time_buf.len = formatted.len;
        return time_buf.buf[0..time_buf.len];
    }

    pub fn size() -> usize {
        let mut_buf = TimeBuf.default();
        return _.toStr(&mut_buf).len;
    }

    pub fn eql(other: Time) -> bool {
        return _.seconds == other.seconds && _.offset == other.offset;
    }

    pub fn cmp(other: Time) -> i32 {
        if (_.seconds < other.seconds) { return -1; }
        if (_.seconds > other.seconds) { return 1; }
        if (_.offset < other.offset) { return -1; }
        if (_.offset > other.offset) { return 1; }
        return 0;
    }
}

pub struct TokenResult {
    pub ok: bool,
    pub value: []const u8,
    pub err: ActorError,
}

pub struct IdentityRefResult {
    pub ok: bool,
    pub value: IdentityRef,
    pub err: ActorError,
}

pub struct SignatureRefResult {
    pub ok: bool,
    pub value: SignatureRef,
    pub err: ActorError,
}

pub struct SignatureResult {
    pub ok: bool,
    pub value: Signature,
    pub err: ActorError,
}

pub struct IdentityRef {
    pub name: []const u8,
    pub email: []const u8,

    pub static fn default() -> IdentityRef {
        return IdentityRef{ name: "", email: "" };
    }

    pub static fn new(name: []const u8, email: []const u8) -> IdentityRef {
        return IdentityRef{ name: name, email: email };
    }

    pub static fn fromSignatureRef(sig: SignatureRef) -> IdentityRef {
        return IdentityRef{ name: sig.name, email: sig.email };
    }

    pub static fn fromBytes(data: []const u8) -> IdentityRefResult {
        let mut_data = data;
        return decodeIdentity(&mut_data);
    }

    pub static fn fromBytesConsuming(data: *[]const u8) -> IdentityRefResult {
        return decodeIdentity(data);
    }

    pub fn toOwned() -> Identity {
        return Identity.new(_.name, _.email);
    }

    pub fn trim() -> IdentityRef {
        return IdentityRef{ name: trimWs(_.name), email: trimWs(_.email) };
    }

    pub fn writeTo(out: *CpVec<u8>) -> ActorError {
        let v_name = validatedToken(_.name);
        if (!v_name.ok) { return v_name.err; }
        let v_email = validatedToken(_.email);
        if (!v_email.ok) { return v_email.err; }
        appendBytes(out, v_name.value);
        appendBytes(out, " <");
        appendBytes(out, v_email.value);
        appendBytes(out, ">");
        return ActorError.ok();
    }

    pub fn size() -> usize {
        return _.name.len + 2 + _.email.len + 1;
    }

    pub fn eql(other: IdentityRef) -> bool {
        return std.mem.eql(u8, _.name, other.name) && std.mem.eql(u8, _.email, other.email);
    }

    pub fn cmp(other: IdentityRef) -> i32 {
        let c1 = cmpBytes(_.name, other.name);
        return if (c1 != 0) c1 else cmpBytes(_.email, other.email);
    }
}

pub struct Identity {
    pub name: CpVec<u8>,
    pub email: CpVec<u8>,

    pub static fn default() -> Identity {
        return Identity{ name: CpVec<u8>.new(), email: CpVec<u8>.new() };
    }

    pub static fn new(name: []const u8, email: []const u8) -> Identity {
        let mut_name = CpVec<u8>.new();
        appendBytes(&mut_name, name);
        let mut_email = CpVec<u8>.new();
        appendBytes(&mut_email, email);
        return Identity{ name: mut_name, email: mut_email };
    }

    pub static fn fromRef(other: IdentityRef) -> Identity {
        return Identity.new(other.name, other.email);
    }

    pub static fn fromSignature(sig: Signature) -> Identity {
        return Identity.new(sig.name.asSlice(), sig.email.asSlice());
    }

    pub fn deinit(*_) {
        _.name.deinit();
        _.email.deinit();
    }

    pub fn clone() -> Identity {
        return Identity.new(_.name.asSlice(), _.email.asSlice());
    }

    pub fn toRef() -> IdentityRef {
        return IdentityRef{ name: _.name.asSlice(), email: _.email.asSlice() };
    }

    pub fn writeTo(out: *CpVec<u8>) -> ActorError {
        return _.toRef().writeTo(out);
    }

    pub fn size() -> usize {
        return _.toRef().size();
    }

    pub fn eql(other: Identity) -> bool {
        return _.toRef().eql(other.toRef());
    }
}

pub struct SignatureRef {
    pub name: []const u8,
    pub email: []const u8,
    pub time: []const u8,

    pub static fn default() -> SignatureRef {
        return SignatureRef{ name: "", email: "", time: "" };
    }

    pub static fn new(name: []const u8, email: []const u8, time: []const u8) -> SignatureRef {
        return SignatureRef{ name: name, email: email, time: time };
    }

    pub static fn fromBytes(data: []const u8) -> SignatureRefResult {
        let mut_data = data;
        return decode(&mut_data);
    }

    pub static fn fromBytesConsuming(data: *[]const u8) -> SignatureRefResult {
        return decode(data);
    }

    pub fn toOwned() -> SignatureResult {
        let parsed = _.parseTime();
        if (!parsed.ok) {
            return SignatureResult{ ok: false, value: Signature.default(), err: parsed.err };
        }
        return SignatureResult{ ok: true, value: Signature.new(_.name, _.email, parsed.value), err: ActorError.ok() };
    }

    pub fn toOwnedLossy() -> Signature {
        let parsed = _.parseTime();
        return Signature.new(_.name, _.email, if (parsed.ok) { parsed.value } else { Time.default() });
    }

    pub fn trim() -> SignatureRef {
        return SignatureRef{ name: trimWs(_.name), email: trimWs(_.email), time: trimWs(_.time) };
    }

    pub fn actor() -> IdentityRef {
        return IdentityRef{ name: _.name, email: _.email };
    }

    pub fn seconds() -> SecondsSinceUnixEpoch {
        let trimmed = trimWs(_.time);
        if (trimmed.len == 0) { return 0; }
        let end = std.mem.indexOfScalar(u8, trimmed, ' ') ?? trimmed.len;
        return std.fmt.parseInt(i64, trimmed[0..end], 10) catch 0;
    }

    pub fn parseTime() -> TimeResult {
        return Time.parse(_.time);
    }

    pub fn writeTo(out: *CpVec<u8>) -> ActorError {
        let v_name = validatedToken(_.name);
        if (!v_name.ok) { return v_name.err; }
        let v_email = validatedToken(_.email);
        if (!v_email.ok) { return v_email.err; }
        let v_time = validatedToken(_.time);
        if (!v_time.ok) { return v_time.err; }
        appendBytes(out, v_name.value);
        appendBytes(out, " <");
        appendBytes(out, v_email.value);
        appendBytes(out, "> ");
        appendBytes(out, v_time.value);
        return ActorError.ok();
    }

    pub fn size() -> usize {
        return _.name.len + 2 + _.email.len + 2 + _.time.len;
    }

    pub fn eql(other: SignatureRef) -> bool {
        return std.mem.eql(u8, _.name, other.name)
            && std.mem.eql(u8, _.email, other.email)
            && std.mem.eql(u8, _.time, other.time);
    }

    pub fn cmp(other: SignatureRef) -> i32 {
        let c1 = cmpBytes(_.name, other.name);
        if (c1 != 0) { return c1; }
        let c2 = cmpBytes(_.email, other.email);
        return if (c2 != 0) c2 else cmpBytes(_.time, other.time);
    }
}

pub struct Signature {
    pub name: CpVec<u8>,
    pub email: CpVec<u8>,
    pub time: Time,

    pub static fn default() -> Signature {
        return Signature{ name: CpVec<u8>.new(), email: CpVec<u8>.new(), time: Time.default() };
    }

    pub static fn new(name: []const u8, email: []const u8, time: Time) -> Signature {
        let mut_name = CpVec<u8>.new();
        appendBytes(&mut_name, name);
        let mut_email = CpVec<u8>.new();
        appendBytes(&mut_email, email);
        return Signature{ name: mut_name, email: mut_email, time: time };
    }

    pub static fn fromRef(other: SignatureRef) -> Signature {
        return other.toOwnedLossy();
    }

    pub fn deinit(*_) {
        _.name.deinit();
        _.email.deinit();
    }

    pub fn clone() -> Signature {
        return Signature.new(_.name.asSlice(), _.email.asSlice(), _.time);
    }

    pub fn toRef(time_buf: *TimeBuf) -> SignatureRef {
        return SignatureRef{
            name: _.name.asSlice(),
            email: _.email.asSlice(),
            time: _.time.toStr(time_buf),
        };
    }

    pub fn actor() -> IdentityRef {
        return IdentityRef{ name: _.name.asSlice(), email: _.email.asSlice() };
    }

    pub fn writeTo(out: *CpVec<u8>) -> ActorError {
        let mut_buf = TimeBuf.default();
        return _.toRef(&mut_buf).writeTo(out);
    }

    pub fn size() -> usize {
        return _.name.len + 2 + _.email.len + 2 + _.time.size();
    }

    pub fn eql(other: Signature) -> bool {
        return std.mem.eql(u8, _.name.asSlice(), other.name.asSlice())
            && std.mem.eql(u8, _.email.asSlice(), other.email.asSlice())
            && _.time.eql(other.time);
    }
}

pub fn validatedToken(token: []const u8) -> TokenResult {
    if (std.mem.indexOfAny(u8, token, "<>\n") != null) {
        return TokenResult{
            ok: false,
            value: "",
            err: ActorError.make(ActorErrorKind.InvalidTokenBytes, "Signature name or email must not contain '<', '>' or \\n", token),
        };
    }
    return TokenResult{ ok: true, value: token, err: ActorError.ok() };
}

pub fn isTimeByte(b: u8) -> bool {
    return b == '+' || b == '-' || (b >= '0' && b <= '9') || b == ' ' || b == '\t';
}

pub fn decodeIdentity(input: *[]const u8) -> IdentityRefResult {
    let slice = input.*;
    let eol = std.mem.indexOfScalar(u8, slice, '\n') ?? slice.len;
    let right_opt = std.mem.lastIndexOfScalar(u8, slice[0..eol], '>');
    if (right_opt == null) {
        return IdentityRefResult{
            ok: false,
            value: IdentityRef.default(),
            err: ActorError.make(ActorErrorKind.MissingClosingBracket, "Closing '>' not found", slice),
        };
    }
    let right_idx = right_opt.?;

    let mut_skip_right: usize = 0;
    let mut_sr: usize = right_idx;
    while (mut_sr > 0 && slice[mut_sr - 1] == '>') {
        mut_skip_right += 1;
        mut_sr -= 1;
    }

    let left_opt = std.mem.indexOfScalar(u8, slice[0..right_idx], '<');
    if (left_opt == null) {
        return IdentityRefResult{
            ok: false,
            value: IdentityRef.default(),
            err: ActorError.make(ActorErrorKind.MissingOpeningBracket, "Opening '<' not found", slice),
        };
    }
    let left_idx = left_opt.?;

    let mut_skip_left: usize = 0;
    while (left_idx + mut_skip_left < slice.len && slice[left_idx + mut_skip_left] == '<') {
        mut_skip_left += 1;
    }

    let mut_name = slice[0..left_idx];
    if (mut_name.len > 0 && mut_name[mut_name.len - 1] == ' ') {
        mut_name = mut_name[0..(mut_name.len - 1)];
    }

    let email_start = left_idx + mut_skip_left;
    let email_end = right_idx - mut_skip_right;
    if (email_start > email_end || email_end > slice.len) {
        return IdentityRefResult{
            ok: false,
            value: IdentityRef.default(),
            err: ActorError.make(ActorErrorKind.SkippedPartsOverlap, "Skipped parts run into each other", slice),
        };
    }

    input.* = if (right_idx + 1 <= slice.len) { slice[(right_idx + 1)..slice.len] } else { "" };
    return IdentityRefResult{
        ok: true,
        value: IdentityRef{ name: mut_name, email: slice[email_start..email_end] },
        err: ActorError.ok(),
    };
}

pub fn decode(input: *[]const u8) -> SignatureRefResult {
    let id_res = decodeIdentity(input);
    if (!id_res.ok) {
        return SignatureRefResult{ ok: false, value: SignatureRef.default(), err: id_res.err };
    }
    let mut_rest = input.*;
    if (mut_rest.len > 0 && mut_rest[0] == ' ') {
        mut_rest = mut_rest[1..mut_rest.len];
    }
    let mut_time_len: usize = 0;
    while (mut_time_len < mut_rest.len && isTimeByte(mut_rest[mut_time_len])) {
        mut_time_len += 1;
    }
    input.* = mut_rest[mut_time_len..mut_rest.len];
    return SignatureRefResult{
        ok: true,
        value: SignatureRef{ name: id_res.value.name, email: id_res.value.email, time: mut_rest[0..mut_time_len] },
        err: ActorError.ok(),
    };
}

fn appendBytes(dst: *CpVec<u8>, src: []const u8) {
    let mut_i: usize = 0;
    while (mut_i < src.len) {
        dst.push(src[mut_i]);
        mut_i += 1;
    }
}

fn trimWs(s: []const u8) -> []const u8 {
    return std.mem.trim(u8, s, " \t\n\r\x0b\x0c");
}

fn cmpBytes(a: []const u8, b: []const u8) -> i32 {
    return switch (std.mem.order(u8, a, b)) {
        .lt => -1,
        .gt => 1,
        .eq => 0,
    };
}

fn parseRawTime(raw: []const u8) -> TimeResult {
    let s = trimWs(raw);
    if (s.len == 0) {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Empty timestamp", raw));
    }
    let sp = std.mem.indexOfAny(u8, s, " \t") ?? s.len;
    let secs = std.fmt.parseInt(i64, s[0..sp], 10) catch {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Invalid unix seconds", raw));
    };
    let tz_str = std.mem.trimStart(u8, s[sp..s.len], " \t");
    if (tz_str.len < 5) {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Invalid timezone offset", raw));
    }
    let sign: i32 = if (tz_str[0] == '+') { 1 } else if (tz_str[0] == '-') { -1 } else {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Missing timezone sign", raw));
    };
    let hh = std.fmt.parseInt(i32, tz_str[1..3], 10) catch {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Non-digit in timezone", raw));
    };
    let mm = std.fmt.parseInt(i32, tz_str[3..5], 10) catch {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Non-digit in timezone", raw));
    };
    return TimeResult.success(Time.new(secs, sign * (hh * 3600 + mm * 60)));
}
