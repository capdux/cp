// Source: crates.io/gix-actor@0.45.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 446 -> CP LOC: 808 (181.2%)
//
// This package provides ways of identifying an actor within a git repository
// both in shared (`IdentityRef`, `SignatureRef`) and owned/mutable (`Identity`,
// `Signature`) variants.
//
// 1:1 port of `crates.io/gix-actor@0.45.0`.

const std = @import("std");
import { Vec } from "cap:collections";

/// Seconds since Unix epoch (1970-01-01T00:00:00Z).
pub type SecondsSinceUnixEpoch = i64;

/// Timezone offset in seconds from UTC.
pub type OffsetInSeconds = i32;

/// Capacity of `TimeBuf` for formatting raw git timestamps (`<seconds> <±HHMM>`).
pub const TIME_BUF_CAPACITY: usize = 64;

/// Error kind returned by `gix-actor` parsing and serialization routines.
pub enum ActorErrorKind {
    None,
    MissingClosingBracket,
    MissingOpeningBracket,
    SkippedPartsOverlap,
    InvalidTokenBytes,
    InvalidTimestamp,
    OutOfMemory,
}

/// Structured error returned by `gix-actor` operations.
pub struct ActorError {
    pub kind: ActorErrorKind,
    pub message: []const u8,
    pub input: []const u8,

    pub static fn ok() -> ActorError {
        return ActorError {
            kind: ActorErrorKind.None,
            message: "",
            input: "",
        };
    }

    pub static fn make(kind: ActorErrorKind, message: []const u8, input: []const u8) -> ActorError {
        return ActorError {
            kind: kind,
            message: message,
            input: input,
        };
    }

    pub fn isOk() -> bool {
        return _.kind == ActorErrorKind.None;
    }

    pub fn isErr() -> bool {
        return _.kind != ActorErrorKind.None;
    }
}

/// Stack-allocated buffer for serializing a `Time` into raw git header format.
pub struct TimeBuf {
    pub buf: [TIME_BUF_CAPACITY]u8,
    pub len: usize,

    pub static fn default() -> TimeBuf {
        return TimeBuf {
            buf: @splat(0),
            len: 0,
        };
    }

    pub fn asStr() -> []const u8 {
        return _.buf[0.._.len];
    }
}

/// Result of parsing a `Time`.
pub struct TimeResult {
    pub ok: bool,
    pub value: Time,
    pub err: ActorError,

    pub static fn success(v: Time) -> TimeResult {
        return TimeResult { ok: true, value: v, err: ActorError.ok() };
    }

    pub static fn failure(e: ActorError) -> TimeResult {
        return TimeResult { ok: false, value: Time.default(), err: e };
    }
}

/// A git timestamp consisting of seconds since Unix epoch and a timezone offset in seconds.
pub struct Time {
    /// Seconds since 1970-01-01 00:00:00 UTC.
    pub seconds: SecondsSinceUnixEpoch,
    /// Timezone offset in seconds from UTC (e.g. `+0800` -> `28800`, `-0230` -> `-9000`).
    pub offset: OffsetInSeconds,

    pub static fn default() -> Time {
        return Time { seconds: 0, offset: 0 };
    }

    pub static fn new(seconds: SecondsSinceUnixEpoch, offset: OffsetInSeconds) -> Time {
        return Time { seconds: seconds, offset: offset };
    }

    /// Parse a raw git timestamp such as `"1528473343 -0230"` or `"1711398853 +0800"`.
    pub static fn parse(raw: []const u8) -> TimeResult {
        return parseRawTime(raw);
    }

