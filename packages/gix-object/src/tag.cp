// Git Tag objects: TagRefIter, TagRef, Tag, decode/write, PGP/SSH signature split (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { SignatureRef } from "gix-actor";
import { ObjList } from "./list.cp";
import {
    ObjectKind,
    ObjectError,
    ObjectErrorKind,
    computeObjectId,
    writeHeaderField,
    writeTrustedHeaderId,
    writeNl,
} from "./kind.cp";
import { parseHeaderField, parseHexHashHeader, parseObjectIdHex, parseSignatureValue } from "./parse.cp";
import { writeSignatureHeader } from "./commit.cp";

pub const PGP_SIG_BEGIN: []const u8 = "-----BEGIN PGP SIGNATURE-----";
pub const SSH_SIG_BEGIN: []const u8 = "-----BEGIN SSH SIGNATURE-----";
pub const X509_SIG_BEGIN: []const u8 = "-----BEGIN SIGNED MESSAGE-----";

/// Split result separating a tag message body from an embedded armored signature.
pub struct TagMessageSplit {
    pub message_text: []const u8,
    pub pgp_signature: ([]const u8)?,
}

/// Split a tag body into `(message_text, optional armored signature)`.
pub fn splitTagSignature(raw_message: []const u8): TagMessageSplit {
    let sig_pos: usize? = std.mem.indexOf(u8, raw_message, PGP_SIG_BEGIN);
    if (sig_pos == null) {
        sig_pos = std.mem.indexOf(u8, raw_message, SSH_SIG_BEGIN);
    }
    if (sig_pos == null) {
        sig_pos = std.mem.indexOf(u8, raw_message, X509_SIG_BEGIN);
    }
    if (pos := sig_pos) {
        return TagMessageSplit{
            message_text: raw_message[0..pos],
            pgp_signature: raw_message[pos..raw_message.len],
        };
    }
    return TagMessageSplit{
        message_text: raw_message,
        pgp_signature: null,
    };
}

/// Token kinds yielded by `TagRefIter`.
pub enum TagTokenKind {
    Target,
    TargetKind,
    Name,
    Tagger,
    Body,
}

/// Single token yielded by `TagRefIter`.
pub struct TagToken {
    pub ok: bool,
    pub kind: TagTokenKind,
    pub value: []const u8,
    pub oid: ObjectId,
    pub target_kind: ObjectKind,
    pub tagger: SignatureRef?,
    pub pgp_signature: ([]const u8)?,
    pub err: ObjectError,

    pub static fn failure(err: ObjectError): TagToken {
        return TagToken{
            ok: false,
            kind: TagTokenKind.Body,
            value: "",
            oid: ObjectId.nullSha1(),
            target_kind: ObjectKind.Commit,
            tagger: null,
            pgp_signature: null,
            err: err,
        };
    }
}

/// State machine phases for `TagRefIter`.
pub enum TagIterState {
    Target,
    TargetKind,
    Name,
    Tagger,
    Body,
    Done,
}

/// Zero-copy streaming iterator over raw Git annotated tag bytes (mirrors `gix_object::TagRefIter`).
pub struct TagRefIter {
    pub data: []const u8,
    pub state: TagIterState,

    pub static fn fromBytes(data: []const u8): TagRefIter {
        return TagRefIter{ data: data, state: TagIterState.Target };
    }

