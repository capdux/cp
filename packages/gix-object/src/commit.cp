// Git Commit objects: CommitRefIter, CommitRef, Commit, ExtraHeader, decode/write (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { SignatureRef, Signature } from "gix-actor";
import { ObjList } from "./list.cp";
import {
    ObjectKind,
    ObjectError,
    ObjectErrorKind,
    LooseHeaderBuf,
    encodeLooseHeader,
    computeObjectId,
    writeHeaderField,
    writeHeaderFieldMultiLine,
    writeTrustedHeaderId,
    writeNl,
} from "./kind.cp";
import {
    parseHeaderField,
    parseAnyHeaderFieldMultiLine,
    parseHexHashHeader,
    parseObjectIdHex,
    parseSignatureValue,
    unfoldHeaderValue,
} from "./parse.cp";
import { CommitMessageRef, TrailerIter } from "./commit_message.cp";

/// Borrowed extra commit header key/value pair (e.g. `gpgsig`, `mergetag`).
pub struct ExtraHeaderRef {
    pub name: []const u8,
    pub value: []const u8,

    pub static fn new(name: []const u8, value: []const u8): ExtraHeaderRef {
        return ExtraHeaderRef{ name: name, value: value };
    }

    pub fn eql(other: ExtraHeaderRef): bool {
        return std.mem.eql(u8, _.name, other.name) && std.mem.eql(u8, _.value, other.value);
    }
}

/// Owned extra commit header key/value pair.
pub struct ExtraHeader {
    pub name: []const u8,
    pub value: []const u8,

    pub static fn create(allocator: std.mem.Allocator, name: []const u8, value: []const u8): !ExtraHeader {
        const nc = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(nc); } }
        const vc = try unsafe { allocator.dupe(u8, value) };
        return ExtraHeader{ name: nc, value: vc };
    }

    pub fn freeOwned(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.value.len > 0) unsafe { allocator.free(_.value); }
        _.name = "";
        _.value = "";
    }

    pub fn asRef(): ExtraHeaderRef {
        return ExtraHeaderRef{ name: _.name, value: _.value };
    }
}

/// Token types yielded by `CommitRefIter`.
pub enum CommitTokenKind {
    Tree,
    Parent,
    Author,
    Committer,
    Encoding,
    ExtraHeader,
    MessageBody,
}

/// A single parsed token from `CommitRefIter`.
pub struct CommitToken {
    pub ok: bool,
    pub kind: CommitTokenKind,
    pub name: []const u8,
    pub value: []const u8,
    pub oid: ObjectId,
    pub sig: SignatureRef,
    pub err: ObjectError,

    pub static fn failure(err: ObjectError): CommitToken {
        return CommitToken{
            ok: false,
            kind: CommitTokenKind.MessageBody,
            name: "",
            value: "",
            oid: ObjectId.nullSha1(),
            sig: SignatureRef.new("", "", ""),
            err: err,
        };
    }
}

/// Parser state machine phases for `CommitRefIter`.
pub enum CommitIterState {
    Tree,
    Parents,
    Author,
    Committer,
    Encoding,
    ExtraHeaders,
    MessageBody,
    Done,
}

/// Zero-copy streaming iterator over raw Git commit bytes (mirrors `gix_object::CommitRefIter`).
pub struct CommitRefIter {
    pub data: []const u8,
    pub state: CommitIterState,

    pub static fn fromBytes(data: []const u8): CommitRefIter {
        return CommitRefIter{ data: data, state: CommitIterState.Tree };
    }