    /// Format this timestamp into `time_buf` as `"<seconds> <±HHMM>"` and return the slice.
    pub fn toStr(time_buf: *TimeBuf) -> []const u8 {
        let mut_sec = _.seconds;
        let mut_off = _.offset;
        let off_neg = mut_off < 0;
        let abs_off_i64: i64 = if (off_neg) { -@as(i64, mut_off) } else { @as(i64, mut_off) };
        let total_mins: i64 = @divTrunc(abs_off_i64, 60);
        let hours: i64 = @divTrunc(total_mins, 60);
        let mins: i64 = @rem(total_mins, 60);
        let sign_ch: u8 = if (off_neg) { '-' } else { '+' };

        let formatted = std.fmt.bufPrint(
            time_buf.buf[0..TIME_BUF_CAPACITY],
            "{d} {c}{d:0>2}{d:0>2}",
            .{ mut_sec, sign_ch, hours, mins },
        ) catch {
            time_buf.len = 0;
            return "";
        };
        time_buf.len = formatted.len;
        return time_buf.buf[0..time_buf.len];
    }

    /// Compute the serialized byte length of this timestamp in raw git format.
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

/// Result of validating a token slice.
pub struct TokenResult {
    pub ok: bool,
    pub value: []const u8,
    pub err: ActorError,
}

/// Result of decoding an `IdentityRef`.
pub struct IdentityRefResult {
    pub ok: bool,
    pub value: IdentityRef,
    pub err: ActorError,
}

/// Result of decoding a `SignatureRef`.
pub struct SignatureRefResult {
    pub ok: bool,
    pub value: SignatureRef,
    pub err: ActorError,
}

/// Result of converting a `SignatureRef` to an owned `Signature`.
pub struct SignatureResult {
    pub ok: bool,
    pub value: Signature,
    pub err: ActorError,
}

/// A person with name and email, as borrowed byte slices.
pub struct IdentityRef {
    /// The actor's name, potentially with whitespace as parsed.
    /// Use `trim()` to clean it up.
    pub name: []const u8,
    /// The actor's email, potentially with whitespace and garbage as parsed.
    /// Use `trim()` to clean it up.
    pub email: []const u8,

    pub static fn default() -> IdentityRef {
        return IdentityRef { name: "", email: "" };
    }

    pub static fn new(name: []const u8, email: []const u8) -> IdentityRef {
        return IdentityRef { name: name, email: email };
    }

    /// Convert a `SignatureRef` into an `IdentityRef` (dropping the timestamp).
    pub static fn fromSignatureRef(sig: SignatureRef) -> IdentityRef {
        return IdentityRef { name: sig.name, email: sig.email };
    }

    /// Deserialize an identity from the given `data`.
    /// Typical input is `Name <name@example.com> 1700000000 +0000`.
    pub static fn fromBytes(data: []const u8) -> IdentityRefResult {
        let mut_data = data;
        return decodeIdentity(&mut_data);
    }

    /// Deserialize an identity from `data` and advance it past the closing `>`.
    pub static fn fromBytesConsuming(data: *[]const u8) -> IdentityRefResult {
        return decodeIdentity(data);
    }

    /// Create an owned `Identity` from this borrowed `IdentityRef`.
    pub fn toOwned() -> Identity {
        return Identity.new(_.name, _.email);
    }

    /// Trim ASCII whitespace surrounding `name` and `email` and return a new `IdentityRef`.
    pub fn trim() -> IdentityRef {
        return IdentityRef {
            name: trimAsciiWhitespace(_.name),
            email: trimAsciiWhitespace(_.email),
        };
    }

    /// Serialize this identity to `out` in git format (`name <email>`).
    /// Returns an `ActorError` if `name` or `email` contains `<`, `>`, or `\n`.
    pub fn writeTo(out: *Vec<u8>) -> ActorError {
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

    /// Compute the serialized byte length of this identity (`name <email>`).
    pub fn size() -> usize {
        return _.name.len + 2 + _.email.len + 1;
    }

    pub fn eql(other: IdentityRef) -> bool {
        return std.mem.eql(u8, _.name, other.name) && std.mem.eql(u8, _.email, other.email);
    }

    pub fn cmp(other: IdentityRef) -> i32 {
        let c1 = cmpBytes(_.name, other.name);
        if (c1 != 0) { return c1; }
        return cmpBytes(_.email, other.email);
    }
}

/// A person with owned, mutable name and email buffers.
pub struct Identity {
    /// The actor's name, potentially with whitespace as parsed.
    pub name: Vec<u8>,
    /// The actor's email, potentially with whitespace and garbage as parsed.
    pub email: Vec<u8>,