    pub fn next(*_): TagToken? {
        if (_.state == TagIterState.Done) return null;

        if (_.state == TagIterState.Target) {
            const hdr = parseHexHashHeader(_.data, "object");
            if (!hdr.ok) {
                _.state = TagIterState.Done;
                return TagToken.failure(hdr.err);
            }
            const parsed = parseObjectIdHex(hdr.hex);
            if (!parsed.ok) {
                _.state = TagIterState.Done;
                return TagToken.failure(parsed.err);
            }
            _.data = hdr.rest;
            _.state = TagIterState.TargetKind;
            return TagToken{
                ok: true,
                kind: TagTokenKind.Target,
                value: hdr.hex,
                oid: parsed.oid,
                target_kind: ObjectKind.Commit,
                tagger: null,
                pgp_signature: null,
                err: ObjectError.ok(),
            };
        }

        if (_.state == TagIterState.TargetKind) {
            const hdr = parseHeaderField(_.data, "type");
            if (!hdr.ok) {
                _.state = TagIterState.Done;
                return TagToken.failure(hdr.err);
            }
            const kind_opt = ObjectKind.fromBytes(hdr.value);
            if (kind_opt == null) {
                _.state = TagIterState.Done;
                return TagToken.failure(ObjectError.fail(ObjectErrorKind.InvalidKind, "invalid tag target type"));
            }
            const kind = kind_opt ?? ObjectKind.Commit;
            _.data = hdr.rest;
            _.state = TagIterState.Name;
            return TagToken{
                ok: true,
                kind: TagTokenKind.TargetKind,
                value: hdr.value,
                oid: ObjectId.nullSha1(),
                target_kind: kind,
                tagger: null,
                pgp_signature: null,
                err: ObjectError.ok(),
            };
        }

        if (_.state == TagIterState.Name) {
            const hdr = parseHeaderField(_.data, "tag");
            if (!hdr.ok) {
                _.state = TagIterState.Done;
                return TagToken.failure(hdr.err);
            }
            _.data = hdr.rest;
            _.state = TagIterState.Tagger;
            return TagToken{
                ok: true,
                kind: TagTokenKind.Name,
                value: hdr.value,
                oid: ObjectId.nullSha1(),
                target_kind: ObjectKind.Commit,
                tagger: null,
                pgp_signature: null,
                err: ObjectError.ok(),
            };
        }

        if (_.state == TagIterState.Tagger) {
            _.state = TagIterState.Body;
            if (std.mem.startsWith(u8, _.data, "tagger ")) {
                const hdr = parseHeaderField(_.data, "tagger");
                if (!hdr.ok) {
                    _.state = TagIterState.Done;
                    return TagToken.failure(hdr.err);
                }
                const psig = parseSignatureValue(hdr.value);
                if (!psig.ok) {
                    _.state = TagIterState.Done;
                    return TagToken.failure(psig.err);
                }
                _.data = hdr.rest;
                return TagToken{
                    ok: true,
                    kind: TagTokenKind.Tagger,
                    value: hdr.value,
                    oid: ObjectId.nullSha1(),
                    target_kind: ObjectKind.Commit,
                    tagger: psig.sig,
                    pgp_signature: null,
                    err: ObjectError.ok(),
                };
            }
        }

        if (_.state == TagIterState.Body) {
            if (_.data.len > 0 && _.data[0] == '\n') {
                _.data = _.data[1.._.data.len];
            }
            const split = splitTagSignature(_.data);
            _.data = "";
            _.state = TagIterState.Done;
            return TagToken{
                ok: true,
                kind: TagTokenKind.Body,
                value: split.message_text,
                oid: ObjectId.nullSha1(),
                target_kind: ObjectKind.Commit,
                tagger: null,
                pgp_signature: split.pgp_signature,
                err: ObjectError.ok(),
            };
        }

        return null;
    }

    /// Convenience: return target `ObjectId` without parsing the entire tag.
    pub fn targetId(*_): ObjectId? {
        if (tok := _.next()) {
            if (tok.ok && tok.kind == TagTokenKind.Target) return tok.oid;
        }
        return null;
    }
}

/// Borrowed parsed Git annotated tag object (mirrors `gix_object::TagRef`).
pub struct TagRef {
    pub target_hex: []const u8,
    pub target: ObjectId,
    pub target_kind: ObjectKind,
    pub name: []const u8,
    pub tagger: SignatureRef?,
    pub message_text: []const u8,
    pub pgp_signature: ([]const u8)?,

    pub static fn empty(): TagRef {
        return TagRef{
            target_hex: "",
            target: ObjectId.nullSha1(),
            target_kind: ObjectKind.Commit,
            name: "",
            tagger: null,
            message_text: "",
            pgp_signature: null,
        };
    }

