// Reflog line types, parser, and serializer (`Line`, `LineRef`, `OwnedSignature`).
// 1:1 port of `gix-ref/src/log.rs`, `gix-ref/src/store/file/log/mod.rs`, and `gix-ref/src/store/file/log/line.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import { SignatureRef } from "gix-actor";
import { ByteBuf, appendSlice } from "./buf.cp";
import { hexHashAny } from "./parse.cp";

/// Error kind when decoding or serializing a reflog line.
pub enum LogLineErrorKind {
    None,
    MalformedLine,
    InvalidSignature,
    MessageContainsNewline,
    SignatureWriteError,
}

/// Detailed error for reflog line decoding or writing.
pub struct LogLineError {
    pub kind: LogLineErrorKind = LogLineErrorKind.None;
    pub message: []const u8 = "";
    pub input: []const u8 = "";
    pub line_number: usize = 0;
    pub from_end: bool = false;

    pub static fn ok(): LogLineError { return LogLineError {}; }
    pub static fn malformed(input: []const u8): LogLineError {
        return LogLineError { kind: LogLineErrorKind.MalformedLine, message: "Malformed reflog line", input: input };
    }
    pub static fn invalidSignature(input: []const u8): LogLineError {
        return LogLineError { kind: LogLineErrorKind.InvalidSignature, message: "Invalid reflog signature", input: input };
    }
    pub static fn messageNewline(): LogLineError {
        return LogLineError { kind: LogLineErrorKind.MessageContainsNewline, message: "Messages must not contain newlines (\\n)" };
    }
    pub static fn signatureWrite(): LogLineError {
        return LogLineError { kind: LogLineErrorKind.SignatureWriteError, message: "Could not serialize reflog signature" };
    }

    pub fn withPosition(line_num: usize, is_from_end: bool): LogLineError {
        return LogLineError {
            kind: _.kind,
            message: _.message,
            input: _.input,
            line_number: line_num,
            from_end: is_from_end,
        };
    }

    pub fn isOk(): bool { return _.kind == LogLineErrorKind.None; }
    pub fn isErr(): bool { return _.kind != LogLineErrorKind.None; }
}

/// Write a borrowed `SignatureRef` into `out` (`<name> <<email>> <time>`), rejecting `<`, `>`, `\n`.
pub fn writeSignatureRefToBuf(out: *ByteBuf, sig: SignatureRef): bool {
    if (std.mem.indexOfAny(u8, sig.name, "<>\n") != null) return false;
    if (std.mem.indexOfAny(u8, sig.email, "<>\n") != null) return false;
    if (std.mem.indexOfAny(u8, sig.time, "<>\n") != null) return false;
    appendSlice(out, sig.name);
    appendSlice(out, " <");
    appendSlice(out, sig.email);
    appendSlice(out, "> ");
    appendSlice(out, sig.time);
    return true;
}

/// Owned reflog committer signature backed by `ByteBuf`.
pub struct OwnedSignature {
    pub name: ByteBuf = ByteBuf.new(),
    pub email: ByteBuf = ByteBuf.new(),
    pub time: ByteBuf = ByteBuf.new(),

    pub static fn default(): OwnedSignature {
        return OwnedSignature { name: ByteBuf.new(), email: ByteBuf.new(), time: ByteBuf.new() };
    }

    pub static fn new(name: []const u8, email: []const u8, time: []const u8): OwnedSignature {
        return OwnedSignature {
            name: ByteBuf.fromSlice(name),
            email: ByteBuf.fromSlice(email),
            time: ByteBuf.fromSlice(time),
        };
    }

    pub static fn fromRef(sig: SignatureRef): OwnedSignature {
        return OwnedSignature.new(sig.name, sig.email, sig.time);
    }

    pub fn deinit(*_) {
        _.name.deinit();
        _.email.deinit();
        _.time.deinit();
    }

    pub fn clone(): OwnedSignature {
        return OwnedSignature.new(_.name.asSlice(), _.email.asSlice(), _.time.asSlice());
    }

    pub fn toRef(): SignatureRef {
        return SignatureRef.new(_.name.asSlice(), _.email.asSlice(), _.time.asSlice());
    }

    pub fn writeTo(out: *ByteBuf): bool {
        return writeSignatureRefToBuf(out, _.toRef());
    }

    pub fn eql(other: OwnedSignature): bool {
        return _.toRef().eql(other.toRef());
    }
}

/// Result of decoding a borrowed `LineRef`.
pub struct LineRefResult {
    pub ok: bool = false;
    pub value: LineRef = LineRef {},
    pub err: LogLineError = LogLineError {},

    pub static fn success(v: LineRef): LineRefResult {
        return LineRefResult { ok: true, value: v, err: LogLineError.ok() };
    }