    pub static fn default() -> Identity {
        return Identity {
            name: Vec<u8>.new(),
            email: Vec<u8>.new(),
        };
    }

    pub static fn new(name: []const u8, email: []const u8) -> Identity {
        let mut_name = Vec<u8>.new();
        appendBytes(&mut_name, name);
        let mut_email = Vec<u8>.new();
        appendBytes(&mut_email, email);
        return Identity {
            name: mut_name,
            email: mut_email,
        };
    }

    /// Convert an `IdentityRef` into an owned `Identity`.
    pub static fn fromRef(other: IdentityRef) -> Identity {
        return Identity.new(other.name, other.email);
    }

    /// Convert an owned `Signature` into an `Identity`, dropping the timestamp.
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

    /// Borrow this instance as an immutable `IdentityRef`.
    pub fn toRef() -> IdentityRef {
        return IdentityRef {
            name: _.name.asSlice(),
            email: _.email.asSlice(),
        };
    }

    /// Serialize this identity to `out` in git format (`name <email>`).
    pub fn writeTo(out: *Vec<u8>) -> ActorError {
        return _.toRef().writeTo(out);
    }

    /// Compute the serialized byte length of this identity.
    pub fn size() -> usize {
        return _.toRef().size();
    }

    pub fn eql(other: Identity) -> bool {
        return _.toRef().eql(other.toRef());
    }
}

/// An immutable signature that is created by an actor at a certain time.
///
/// All of its fields are references to the backing buffer to allow lossless
/// round-tripping, as decoding the `time` field could be a lossy transformation.
/// Note that this is not a cryptographical signature.
pub struct SignatureRef {
    /// The actor's name, potentially with whitespace as parsed.
    pub name: []const u8,
    /// The actor's email, potentially with whitespace and garbage as parsed.
    pub email: []const u8,
    /// The timestamp at which the signature was performed, potentially malformed
    /// due to lenient parsing. Use `parseTime()` to decode.
    pub time: []const u8,

    pub static fn default() -> SignatureRef {
        return SignatureRef { name: "", email: "", time: "" };
    }

    pub static fn new(name: []const u8, email: []const u8, time: []const u8) -> SignatureRef {
        return SignatureRef { name: name, email: email, time: time };
    }

    /// Deserialize a signature from the given `data`.
    /// Typical input is `Name <name@example.com> 1700000000 +0000`.
    pub static fn fromBytes(data: []const u8) -> SignatureRefResult {
        let mut_data = data;
        return decode(&mut_data);
    }

    /// Deserialize a signature from `data` and advance it past the parsed signature.
    pub static fn fromBytesConsuming(data: *[]const u8) -> SignatureRefResult {
        return decode(data);
    }

    /// Try to parse the timestamp and create an owned `Signature` from this shared one.
    pub fn toOwned() -> SignatureResult {
        let parsed = _.parseTime();
        if (!parsed.ok) {
            return SignatureResult {
                ok: false,
                value: Signature.default(),
                err: parsed.err,
            };
        }
        return SignatureResult {
            ok: true,
            value: Signature.new(_.name, _.email, parsed.value),
            err: ActorError.ok(),
        };
    }

    /// Lossy conversion from `SignatureRef` to `Signature`, defaulting `time` on parse failure.
    pub fn toOwnedLossy() -> Signature {
        let parsed = _.parseTime();
        let t = if (parsed.ok) { parsed.value } else { Time.default() };
        return Signature.new(_.name, _.email, t);
    }

    /// Trim ASCII whitespace surrounding `name`, `email`, and `time` and return a new `SignatureRef`.
    pub fn trim() -> SignatureRef {
        return SignatureRef {
            name: trimAsciiWhitespace(_.name),
            email: trimAsciiWhitespace(_.email),
            time: trimAsciiWhitespace(_.time),
        };
    }

    /// Return the actor's name and email, excluding the timestamp of this signature.
    pub fn actor() -> IdentityRef {
        return IdentityRef {
            name: _.name,
            email: _.email,
        };
    }