    pub fn next(*_): CommitToken? {
        if (_.state == CommitIterState.Done) return null;

        if (_.state == CommitIterState.Tree) {
            const hdr = parseHexHashHeader(_.data, "tree");
            if (!hdr.ok) {
                _.state = CommitIterState.Done;
                return CommitToken.failure(hdr.err);
            }
            const parsed = parseObjectIdHex(hdr.hex);
            if (!parsed.ok) {
                _.state = CommitIterState.Done;
                return CommitToken.failure(parsed.err);
            }
            _.data = hdr.rest;
            _.state = CommitIterState.Parents;
            return CommitToken{
                ok: true,
                kind: CommitTokenKind.Tree,
                name: "tree",
                value: hdr.hex,
                oid: parsed.oid,
                sig: SignatureRef.new("", "", ""),
                err: ObjectError.ok(),
            };
        }

        if (_.state == CommitIterState.Parents) {
            if (std.mem.startsWith(u8, _.data, "parent ")) {
                const hdr = parseHexHashHeader(_.data, "parent");
                if (!hdr.ok) {
                    _.state = CommitIterState.Done;
                    return CommitToken.failure(hdr.err);
                }
                const parsed = parseObjectIdHex(hdr.hex);
                if (!parsed.ok) {
                    _.state = CommitIterState.Done;
                    return CommitToken.failure(parsed.err);
                }
                _.data = hdr.rest;
                return CommitToken{
                    ok: true,
                    kind: CommitTokenKind.Parent,
                    name: "parent",
                    value: hdr.hex,
                    oid: parsed.oid,
                    sig: SignatureRef.new("", "", ""),
                    err: ObjectError.ok(),
                };
            }
            _.state = CommitIterState.Author;
        }

        if (_.state == CommitIterState.Author) {
            const hdr = parseHeaderField(_.data, "author");
            if (!hdr.ok) {
                _.state = CommitIterState.Done;
                return CommitToken.failure(hdr.err);
            }
            const psig = parseSignatureValue(hdr.value);
            if (!psig.ok) {
                _.state = CommitIterState.Done;
                return CommitToken.failure(psig.err);
            }
            _.data = hdr.rest;
            _.state = CommitIterState.Committer;
            return CommitToken{
                ok: true,
                kind: CommitTokenKind.Author,
                name: "author",
                value: hdr.value,
                oid: ObjectId.nullSha1(),
                sig: psig.sig,
                err: ObjectError.ok(),
            };
        }

        if (_.state == CommitIterState.Committer) {
            const hdr = parseHeaderField(_.data, "committer");
            if (!hdr.ok) {
                _.state = CommitIterState.Done;
                return CommitToken.failure(hdr.err);
            }
            const psig = parseSignatureValue(hdr.value);
            if (!psig.ok) {
                _.state = CommitIterState.Done;
                return CommitToken.failure(psig.err);
            }
            _.data = hdr.rest;
            _.state = CommitIterState.Encoding;
            return CommitToken{
                ok: true,
                kind: CommitTokenKind.Committer,
                name: "committer",
                value: hdr.value,
                oid: ObjectId.nullSha1(),
                sig: psig.sig,
                err: ObjectError.ok(),
            };
        }

        if (_.state == CommitIterState.Encoding) {
            _.state = CommitIterState.ExtraHeaders;
            if (std.mem.startsWith(u8, _.data, "encoding ")) {
                const hdr = parseHeaderField(_.data, "encoding");
                if (!hdr.ok) {
                    _.state = CommitIterState.Done;
                    return CommitToken.failure(hdr.err);
                }
                _.data = hdr.rest;
                return CommitToken{
                    ok: true,
                    kind: CommitTokenKind.Encoding,
                    name: "encoding",
                    value: hdr.value,
                    oid: ObjectId.nullSha1(),
                    sig: SignatureRef.new("", "", ""),
                    err: ObjectError.ok(),
                };
            }
        }

        if (_.state == CommitIterState.ExtraHeaders) {
            if (_.data.len > 0 && _.data[0] != '\n') {
                const hdr = parseAnyHeaderFieldMultiLine(_.data);
                if (!hdr.ok) {
                    _.state = CommitIterState.Done;
                    return CommitToken.failure(hdr.err);
                }
                _.data = hdr.rest;
                return CommitToken{
                    ok: true,
                    kind: CommitTokenKind.ExtraHeader,
                    name: hdr.name,
                    value: hdr.value,
                    oid: ObjectId.nullSha1(),
                    sig: SignatureRef.new("", "", ""),
                    err: ObjectError.ok(),
                };
            }
            if (_.data.len > 0 && _.data[0] == '\n') {
                _.data = _.data[1.._.data.len];
            }
            _.state = CommitIterState.MessageBody;
        }

        if (_.state == CommitIterState.MessageBody) {
            const msg = _.data;
            _.data = "";
            _.state = CommitIterState.Done;
            return CommitToken{
                ok: true,
                kind: CommitTokenKind.MessageBody,
                name: "",
                value: msg,
                oid: ObjectId.nullSha1(),
                sig: SignatureRef.new("", "", ""),
                err: ObjectError.ok(),
            };
        }

        return null;
    }

