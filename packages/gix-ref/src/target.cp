// Reference target types (`Kind`, `TargetRef`, `Target`) and loose target decoding.
// 1:1 port of `gix-ref/src/target.rs` and `Kind`/`Target`/`TargetRef` in `gix-ref/src/lib.rs`.

const std = @import("std");
import { Kind as HashKind, ObjectId, Oid, Ordering } from "gix-hash";
import { ByteBuf, appendSlice } from "./buf.cp";
import { FullName, FullNameRef } from "./fullname.cp";
import {
    LooseDecodeError,
    ParsedLooseTargetKind,
    parseLooseRefContents,
    validateSymbolicTarget,
} from "./parse.cp";

/// Denotes the kind of reference (`gix_ref::Kind`).
pub enum Kind {
    Object,
    Symbolic,
}

/// Borrowed reference target (`gix_ref::TargetRef`).
pub struct TargetRef {
    pub kind_val: Kind = Kind.Object;
    pub oid_val: ObjectId = ObjectId.nullSha1(),
    pub sym_val: FullNameRef = FullNameRef {};

    pub static fn object(oid_in: ObjectId): TargetRef {
        return TargetRef { kind_val: Kind.Object, oid_val: oid_in, sym_val: FullNameRef {} };
    }

    pub static fn fromOid(oid_in: Oid): TargetRef {
        return TargetRef.object(ObjectId.fromOid(oid_in));
    }

    pub static fn symbolic(name: FullNameRef): TargetRef {
        return TargetRef { kind_val: Kind.Symbolic, oid_val: ObjectId.nullSha1(), sym_val: name };
    }

    pub fn kind(): Kind { return _.kind_val; }

    pub fn tryId(): ObjectId? {
        if (_.kind_val == Kind.Object) return _.oid_val;
        return null;
    }

    pub fn id(): ObjectId {
        if (_.kind_val != Kind.Object) {
            @panic("BUG: tries to obtain object id from symbolic target");
        }
        return _.oid_val;
    }

    pub fn tryName(): FullNameRef? {
        if (_.kind_val == Kind.Symbolic) return _.sym_val;
        return null;
    }

    pub fn intoOwned(): Target {
        if (_.kind_val == Kind.Object) return Target.object(_.oid_val);
        return Target.symbolic(_.sym_val.toOwned());
    }

    pub fn eql(other: TargetRef): bool {
        if (_.kind_val != other.kind_val) return false;
        if (_.kind_val == Kind.Object) return _.oid_val.eql(other.oid_val);
        return _.sym_val.eql(other.sym_val);
    }

    pub fn cmp(other: TargetRef): Ordering {
        if (_.kind_val != other.kind_val) {
            return if (_.kind_val == Kind.Object) Ordering.Less else Ordering.Greater;
        }
        if (_.kind_val == Kind.Object) return _.oid_val.cmp(other.oid_val);
        return _.sym_val.cmp(other.sym_val);
    }
}

/// Owned reference target (`gix_ref::Target`).
pub struct Target {
    pub kind_val: Kind = Kind.Object;
    pub oid_val: ObjectId = ObjectId.nullSha1(),
    pub sym_val: FullName = FullName {},

    pub static fn object(oid_in: ObjectId): Target {
        return Target { kind_val: Kind.Object, oid_val: oid_in, sym_val: FullName {} };
    }

    pub static fn symbolic(name: FullName): Target {
        return Target { kind_val: Kind.Symbolic, oid_val: ObjectId.nullSha1(), sym_val: name };
    }

    pub static fn fromRef(src: TargetRef): Target { return src.intoOwned(); }

    pub fn deinit(*_) {
        if (_.kind_val == Kind.Symbolic) {
            _.sym_val.deinit();
        }
    }

    pub fn clone(): Target {
        if (_.kind_val == Kind.Object) return Target.object(_.oid_val);
        return Target.symbolic(_.sym_val.clone());
    }

    pub fn kind(): Kind { return _.kind_val; }

    pub fn isNull(): bool {
        if (_.kind_val == Kind.Object) return _.oid_val.isNull();
        return false;
    }

    pub fn toRef(): TargetRef {
        if (_.kind_val == Kind.Object) return TargetRef.object(_.oid_val);
        return TargetRef.symbolic(_.sym_val.asRef());
    }

    pub fn tryId(): ObjectId? {
        if (_.kind_val == Kind.Object) return _.oid_val;
        return null;
    }

    pub fn id(): ObjectId {
        if (_.kind_val != Kind.Object) {
            @panic("BUG: tries to obtain object id from symbolic target");
        }
        return _.oid_val;
    }

    pub fn tryName(): FullNameRef? {
        if (_.kind_val == Kind.Symbolic) return _.sym_val.asRef();
        return null;
    }

    /// Format this target in Git loose ref format (`<hex>` or `ref: <name>`) into `out`.
    pub fn writeDisplay(out: *ByteBuf) {
        if (_.kind_val == Kind.Object) {
            out.writeOidHex(_.oid_val);
        } else {
            appendSlice(out, "ref: ");
            appendSlice(out, _.sym_val.asBstr());
        }
    }

    /// Format this target as a complete loose ref file line (with trailing `\n`) into `out`.
    pub fn writeLooseFileLine(out: *ByteBuf) {
        _.writeDisplay(out);
        out.push('\n');
    }

    pub fn eql(other: Target): bool { return _.toRef().eql(other.toRef()); }
    pub fn eqlRef(other: TargetRef): bool { return _.toRef().eql(other); }
    pub fn cmp(other: Target): Ordering { return _.toRef().cmp(other.toRef()); }
}

/// Result of decoding a loose reference target from file bytes.
pub struct TargetDecodeResult {
    pub ok: bool = false;
    pub value: Target = Target {},
    pub err: LooseDecodeError = LooseDecodeError {},

    pub static fn success(t: Target): TargetDecodeResult {
        return TargetDecodeResult { ok: true, value: t, err: LooseDecodeError.ok() };
    }

    pub static fn failure(e: LooseDecodeError): TargetDecodeResult {
        return TargetDecodeResult { ok: false, value: Target {}, err: e };
    }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

/// Decode loose reference file bytes into a validated `Target`.
pub fn decodeLooseTarget(path_contents: []const u8, object_hash: HashKind): TargetDecodeResult {
    const parsed_opt = parseLooseRefContents(path_contents, object_hash);
    const parsed = parsed_opt ?? return TargetDecodeResult.failure(
        LooseDecodeError.corrupt("Reference content could not be parsed"),
    );

    if (parsed.kind == ParsedLooseTargetKind.Id) {
        return TargetDecodeResult.success(Target.object(parsed.oid));
    }

    const v_err = validateSymbolicTarget(parsed.symbolic);
    if (v_err.isErr()) {
        return TargetDecodeResult.failure(v_err);
    }
    return TargetDecodeResult.success(Target.symbolic(FullName.fromUnchecked(parsed.symbolic)));
}