    /// Parse only the seconds since Unix epoch from the `time` field, or silently
    /// default to `0` if parsing fails. Ignores timezone so it can parse broken dates.
    pub fn seconds() -> SecondsSinceUnixEpoch {
        let trimmed = trimAsciiWhitespace(_.time);
        if (trimmed.len == 0) { return 0; }
        let mut_end: usize = 0;
        while (mut_end < trimmed.len && trimmed[mut_end] != ' ') {
            mut_end += 1;
        }
        let token = trimmed[0..mut_end];
        return parseSignedI64Strict(token) ?? 0;
    }

    /// Parse the `time` field for access to seconds since Unix epoch and timezone offset.
    pub fn parseTime() -> TimeResult {
        return Time.parse(_.time);
    }

    /// Serialize this signature to `out` in git format (`name <email> time`).
    pub fn writeTo(out: *Vec<u8>) -> ActorError {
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

    /// Compute the number of bytes necessary to serialize this signature.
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
        if (c2 != 0) { return c2; }
        return cmpBytes(_.time, other.time);
    }
}

/// A mutable signature that is created by an actor at a certain time.
/// Note that this is not a cryptographical signature.
pub struct Signature {
    /// The actor's name, potentially with whitespace as parsed.
    pub name: Vec<u8>,
    /// The actor's email, potentially with whitespace and garbage as parsed.
    pub email: Vec<u8>,
    /// The timestamp at which the signature is performed.
    pub time: Time,

    pub static fn default() -> Signature {
        return Signature {
            name: Vec<u8>.new(),
            email: Vec<u8>.new(),
            time: Time.default(),
        };
    }

    pub static fn new(name: []const u8, email: []const u8, time: Time) -> Signature {
        let mut_name = Vec<u8>.new();
        appendBytes(&mut_name, name);
        let mut_email = Vec<u8>.new();
        appendBytes(&mut_email, email);
        return Signature {
            name: mut_name,
            email: mut_email,
            time: time,
        };
    }

    /// Lossy conversion from `SignatureRef` into `Signature`.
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

    /// Borrow this instance as immutable, serializing the `time` field into `time_buf`.
    pub fn toRef(time_buf: *TimeBuf) -> SignatureRef {
        return SignatureRef {
            name: _.name.asSlice(),
            email: _.email.asSlice(),
            time: _.time.toStr(time_buf),
        };
    }

    /// Return the actor's name and email as an `IdentityRef`.
    pub fn actor() -> IdentityRef {
        return IdentityRef {
            name: _.name.asSlice(),
            email: _.email.asSlice(),
        };
    }

    /// Serialize this signature to `out` in git format (`name <email> <seconds> <±HHMM>`).
    pub fn writeTo(out: *Vec<u8>) -> ActorError {
        let mut_buf = TimeBuf.default();
        return _.toRef(&mut_buf).writeTo(out);
    }

    /// Compute the number of bytes necessary to serialize this signature.
    pub fn size() -> usize {
        return _.name.len + 2 + _.email.len + 2 + _.time.size();
    }

