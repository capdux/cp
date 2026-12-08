// Backend-agnostic `Reference` and loose `LooseReference` types.
// 1:1 port of `gix-ref/src/raw.rs` and `gix-ref/src/store/file/loose/mod.rs`.

const std = @import("std");
import { Kind as HashKind, ObjectId, Ordering } from "gix-hash";
import { FullName, FullNameRef } from "./fullname.cp";
import { Namespace } from "./namespace.cp";
import { Kind, Target, TargetRef, decodeLooseTarget } from "./target.cp";
import { LooseDecodeError } from "./parse.cp";

/// A fully owned backend-agnostic Git reference (`gix_ref::Reference`).
pub struct Reference {
    /// The path to uniquely identify this ref within its store.
    pub name: FullName = FullName {},
    /// The target of the reference, either a symbolic reference by full name or
    /// a direct object by its id.
    pub target: Target = Target {},
    /// The fully peeled object to which this reference ultimately points after
    /// following all symbolic refs and annotated tags.
    pub peeled: ObjectId? = null;

    /// Construct a new `Reference`.
    pub static fn new(name: FullName, target: Target, peeled: ObjectId?): Reference {
        return Reference {
            name: name,
            target: target,
            peeled: peeled,
        };
    }

    /// Construct a `Reference` from a `LooseReference` (with `peeled = null`).
    pub static fn fromLoose(loose_ref: LooseReference): Reference {
        return Reference {
            name: loose_ref.name,
            target: loose_ref.target,
            peeled: null,
        };
    }

    /// Free owned storage.
    pub fn deinit(*_) {
        _.name.deinit();
        _.target.deinit();
    }

    /// Clone this `Reference`.
    pub fn clone(): Reference {
        return Reference {
            name: _.name.clone(),
            target: _.target.clone(),
            peeled: _.peeled,
        };
    }

    /// Convert into a `LooseReference` (consuming `self` by move).
    pub fn intoLoose(*_): LooseReference {
        const out = LooseReference {
            name: _.name,
            target: _.target,
        };
        _.name = FullName {};
        _.target = Target {};
        _.peeled = null;
        return out;
    }

    /// Returns the kind of reference based on its target.
    pub fn kind(): Kind {
        return _.target.kind();
    }

    /// Return the full validated name of the reference with `namespace` stripped,
    /// or `null` if the reference name was not prefixed with `namespace`.
    pub fn nameWithoutNamespace(ns: Namespace): FullNameRef? {
        return ns.stripFromRef(_.name.asRef());
    }

    /// Strip `namespace` from our name as well as from our symbolic target name if symbolic.
    pub fn stripNamespace(*_, ns: Namespace) {
        ns.stripFullName(&_.name);
        if (_.target.kind_val == Kind.Symbolic) {
            ns.stripFullName(&_.target.sym_val);
        }
    }

    /// Structural equality against another `Reference`.
    pub fn eql(other: Reference): bool {
        if (!_.name.eql(other.name)) return false;
        if (!_.target.eql(other.target)) return false;
        if (p1 := _.peeled) {
            if (p2 := other.peeled) {
                return p1.eql(p2);
            }
            return false;
        }
        return other.peeled == null;
    }

    /// Name-only equality against a byte slice.
    pub fn eqlNameBytes(other: []const u8): bool {
        return _.name.eqlBytes(other);
    }

    /// Name-only equality against a `FullNameRef`.
    pub fn eqlFullNameRef(other: FullNameRef): bool {
        return _.name.eqlRef(other);
    }

    /// Lexicographical comparison (by name, then target, then peeled).
    pub fn cmp(other: Reference): Ordering {
        const c1 = _.name.cmp(other.name);
        if (c1 != Ordering.Equal) return c1;
        const c2 = _.target.cmp(other.target);
        if (c2 != Ordering.Equal) return c2;
        if (p1 := _.peeled) {
            if (p2 := other.peeled) {
                return p1.cmp(p2);
            }
            return Ordering.Greater;
        }
        return if (other.peeled == null) Ordering.Equal else Ordering.Less;
    }
}

/// Result of decoding a `LooseReference`.
pub struct LooseReferenceResult {
    pub ok: bool = false;
    pub value: LooseReference = LooseReference {},
    pub err: LooseDecodeError = LooseDecodeError {},

    pub static fn success(v: LooseReference): LooseReferenceResult {
        return LooseReferenceResult { ok: true, value: v, err: LooseDecodeError.ok() };
    }

    pub static fn failure(e: LooseDecodeError): LooseReferenceResult {
        return LooseReferenceResult { ok: false, value: LooseReference {}, err: e };
    }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

/// A Git reference stored directly as a file on disk (`gix_ref::file::loose::Reference`).
pub struct LooseReference {
    /// The path to uniquely identify this ref within its store.
    pub name: FullName = FullName {},
    /// The target of the reference, either symbolic or an object id.
    pub target: Target = Target {},

    /// Create a new `LooseReference` named `name` from the loose reference file contents
    /// in `path_contents`, parsing object ids as `object_hash`.
    /// Mirrors `gix_ref::file::loose::Reference::try_from_path`.
    pub static fn tryFromPath(
        name: FullName,
        path_contents: []const u8,
        object_hash: HashKind,
    ): LooseReferenceResult {
        const decoded = decodeLooseTarget(path_contents, object_hash);
        if (!decoded.ok) {
            return LooseReferenceResult.failure(decoded.err);
        }
        return LooseReferenceResult.success(LooseReference {
            name: name,
            target: decoded.value,
        });
    }

    /// Free owned storage.
    pub fn deinit(*_) {
        _.name.deinit();
        _.target.deinit();
    }

    /// Clone this `LooseReference`.
    pub fn clone(): LooseReference {
        return LooseReference {
            name: _.name.clone(),
            target: _.target.clone(),
        };
    }

    /// Convert into a backend-agnostic `Reference`.
    pub fn intoReference(*_): Reference {
        const out = Reference {
            name: _.name,
            target: _.target,
            peeled: null,
        };
        _.name = FullName {};
        _.target = Target {};
        return out;
    }

    /// Returns the kind of reference based on its target.
    pub fn kind(): Kind {
        return _.target.kind();
    }

    /// Structural equality against another `LooseReference`.
    pub fn eql(other: LooseReference): bool {
        return _.name.eql(other.name) && _.target.eql(other.target);
    }

    /// Name-only equality against a byte slice.
    pub fn eqlNameBytes(other: []const u8): bool {
        return _.name.eqlBytes(other);
    }
}