    /// Convenience: extract the tree `ObjectId` without decoding the rest of the commit.
    pub fn treeId(*_): ObjectId? {
        if (tok := _.next()) {
            if (tok.ok && tok.kind == CommitTokenKind.Tree) return tok.oid;
        }
        return null;
    }
}

/// Borrowed parsed Git commit object (mirrors `gix_object::CommitRef`).
pub struct CommitRef {
    pub tree: []const u8,
    pub tree_oid: ObjectId,
    pub parents: ObjList<ObjectId>,
    pub author: SignatureRef,
    pub committer: SignatureRef,
    pub encoding: ([]const u8)?,
    pub extra_headers: ObjList<ExtraHeaderRef>,
    pub message_raw: []const u8,

    pub static fn empty(): CommitRef {
        return CommitRef{
            tree: "",
            tree_oid: ObjectId.nullSha1(),
            parents: ObjList<ObjectId>.new(),
            author: SignatureRef.new("", "", ""),
            committer: SignatureRef.new("", "", ""),
            encoding: null,
            extra_headers: ObjList<ExtraHeaderRef>.new(),
            message_raw: "",
        };
    }

    pub fn deinit(*_) {
        _.parents.deinit();
        _.extra_headers.deinit();
    }

    pub fn treeId(): ObjectId {
        return _.tree_oid;
    }

    pub fn parentCount(): usize {
        return _.parents.len;
    }

    pub fn messageRef(): CommitMessageRef {
        return CommitMessageRef.fromBytes(_.message_raw);
    }

    pub fn messageTitle(): []const u8 {
        return _.messageRef().title;
    }

    pub fn trailers(): TrailerIter {
        return _.messageRef().trailers();
    }