    pub fn eql(other: Signature) -> bool {
        return std.mem.eql(u8, _.name.asSlice(), other.name.asSlice())
            && std.mem.eql(u8, _.email.asSlice(), other.email.asSlice())
            && _.time.eql(other.time);
    }
}

/// Validate that a signature name, email, or time token does not contain `<`, `>`, or `\n`.
pub fn validatedToken(token: []const u8) -> TokenResult {
    let mut_i: usize = 0;
    while (mut_i < token.len) {
        let b = token[mut_i];
        if (b == '<' || b == '>' || b == '\n') {
            return TokenResult {
                ok: false,
                value: "",
                err: ActorError.make(
                    ActorErrorKind.InvalidTokenBytes,
                    "Signature name or email must not contain '<', '>' or \\n",
                    token,
                ),
            };
        }
        mut_i += 1;
    }
    return TokenResult {
        ok: true,
        value: token,
        err: ActorError.ok(),
    };
}

/// Return true if `b` is a valid byte in a raw git signature timestamp.
pub fn isTimeByte(b: u8) -> bool {
    return b == '+' || b == '-' || (b >= '0' && b <= '9') || b == ' ' || b == '\t';
}

/// Parse an identity from the bytes input `input` (like `name <email>`), advancing
/// `input` past the closing `>`.
pub fn decodeIdentity(input: *[]const u8) -> IdentityRefResult {
    let slice = input.*;
    let mut_eol: usize = slice.len;
    let mut_i: usize = 0;
    while (mut_i < slice.len) {
        if (slice[mut_i] == '\n') {
            mut_eol = mut_i;
            break;
        }
        mut_i += 1;
    }

    // Find last '>' before EOL
    let mut_right_found = false;
    let mut_right_idx: usize = 0;
    let mut_r: usize = mut_eol;
    while (mut_r > 0) {
        mut_r -= 1;
        if (slice[mut_r] == '>') {
            mut_right_found = true;
            mut_right_idx = mut_r;
            break;
        }
    }
    if (!mut_right_found) {
        return IdentityRefResult {
            ok: false,
            value: IdentityRef.default(),
            err: ActorError.make(ActorErrorKind.MissingClosingBracket, "Closing '>' not found", slice),
        };
    }

    // Count consecutive '>' immediately before right_delim_idx
    let mut_skip_right: usize = 0;
    let mut_sr: usize = mut_right_idx;
    while (mut_sr > 0 && slice[mut_sr - 1] == '>') {
        mut_skip_right += 1;
        mut_sr -= 1;
    }

    // Find first '<' in slice[0..right_delim_idx]
    let mut_left_found = false;
    let mut_left_idx: usize = 0;
    let mut_l: usize = 0;
    while (mut_l < mut_right_idx) {
        if (slice[mut_l] == '<') {
            mut_left_found = true;
            mut_left_idx = mut_l;
            break;
        }
        mut_l += 1;
    }
    if (!mut_left_found) {
        return IdentityRefResult {
            ok: false,
            value: IdentityRef.default(),
            err: ActorError.make(ActorErrorKind.MissingOpeningBracket, "Opening '<' not found", slice),
        };
    }

    // Count consecutive '<' starting at left_delim_idx
    let mut_skip_left: usize = 0;
    while (mut_left_idx + mut_skip_left < slice.len && slice[mut_left_idx + mut_skip_left] == '<') {
        mut_skip_left += 1;
    }

    let mut_name = slice[0..mut_left_idx];
    if (mut_name.len > 0 && mut_name[mut_name.len - 1] == ' ') {
        mut_name = mut_name[0..(mut_name.len - 1)];
    }

    let email_start = mut_left_idx + mut_skip_left;
    let email_end = mut_right_idx - mut_skip_right;
    if (email_start > email_end || email_end > slice.len) {
        return IdentityRefResult {
            ok: false,
            value: IdentityRef.default(),
            err: ActorError.make(ActorErrorKind.SkippedPartsOverlap, "Skipped parts run into each other", slice),
        };
    }

    let email = slice[email_start..email_end];
    if (mut_right_idx + 1 <= slice.len) {
        input.* = slice[(mut_right_idx + 1)..slice.len];
    } else {
        input.* = "";
    }

    return IdentityRefResult {
        ok: true,
        value: IdentityRef { name: mut_name, email: email },
        err: ActorError.ok(),
    };
}

/// Parse a signature from the bytes input `input`, advancing `input` past the parsed signature.
pub fn decode(input: *[]const u8) -> SignatureRefResult {
    let id_res = decodeIdentity(input);
    if (!id_res.ok) {
        return SignatureRefResult {
            ok: false,
            value: SignatureRef.default(),
            err: id_res.err,
        };
    }

    let mut_rest = input.*;
    if (mut_rest.len > 0 && mut_rest[0] == ' ') {
        mut_rest = mut_rest[1..mut_rest.len];
    }

    let mut_time_len: usize = 0;
    while (mut_time_len < mut_rest.len && isTimeByte(mut_rest[mut_time_len])) {
        mut_time_len += 1;
    }

    let time_slice = mut_rest[0..mut_time_len];
    input.* = mut_rest[mut_time_len..mut_rest.len];

    return SignatureRefResult {
        ok: true,
        value: SignatureRef {
            name: id_res.value.name,
            email: id_res.value.email,
            time: time_slice,
        },
        err: ActorError.ok(),
    };
}

fn appendBytes(dst: *Vec<u8>, src: []const u8) {
    let mut_i: usize = 0;
    while (mut_i < src.len) {
        dst.push(src[mut_i]);
        mut_i += 1;
    }
}

fn trimAsciiWhitespace(s: []const u8) -> []const u8 {
    let mut_start: usize = 0;
    let mut_end: usize = s.len;
    while (mut_start < mut_end && isAsciiWhitespace(s[mut_start])) {
        mut_start += 1;
    }
    while (mut_end > mut_start && isAsciiWhitespace(s[mut_end - 1])) {
        mut_end -= 1;
    }
    return s[mut_start..mut_end];
}

fn isAsciiWhitespace(b: u8) -> bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c;
}

fn cmpBytes(a: []const u8, b: []const u8) -> i32 {
    let min_len = if (a.len < b.len) { a.len } else { b.len };
    let mut_i: usize = 0;
    while (mut_i < min_len) {
        if (a[mut_i] < b[mut_i]) { return -1; }
        if (a[mut_i] > b[mut_i]) { return 1; }
        mut_i += 1;
    }
    if (a.len < b.len) { return -1; }
    if (a.len > b.len) { return 1; }
    return 0;
}

fn parseSignedI64Strict(s: []const u8) -> i64? {
    if (s.len == 0) { return null; }
    let mut_i: usize = 0;
    let mut_neg = false;
    if (s[0] == '-') {
        mut_neg = true;
        mut_i = 1;
    } else if (s[0] == '+') {
        mut_i = 1;
    }
    if (mut_i >= s.len) { return null; }
    let mut_acc: i64 = 0;
    while (mut_i < s.len) {
        let c = s[mut_i];
        if (c < '0' || c > '9') { return null; }
        mut_acc = mut_acc * 10 + @as(i64, c - '0');
        mut_i += 1;
    }
    return if (mut_neg) { -mut_acc } else { mut_acc };
}

fn parseRawTime(raw: []const u8) -> TimeResult {
    let s = trimAsciiWhitespace(raw);
    if (s.len == 0) {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Empty timestamp", raw));
    }

    // Split into seconds and timezone parts separated by whitespace
    let mut_sp: usize = 0;
    while (mut_sp < s.len && s[mut_sp] != ' ' && s[mut_sp] != '\t') {
        mut_sp += 1;
    }
    let sec_str = s[0..mut_sp];
    let sec_opt = parseSignedI64Strict(sec_str);
    if (sec_opt == null) {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Invalid unix seconds", raw));
    }
    let secs = sec_opt.?;

    let mut_tz_start = mut_sp;
    while (mut_tz_start < s.len && (s[mut_tz_start] == ' ' || s[mut_tz_start] == '\t')) {
        mut_tz_start += 1;
    }
    let tz_str = s[mut_tz_start..s.len];
    if (tz_str.len < 5) {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Invalid timezone offset", raw));
    }

    let sign_b = tz_str[0];
    let mut_sign: i32 = 1;
    if (sign_b == '+') {
        mut_sign = 1;
    } else if (sign_b == '-') {
        mut_sign = -1;
    } else {
        return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Missing timezone sign", raw));
    }

    let mut_d: usize = 1;
    while (mut_d < 5) {
        if (tz_str[mut_d] < '0' || tz_str[mut_d] > '9') {
            return TimeResult.failure(ActorError.make(ActorErrorKind.InvalidTimestamp, "Non-digit in timezone", raw));
        }
        mut_d += 1;
    }
    let hh: i32 = @as(i32, tz_str[1] - '0') * 10 + @as(i32, tz_str[2] - '0');
    let mm: i32 = @as(i32, tz_str[3] - '0') * 10 + @as(i32, tz_str[4] - '0');
    let offset_secs: i32 = mut_sign * (hh * 3600 + mm * 60);

    return TimeResult.success(Time.new(secs, offset_secs));
}
