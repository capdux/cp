// Cross-type equality and ordering comparisons for reference names, namespaces, and references.
// 1:1 port of `gix-ref/src/compare.rs`.

const std = @import("std");
import { Ordering, compareBytes } from "gix-hash";
import { PartialName, PartialNameRef } from "./name.cp";
import { FullName, FullNameRef } from "./fullname.cp";
import { Namespace } from "./namespace.cp";
import { Reference, LooseReference } from "./raw.cp";

/// Compare two raw reference name byte slices lexicographically.
pub fn compareRefNameBytes(a: []const u8, b: []const u8): Ordering {
    return compareBytes(a, b);
}

/// Compare two `FullNameRef` values lexicographically.
pub fn compareFullNameRefs(a: FullNameRef, b: FullNameRef): Ordering {
    return compareBytes(a.asBstr(), b.asBstr());
}

/// Compare two `FullName` values lexicographically.
pub fn compareFullNames(a: FullName, b: FullName): Ordering {
    return compareBytes(a.asBstr(), b.asBstr());
}

/// Compare two `PartialNameRef` values lexicographically.
pub fn comparePartialNameRefs(a: PartialNameRef, b: PartialNameRef): Ordering {
    return compareBytes(a.asBstr(), b.asBstr());
}

/// Compare a `FullName` against a `FullNameRef` for equality.
pub fn fullNameEqlRef(owned: FullName, borrowed: FullNameRef): bool {
    return std.mem.eql(u8, owned.asBstr(), borrowed.asBstr());
}

/// Compare a `FullName` against raw bytes for equality.
pub fn fullNameEqlBytes(owned: FullName, bytes: []const u8): bool {
    return std.mem.eql(u8, owned.asBstr(), bytes);
}

/// Compare a `FullNameRef` against raw bytes for equality.
pub fn fullNameRefEqlBytes(borrowed: FullNameRef, bytes: []const u8): bool {
    return std.mem.eql(u8, borrowed.asBstr(), bytes);
}

/// Compare a `PartialName` against a `PartialNameRef` for equality.
pub fn partialNameEqlRef(owned: PartialName, borrowed: PartialNameRef): bool {
    return std.mem.eql(u8, owned.asBstr(), borrowed.asBstr());
}

/// Compare a `PartialName` against raw bytes for equality.
pub fn partialNameEqlBytes(owned: PartialName, bytes: []const u8): bool {
    return std.mem.eql(u8, owned.asBstr(), bytes);
}

/// Compare a `PartialNameRef` against raw bytes for equality.
pub fn partialNameRefEqlBytes(borrowed: PartialNameRef, bytes: []const u8): bool {
    return std.mem.eql(u8, borrowed.asBstr(), bytes);
}

/// Compare a `Namespace` against raw bytes for equality.
pub fn namespaceEqlBytes(ns: Namespace, bytes: []const u8): bool {
    return std.mem.eql(u8, ns.asBstr(), bytes);
}

/// Compare a `Reference`'s name against raw bytes (one-way comparison per `compare.rs`).
pub fn referenceHasName(r: Reference, bytes: []const u8): bool {
    return std.mem.eql(u8, r.name.asBstr(), bytes);
}

/// Compare a `Reference`'s name against a `FullNameRef`.
pub fn referenceHasFullName(r: Reference, name: FullNameRef): bool {
    return std.mem.eql(u8, r.name.asBstr(), name.asBstr());
}

/// Compare a `LooseReference`'s name against raw bytes.
pub fn looseReferenceHasName(r: LooseReference, bytes: []const u8): bool {
    return std.mem.eql(u8, r.name.asBstr(), bytes);
}

/// Compare a `LooseReference`'s name against a `FullNameRef`.
pub fn looseReferenceHasFullName(r: LooseReference, name: FullNameRef): bool {
    return std.mem.eql(u8, r.name.asBstr(), name.asBstr());
}

/// Return `true` if two reference names are equal ignoring ASCII case (for case-insensitive filesystems).
pub fn refNamesEqlIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca != cb) return false;
    }
    return true;
}