    /// Return the raw `gpgsig` (or `gpgsig-sha256`) header value if present.
    pub fn extraHeader(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.extra_headers.len) {
            if (std.mem.eql(u8, _.extra_headers.ptr[i].name, name)) {
                return _.extra_headers.ptr[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn writeTo(out: *ObjList<u8>): ObjectError {
        writeTrustedHeaderId(out, "tree", _.tree_oid);
        let i: usize = 0;
        while (i < _.parents.len) {
            writeTrustedHeaderId(out, "parent", _.parents.ptr[i]);
            i += 1;
        }
        const a_err = writeSignatureHeader(out, "author", _.author);
        if (a_err.isErr()) return a_err;
        const c_err = writeSignatureHeader(out, "committer", _.committer);
        if (c_err.isErr()) return c_err;
        if (enc := _.encoding) {
            const e_err = writeHeaderField(out, "encoding", enc);
            if (e_err.isErr()) return e_err;
        }
        let h: usize = 0;
        while (h < _.extra_headers.len) {
            const eh = _.extra_headers.ptr[h];
            let unfolded = ObjList<u8>.new();
            defer unfolded.deinit();
            unfoldHeaderValue(eh.value, &unfolded);
            const eh_err = writeHeaderFieldMultiLine(out, eh.name, unfolded.asSlice());
            if (eh_err.isErr()) return eh_err;
            h += 1;
        }
        writeNl(out);
        out.pushSlice(_.message_raw);
        return ObjectError.ok();
    }
}

/// Result of decoding a `CommitRef`.
pub struct DecodeCommitResult {
    pub ok: bool,
    pub commit: CommitRef,
    pub err: ObjectError,

    pub static fn success(c: CommitRef): DecodeCommitResult {
        return DecodeCommitResult{ ok: true, commit: c, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): DecodeCommitResult {
        return DecodeCommitResult{ ok: false, commit: CommitRef.empty(), err: err };
    }
}

/// Decode raw Git commit bytes into a `CommitRef`.
pub fn decodeCommitRef(data: []const u8): DecodeCommitResult {
    let it = CommitRefIter.fromBytes(data);
    let c = CommitRef.empty();
    while (tok := it.next()) {
        if (!tok.ok) {
            c.deinit();
            return DecodeCommitResult.failure(tok.err);
        }
        if (tok.kind == CommitTokenKind.Tree) {
            c.tree = tok.value;
            c.tree_oid = tok.oid;
        } else if (tok.kind == CommitTokenKind.Parent) {
            c.parents.push(tok.oid);
        } else if (tok.kind == CommitTokenKind.Author) {
            c.author = tok.sig;
        } else if (tok.kind == CommitTokenKind.Committer) {
            c.committer = tok.sig;
        } else if (tok.kind == CommitTokenKind.Encoding) {
            c.encoding = tok.value;
        } else if (tok.kind == CommitTokenKind.ExtraHeader) {
            c.extra_headers.push(ExtraHeaderRef.new(tok.name, tok.value));
        } else if (tok.kind == CommitTokenKind.MessageBody) {
            c.message_raw = tok.value;
        }
    }
    return DecodeCommitResult.success(c);
}

/// Mutable owned Git commit object (mirrors `gix_object::Commit`).
pub struct Commit {
    pub allocator: std.mem.Allocator,
    pub tree: ObjectId,
    pub parents: ObjList<ObjectId>,
    pub author: SignatureRef,
    pub committer: SignatureRef,
    pub encoding: ([]const u8)?,
    pub extra_headers: ObjList<ExtraHeader>,
    pub message_raw: []const u8,

    pub static fn create(
        allocator: std.mem.Allocator,
        tree: ObjectId,
        author: SignatureRef,
        committer: SignatureRef,
        message_raw: []const u8,
    ): !Commit {
        const msg_copy = try unsafe { allocator.dupe(u8, message_raw) };
        return Commit{
            allocator: allocator,
            tree: tree,
            parents: ObjList<ObjectId>.new(),
            author: author,
            committer: committer,
            encoding: null,
            extra_headers: ObjList<ExtraHeader>.new(),
            message_raw: msg_copy,
        };
    }

    pub fn deinit(*_) {
        _.parents.deinit();
        let i: usize = 0;
        while (i < _.extra_headers.len) {
            _.extra_headers.ptr[i].freeOwned(_.allocator);
            i += 1;
        }
        _.extra_headers.deinit();
        if (_.message_raw.len > 0) unsafe { _.allocator.free(_.message_raw); }
        if (enc := _.encoding) {
            if (enc.len > 0) unsafe { _.allocator.free(enc); }
        }
    }

    pub fn addParent(*_, parent: ObjectId) {
        _.parents.push(parent);
    }

    pub fn addExtraHeader(*_, name: []const u8, value: []const u8): !void {
        const eh = try ExtraHeader.create(_.allocator, name, value);
        _.extra_headers.push(eh);
    }

    pub fn writeTo(out: *ObjList<u8>): ObjectError {
        writeTrustedHeaderId(out, "tree", _.tree);
        let i: usize = 0;
        while (i < _.parents.len) {
            writeTrustedHeaderId(out, "parent", _.parents.ptr[i]);
            i += 1;
        }
        const a_err = writeSignatureHeader(out, "author", _.author);
        if (a_err.isErr()) return a_err;
        const c_err = writeSignatureHeader(out, "committer", _.committer);
        if (c_err.isErr()) return c_err;
        if (enc := _.encoding) {
            const e_err = writeHeaderField(out, "encoding", enc);
            if (e_err.isErr()) return e_err;
        }
        let h: usize = 0;
        while (h < _.extra_headers.len) {
            const eh = _.extra_headers.ptr[h];
            const eh_err = writeHeaderFieldMultiLine(out, eh.name, eh.value);
            if (eh_err.isErr()) return eh_err;
            h += 1;
        }
        writeNl(out);
        out.pushSlice(_.message_raw);
        return ObjectError.ok();
    }

    pub fn objectId(hash_kind: HashKind): ObjectId {
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = _.writeTo(&buf);
        return computeObjectId(hash_kind, ObjectKind.Commit, buf.asSlice());
    }
}

/// Write `<header_name> <name> <<email>> <time>\n` into `out`.
pub fn writeSignatureHeader(out: *ObjList<u8>, header_name: []const u8, sig: SignatureRef): ObjectError {
    if (std.mem.indexOfScalar(u8, sig.name, '\n') != null || std.mem.indexOfScalar(u8, sig.email, '\n') != null) {
        return ObjectError.fail(ObjectErrorKind.NewlineInHeader, "newline not allowed in signature");
    }
    out.pushSlice(header_name);
    out.push(' ');
    out.pushSlice(sig.name);
    out.pushSlice(" <");
    out.pushSlice(sig.email);
    out.pushSlice("> ");
    out.pushSlice(sig.time);
    out.push('\n');
    return ObjectError.ok();
}
