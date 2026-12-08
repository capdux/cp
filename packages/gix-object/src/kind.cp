// Git object kinds, errors, loose header encoding/decoding, and object hashing (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Hasher, hasher } from "gix-hash";
import { ObjList } from "./list.cp";

/// The four fundamental Git object types (mirrors `gix_object::Kind`).
pub enum ObjectKind {
    Tree,
    Blob,
    Commit,
    Tag,

    pub fn asBytes(): []const u8 {
        if (_ == ObjectKind.Tree) return "tree";
        if (_ == ObjectKind.Blob) return "blob";
        if (_ == ObjectKind.Commit) return "commit";
        return "tag";
    }

    pub static fn fromBytes(s: []const u8): ObjectKind? {
        if (std.mem.eql(u8, s, "tree")) return ObjectKind.Tree;
        if (std.mem.eql(u8, s, "blob")) return ObjectKind.Blob;
        if (std.mem.eql(u8, s, "commit")) return ObjectKind.Commit;
        if (std.mem.eql(u8, s, "tag")) return ObjectKind.Tag;
        return null;
    }

    pub fn isTree(): bool {
        return _ == ObjectKind.Tree;
    }

    pub fn isBlob(): bool {
        return _ == ObjectKind.Blob;
    }

    pub fn isCommit(): bool {
        return _ == ObjectKind.Commit;
    }

    pub fn isTag(): bool {
        return _ == ObjectKind.Tag;
    }
}

/// Error categories for decoding, encoding, and validating Git objects.
pub enum ObjectErrorKind {
    None,
    InvalidKind,
    InvalidHeader,
    InvalidHash,
    InvalidSignature,
    InvalidMode,
    InvalidPath,
    MissingField,
    UnexpectedEof,
    NewlineInHeader,
    NotFound,
    KindMismatch,
    OutOfMemory,
}

/// Structured error returned by `gix-object` parsers and encoders.
pub struct ObjectError {
    pub kind: ObjectErrorKind,
    pub detail: []const u8,

    pub static fn ok(): ObjectError {
        return ObjectError{ kind: ObjectErrorKind.None, detail: "" };
    }

    pub static fn fail(kind: ObjectErrorKind, detail: []const u8): ObjectError {
        return ObjectError{ kind: kind, detail: detail };
    }

    pub fn isOk(): bool {
        return _.kind == ObjectErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != ObjectErrorKind.None;
    }
}

/// Stack buffer for a formatted Git loose object header (`"<kind> <size>\0"`).
pub struct LooseHeaderBuf {
    pub buf: [32]u8,
    pub len: usize,

    pub static fn empty(): LooseHeaderBuf {
        return LooseHeaderBuf{ buf: @splat(0), len: 0 };
    }

    pub fn asSlice(): []const u8 {
        return _.buf[0.._.len];
    }
}

/// Decoded loose object header (`kind`, `size`, and total header byte length including NUL).
pub struct DecodedLooseHeader {
    pub ok: bool,
    pub kind: ObjectKind,
    pub size: u64,
    pub header_len: usize,
    pub err: ObjectError,

    pub static fn success(kind: ObjectKind, size: u64, header_len: usize): DecodedLooseHeader {
        return DecodedLooseHeader{
            ok: true,
            kind: kind,
            size: size,
            header_len: header_len,
            err: ObjectError.ok(),
        };
    }

    pub static fn failure(err: ObjectError): DecodedLooseHeader {
        return DecodedLooseHeader{
            ok: false,
            kind: ObjectKind.Blob,
            size: 0,
            header_len: 0,
            err: err,
        };
    }
}

/// Encode a Git loose object header (`"<kind> <size>\0"`) into a stack `LooseHeaderBuf`.
pub fn encodeLooseHeader(kind: ObjectKind, size: u64): LooseHeaderBuf {
    let out = LooseHeaderBuf.empty();
    const kind_bytes = kind.asBytes();
    let pos: usize = 0;
    let i: usize = 0;
    while (i < kind_bytes.len && pos < 30) {
        out.buf[pos] = kind_bytes[i];
        pos += 1;
        i += 1;
    }
    out.buf[pos] = ' ';
    pos += 1;
    let num_buf: [24]u8 = @splat(0);
    const num_slice = std.fmt.bufPrint(&num_buf, "{d}", .{size}) catch "";
    let j: usize = 0;
    while (j < num_slice.len && pos < 31) {
        out.buf[pos] = num_slice[j];
        pos += 1;
        j += 1;
    }
    out.buf[pos] = 0;
    pos += 1;
    out.len = pos;
    return out;
}

