// Revision specification types (`SpecKind`, `Spec`) and error types for `gix-revision`.
// Ported from `gix-revision/src/spec/mod.rs`.

const std = @import("std");
import { ObjectId, hexEncode } from "../../gix-hash/src/index.cp";

pub enum RevisionErrorKind {
    None,
    Validation,
    NotFound,
    DelegateFailed,
    UnconsumedInput,
    UnclosedBrace,
    InvalidNumber,
    NegativeZero,
    UnknownPeelTarget,
    DuplicateSpecKind,
    OutOfMemory,
    GraphError,
}

pub struct RevisionError {
    pub kind: RevisionErrorKind = RevisionErrorKind.None,
    pub message: []const u8 = "",
    pub input: []const u8 = "",

    pub static fn ok(): RevisionError { return RevisionError {}; }
    pub static fn validation(msg: []const u8): RevisionError { return RevisionError { kind: RevisionErrorKind.Validation, message: msg }; }
    pub static fn validationWithInput(msg: []const u8, inp: []const u8): RevisionError { return RevisionError { kind: RevisionErrorKind.Validation, message: msg, input: inp }; }
    pub static fn withKind(k: RevisionErrorKind, msg: []const u8, inp: []const u8): RevisionError { return RevisionError { kind: k, message: msg, input: inp }; }
    pub static fn notFound(msg: []const u8): RevisionError { return RevisionError { kind: RevisionErrorKind.NotFound, message: msg }; }
    pub static fn outOfMemory(): RevisionError { return RevisionError { kind: RevisionErrorKind.OutOfMemory, message: "out of memory" }; }
    pub fn isOk(): bool { return _.kind == RevisionErrorKind.None; }
    pub fn isErr(): bool { return _.kind != RevisionErrorKind.None; }
}

/// How to interpret a revision specification, or `revspec`.
pub enum SpecKind {
    IncludeReachable,
    ExcludeReachable,
    RangeBetween,
    ReachableToMergeBase,
    IncludeReachableFromParents,
    ExcludeReachableFromParents,

    pub static fn default(): SpecKind { return SpecKind.IncludeReachable; }
    pub fn toName(): []const u8 {
        return switch (_) {
            .IncludeReachable => "IncludeReachable",
            .ExcludeReachable => "ExcludeReachable",
            .RangeBetween => "RangeBetween",
            .ReachableToMergeBase => "ReachableToMergeBase",
            .IncludeReachableFromParents => "IncludeReachableFromParents",
            .ExcludeReachableFromParents => "ExcludeReachableFromParents",
        };
    }
}

pub enum SpecTag { Include, Exclude, Range, Merge, IncludeOnlyParents, ExcludeParents }
pub struct SpecRange { pub from: ObjectId, pub to: ObjectId }
pub struct SpecMerge { pub theirs: ObjectId, pub ours: ObjectId }

/// Append lowercase hex of `oid` to `out`.
pub fn appendOidHex(alloc: std.mem.Allocator, out: *std.ArrayList(u8), oid: ObjectId): !void {
    let hex_buf: [64]u8 = undefined;
    const raw = oid.asSlice();
    const hex_len = raw.len * 2;
    hexEncode(raw, hex_buf[0..hex_len]);
    try out.appendSlice(alloc, hex_buf[0..hex_len]);
}

/// A revision specification without any bindings to a repository.
pub const Spec = union(SpecTag) {
    Include: ObjectId,
    Exclude: ObjectId,
    Range: SpecRange,
    Merge: SpecMerge,
    IncludeOnlyParents: ObjectId,
    ExcludeParents: ObjectId,

    pub fn kind(): SpecKind {
        return switch (_) {
            .Include => SpecKind.IncludeReachable,
            .Exclude => SpecKind.ExcludeReachable,
            .Range => SpecKind.RangeBetween,
            .Merge => SpecKind.ReachableToMergeBase,
            .IncludeOnlyParents => SpecKind.IncludeReachableFromParents,
            .ExcludeParents => SpecKind.ExcludeReachableFromParents,
        };
    }

    pub fn firstId(): ObjectId {
        return switch (_) {
            .Include => |oid| oid,
            .Exclude => |oid| oid,
            .Range => |r| r.from,
            .Merge => |m| m.theirs,
            .IncludeOnlyParents => |oid| oid,
            .ExcludeParents => |oid| oid,
        };
    }

    pub fn secondId(): ObjectId? {
        return switch (_) {
            .Range => |r| r.to,
            .Merge => |m| m.ours,
            else => null,
        };
    }

    pub fn eql(other: Spec): bool {
        if (_.kind() != other.kind()) return false;
        return switch (_) {
            .Include => |a| a.eql(other.Include),
            .Exclude => |a| a.eql(other.Exclude),
            .Range => |a| a.from.eql(other.Range.from) && a.to.eql(other.Range.to),
            .Merge => |a| a.theirs.eql(other.Merge.theirs) && a.ours.eql(other.Merge.ours),
            .IncludeOnlyParents => |a| a.eql(other.IncludeOnlyParents),
            .ExcludeParents => |a| a.eql(other.ExcludeParents),
        };
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        switch (_) {
            .Include => |oid| try appendOidHex(alloc, &out, oid),
            .Exclude => |oid| { try out.append(alloc, '^'); try appendOidHex(alloc, &out, oid); },
            .Range => |r| { try appendOidHex(alloc, &out, r.from); try out.appendSlice(alloc, ".."); try appendOidHex(alloc, &out, r.to); },
            .Merge => |m| { try appendOidHex(alloc, &out, m.theirs); try out.appendSlice(alloc, "..."); try appendOidHex(alloc, &out, m.ours); },
            .IncludeOnlyParents => |oid| { try appendOidHex(alloc, &out, oid); try out.appendSlice(alloc, "^@"); },
            .ExcludeParents => |oid| { try appendOidHex(alloc, &out, oid); try out.appendSlice(alloc, "^!"); },
        }
        return out.toOwnedSlice(alloc);
    }
};