    pub static fn failure(e: LogLineError): LineRefResult {
        return LineRefResult { ok: false, value: LineRef {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

/// Result of decoding an owned `Line`.
pub struct LineResult {
    pub ok: bool = false;
    pub value: Line = Line {},
    pub err: LogLineError = LogLineError {},

    pub static fn success(v: Line): LineResult {
        return LineResult { ok: true, value: v, err: LogLineError.ok() };
    }

    pub static fn failure(e: LogLineError): LineResult {
        return LineResult { ok: false, value: Line {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

fn firstLine(input: []const u8): []const u8 {
    if (pos := std.mem.indexOfScalar(u8, input, '\n')) {
        return input[0..pos];
    }
    return input;
}

/// A parsed reflog line borrowing from the input buffer (`gix_ref::file::log::LineRef`).
pub struct LineRef {
    pub previous_oid_hex: []const u8 = "",
    pub new_oid_hex: []const u8 = "",
    pub signature: SignatureRef = SignatureRef.default(),
    pub message: []const u8 = "",

    /// Decode a single reflog line from `input`.
    pub static fn fromBytes(input: []const u8): LineRefResult {
        const line = firstLine(input);
        let head = line;
        let msg: []const u8 = "";
        if (tab := std.mem.indexOfScalar(u8, line, '\t')) {
            head = line[0..tab];
            msg = line[tab + 1..line.len];
        }

        const old_hex = hexHashAny(&head) ?? return LineRefResult.failure(LogLineError.malformed(line));
        if (!std.mem.startsWith(u8, head, " ")) {
            return LineRefResult.failure(LogLineError.malformed(line));
        }
        head = head[1..head.len];

        const new_hex = hexHashAny(&head) ?? return LineRefResult.failure(LogLineError.malformed(line));
        if (!std.mem.startsWith(u8, head, " ")) {
            return LineRefResult.failure(LogLineError.malformed(line));
        }
        head = head[1..head.len];

        const sig_res = SignatureRef.fromBytesConsuming(&head);
        if (!sig_res.ok) {
            return LineRefResult.failure(LogLineError.invalidSignature(line));
        }
        if (head.len != 0) {
            return LineRefResult.failure(LogLineError.malformed(line));
        }

        return LineRefResult.success(LineRef {
            previous_oid_hex: old_hex,
            new_oid_hex: new_hex,
            signature: sig_res.value,
            message: msg,
        });
    }

    pub fn previousOid(): ObjectId {
        const res = ObjectId.fromHex(_.previous_oid_hex);
        if (!res.ok) @panic("BUG: LineRef.previous_oid_hex validated on parse");
        return res.value;
    }

    pub fn newOid(): ObjectId {
        const res = ObjectId.fromHex(_.new_oid_hex);
        if (!res.ok) @panic("BUG: LineRef.new_oid_hex validated on parse");
        return res.value;
    }

    pub fn toOwned(): Line {
        return Line {
            previous_oid: _.previousOid(),
            new_oid: _.newOid(),
            signature: OwnedSignature.fromRef(_.signature),
            message: ByteBuf.fromSlice(_.message),
        };
    }

    pub fn eql(other: LineRef): bool {
        return std.mem.eql(u8, _.previous_oid_hex, other.previous_oid_hex)
            && std.mem.eql(u8, _.new_oid_hex, other.new_oid_hex)
            && _.signature.eql(other.signature)
            && std.mem.eql(u8, _.message, other.message);
    }
}

/// Validate that a reflog message contains no `\n` bytes.
pub fn checkLogMessageNewlines(input: []const u8): LogLineError {
    if (std.mem.indexOfScalar(u8, input, '\n') != null) {
        return LogLineError.messageNewline();
    }
    return LogLineError.ok();
}

/// An owned, mutable reflog line (`gix_ref::log::Line`).
pub struct Line {
    pub previous_oid: ObjectId = ObjectId.nullSha1(),
    pub new_oid: ObjectId = ObjectId.nullSha1(),
    pub signature: OwnedSignature = OwnedSignature.default(),
    pub message: ByteBuf = ByteBuf.new(),

    pub static fn new(
        previous_oid: ObjectId,
        new_oid: ObjectId,
        signature: OwnedSignature,
        message: []const u8,
    ): Line {
        return Line {
            previous_oid: previous_oid,
            new_oid: new_oid,
            signature: signature,
            message: ByteBuf.fromSlice(message),
        };
    }

    pub static fn fromRef(r: LineRef): Line { return r.toOwned(); }

    pub fn deinit(*_) {
        _.signature.deinit();
        _.message.deinit();
    }

    pub fn clone(): Line {
        return Line.new(_.previous_oid, _.new_oid, _.signature.clone(), _.message.asSlice());
    }

    pub fn messageBytes(): []const u8 { return _.message.asSlice(); }

    /// Serialize this reflog line into `out` in standard Git reflog format.
    pub fn writeTo(out: *ByteBuf): LogLineError {
        const msg_err = checkLogMessageNewlines(_.message.asSlice());
        if (msg_err.isErr()) return msg_err;

        out.writeOidHex(_.previous_oid);
        out.push(' ');
        out.writeOidHex(_.new_oid);
        out.push(' ');
        if (!_.signature.writeTo(out)) {
            return LogLineError.signatureWrite();
        }
        out.push('\t');
        appendSlice(out, _.message.asSlice());
        out.push('\n');
        return LogLineError.ok();
    }

    pub fn eql(other: Line): bool {
        return _.previous_oid.eql(other.previous_oid)
            && _.new_oid.eql(other.new_oid)
            && _.signature.eql(other.signature)
            && std.mem.eql(u8, _.message.asSlice(), other.message.asSlice());
    }
}