    pub fn writeTo(out: *ObjList<u8>): ObjectError {
        writeTrustedHeaderId(out, "object", _.target);
        const t_err = writeHeaderField(out, "type", _.target_kind.asBytes());
        if (t_err.isErr()) return t_err;
        const n_err = writeHeaderField(out, "tag", _.name);
        if (n_err.isErr()) return n_err;
        if (tg := _.tagger) {
            const tg_err = writeSignatureHeader(out, "tagger", tg);
            if (tg_err.isErr()) return tg_err;
        }
        if (_.message_text.len > 0 || _.pgp_signature != null) {
            writeNl(out);
            out.pushSlice(_.message_text);
            if (sig := _.pgp_signature) {
                out.pushSlice(sig);
            }
        }
        return ObjectError.ok();
    }

    pub fn objectId(hash_kind: HashKind): ObjectId {
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = _.writeTo(&buf);
        return computeObjectId(hash_kind, ObjectKind.Tag, buf.asSlice());
    }
}

/// Result of decoding a `TagRef`.
pub struct DecodeTagResult {
    pub ok: bool,
    pub tag: TagRef,
    pub err: ObjectError,

    pub static fn success(t: TagRef): DecodeTagResult {
        return DecodeTagResult{ ok: true, tag: t, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): DecodeTagResult {
        return DecodeTagResult{ ok: false, tag: TagRef.empty(), err: err };
    }
}

/// Decode raw Git annotated tag bytes into a `TagRef`.
pub fn decodeTagRef(data: []const u8): DecodeTagResult {
    let it = TagRefIter.fromBytes(data);
    let t = TagRef.empty();
    while (tok := it.next()) {
        if (!tok.ok) return DecodeTagResult.failure(tok.err);
        if (tok.kind == TagTokenKind.Target) {
            t.target_hex = tok.value;
            t.target = tok.oid;
        } else if (tok.kind == TagTokenKind.TargetKind) {
            t.target_kind = tok.target_kind;
        } else if (tok.kind == TagTokenKind.Name) {
            t.name = tok.value;
        } else if (tok.kind == TagTokenKind.Tagger) {
            t.tagger = tok.tagger;
        } else if (tok.kind == TagTokenKind.Body) {
            t.message_text = tok.value;
            t.pgp_signature = tok.pgp_signature;
        }
    }
    return DecodeTagResult.success(t);
}

/// Mutable owned Git annotated tag object (mirrors `gix_object::Tag`).
pub struct Tag {
    pub allocator: std.mem.Allocator,
    pub target: ObjectId,
    pub target_kind: ObjectKind,
    pub name: []const u8,
    pub tagger: SignatureRef?,
    pub message_text: []const u8,
    pub pgp_signature: ([]const u8)?,

    pub static fn create(
        allocator: std.mem.Allocator,
        target: ObjectId,
        target_kind: ObjectKind,
        name: []const u8,
        tagger: SignatureRef?,
        message_text: []const u8,
        pgp_signature: ([]const u8)?,
    ): !Tag {
        const name_copy = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(name_copy); } }
        const msg_copy = try unsafe { allocator.dupe(u8, message_text) };
        errdefer { unsafe { allocator.free(msg_copy); } }
        let sig_copy: ([]const u8)? = null;
        if (s := pgp_signature) {
            sig_copy = try unsafe { allocator.dupe(u8, s) };
        }
        return Tag{
            allocator: allocator,
            target: target,
            target_kind: target_kind,
            name: name_copy,
            tagger: tagger,
            message_text: msg_copy,
            pgp_signature: sig_copy,
        };
    }

    pub fn deinit(*_) {
        if (_.name.len > 0) unsafe { _.allocator.free(_.name); }
        if (_.message_text.len > 0) unsafe { _.allocator.free(_.message_text); }
        if (s := _.pgp_signature) {
            if (s.len > 0) unsafe { _.allocator.free(s); }
        }
    }

    pub fn asRef(): TagRef {
        return TagRef{
            target_hex: "",
            target: _.target,
            target_kind: _.target_kind,
            name: _.name,
            tagger: _.tagger,
            message_text: _.message_text,
            pgp_signature: _.pgp_signature,
        };
    }

    pub fn writeTo(out: *ObjList<u8>): ObjectError {
        return _.asRef().writeTo(out);
    }

    pub fn objectId(hash_kind: HashKind): ObjectId {
        return _.asRef().objectId(hash_kind);
    }
}