/// Decode a Git loose object header (`"<kind> <size>\0"`).
pub fn decodeLooseHeader(input: []const u8): DecodedLooseHeader {
    const nul_pos = std.mem.indexOfScalar(u8, input, 0) ??
        return DecodedLooseHeader.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "missing NUL terminator"));
    const header = input[0..nul_pos];
    const sp_pos = std.mem.indexOfScalar(u8, header, ' ') ??
        return DecodedLooseHeader.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "missing space separator"));
    const kind_str = header[0..sp_pos];
    const size_str = header[sp_pos + 1 .. header.len];
    const kind = ObjectKind.fromBytes(kind_str) ??
        return DecodedLooseHeader.failure(ObjectError.fail(ObjectErrorKind.InvalidKind, "unknown object kind"));
    if (size_str.len == 0) {
        return DecodedLooseHeader.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "empty object size"));
    }
    let size: u64 = 0;
    let i: usize = 0;
    while (i < size_str.len) {
        const c = size_str[i];
        if (c < '0' || c > '9') {
            return DecodedLooseHeader.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "non-digit in object size"));
        }
        size = size * 10 + @as(u64, c - '0');
        i += 1;
    }
    return DecodedLooseHeader.success(kind, size, nul_pos + 1);
}

/// Compute the Git `ObjectId` (SHA-1 or SHA-256) of an object with `kind` and raw `payload`.
pub fn computeObjectId(hash_kind: HashKind, kind: ObjectKind, payload: []const u8): ObjectId {
    let h = hasher(hash_kind);
    const hdr = encodeLooseHeader(kind, @intCast(payload.len));
    h.update(hdr.asSlice());
    h.update(payload);
    return h.tryFinalize();
}

/// Append a byte slice to an `ObjList<u8>`.
pub fn appendBytes(out: *ObjList<u8>, bytes: []const u8) {
    out.pushSlice(bytes);
}

/// Append a single newline (`\n`).
pub fn writeNl(out: *ObjList<u8>) {
    out.push('\n');
}

/// Append a single-line header field (`"<name> <value>\n"`), rejecting embedded newlines.
pub fn writeHeaderField(out: *ObjList<u8>, name: []const u8, value: []const u8): ObjectError {
    if (std.mem.indexOfScalar(u8, name, '\n') != null || std.mem.indexOfScalar(u8, value, '\n') != null) {
        return ObjectError.fail(ObjectErrorKind.NewlineInHeader, "newline not allowed in single-line header");
    }
    out.pushSlice(name);
    out.push(' ');
    out.pushSlice(value);
    out.push('\n');
    return ObjectError.ok();
}

/// Append a multi-line header field (`"<name> <line1>\n <line2>\n"`), prefixing continuation lines with a space.
pub fn writeHeaderFieldMultiLine(out: *ObjList<u8>, name: []const u8, value: []const u8): ObjectError {
    if (std.mem.indexOfScalar(u8, name, '\n') != null) {
        return ObjectError.fail(ObjectErrorKind.NewlineInHeader, "newline not allowed in header name");
    }
    out.pushSlice(name);
    out.push(' ');
    let i: usize = 0;
    while (i < value.len) {
        const c = value[i];
        out.push(c);
        if (c == '\n' && i + 1 < value.len) {
            out.push(' ');
        }
        i += 1;
    }
    if (value.len == 0 || value[value.len - 1] != '\n') {
        out.push('\n');
    }
    return ObjectError.ok();
}

/// Append a trusted hex object id header (`"<name> <hex_oid>\n"`).
pub fn writeTrustedHeaderId(out: *ObjList<u8>, name: []const u8, oid: ObjectId) {
    out.pushSlice(name);
    out.push(' ');
    let hex_buf: [64]u8 = @splat(0);
    const hex_slice = oid.hexToBuf(&hex_buf);
    out.pushSlice(hex_slice);
    out.push('\n');
}
