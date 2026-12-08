// Fully qualified Git reference names (`FullNameRef` and `FullName`).
// 1:1 port of `gix-ref/src/fullname.rs`.

const std = @import("std");
import { Ordering, compareBytes } from "gix-hash";
import { ByteBuf, appendSlice } from "./buf.cp";
import {
    NameError,
    CategoryKind,
    Category,
    PartialNameRef,
    isPseudoRef,
    validateReferenceName,
} from "./name.cp";

/// Pair of `Category` and shortened reference name slice.
pub struct CategoryAndShortName {
    pub category: Category = Category {};
    pub short_name: []const u8 = "";
}

/// Result of validating a `FullNameRef`.
pub struct FullNameRefResult {
    pub ok: bool = false;
    pub value: FullNameRef = FullNameRef {};
    pub err: NameError = NameError {};

    pub static fn success(v: FullNameRef): FullNameRefResult {
        return FullNameRefResult { ok: true, value: v, err: NameError.ok() };
    }

    pub static fn failure(e: NameError): FullNameRefResult {
        return FullNameRefResult { ok: false, value: FullNameRef {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

/// Result of validating an owned `FullName`.
pub struct FullNameResult {
    pub ok: bool = false;
    pub value: FullName = FullName {};
    pub err: NameError = NameError {};

    pub static fn success(v: FullName): FullNameResult {
        return FullNameResult { ok: true, value: v, err: NameError.ok() };
    }

    pub static fn failure(e: NameError): FullNameResult {
        return FullNameResult { ok: false, value: FullName {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

fn stripPrefixBytes(input: []const u8, prefix: []const u8): ([]const u8)? {
    if (std.mem.startsWith(u8, input, prefix)) {
        return input[prefix.len..input.len];
    }
    return null;
}

/// A validated complete and fully qualified reference name (borrowed slice).
pub struct FullNameRef {
    pub raw: []const u8 = "";

    pub static fn newUnchecked(v: []const u8): FullNameRef {
        return FullNameRef { raw: v };
    }

    pub static fn tryFrom(v: []const u8): FullNameRefResult {
        const res = validateReferenceName(v);
        if (!res.ok) {
            return FullNameRefResult.failure(res.err);
        }
        return FullNameRefResult.success(FullNameRef { raw: res.value });
    }

    pub fn asPartialName(): PartialNameRef { return PartialNameRef.newUnchecked(_.raw); }
    pub fn toPath(): []const u8 { return _.raw; }
    pub fn asBstr(): []const u8 { return _.raw; }
    pub fn toOwned(): FullName { return FullName.fromUnchecked(_.raw); }

    pub fn toOwnedWithBuffer(buf: *ByteBuf): FullName {
        buf.clear();
        appendSlice(buf, _.raw);
        const owned = FullName { inner: buf.* };
        buf.* = ByteBuf.new();
        return owned;
    }

    pub fn shorten(): []const u8 {
        if (cs := _.categoryAndShortName()) {
            return cs.short_name;
        }
        return _.raw;
    }

    pub fn category(): Category? {
        if (cs := _.categoryAndShortName()) {
            return cs.category;
        }
        return null;
    }

    pub fn categoryAndShortName(): CategoryAndShortName? {
        const name = _.raw;

        if (shortened := stripPrefixBytes(name, "refs/tags/")) {
            return CategoryAndShortName { category: Category.tag(), short_name: shortened };
        }
        if (shortened := stripPrefixBytes(name, "refs/heads/")) {
            return CategoryAndShortName { category: Category.localBranch(), short_name: shortened };
        }
        if (shortened := stripPrefixBytes(name, "refs/remotes/")) {
            return CategoryAndShortName { category: Category.remoteBranch(), short_name: shortened };
        }

        if (std.mem.startsWith(u8, name, "refs/notes/")) {
            return CategoryAndShortName { category: Category.note(), short_name: name[5..name.len] };
        }
        if (std.mem.startsWith(u8, name, "refs/bisect/")) {
            return CategoryAndShortName { category: Category.bisect(), short_name: name[5..name.len] };
        }
        if (std.mem.startsWith(u8, name, "refs/worktree/")) {
            return CategoryAndShortName { category: Category.worktreePrivate(), short_name: name[5..name.len] };
        }
        if (std.mem.startsWith(u8, name, "refs/rewritten/")) {
            return CategoryAndShortName { category: Category.rewritten(), short_name: name[5..name.len] };
        }

        if (isPseudoRef(name)) {
            return CategoryAndShortName { category: Category.pseudoRef(), short_name: name };
        }

        if (shortened := stripPrefixBytes(name, "main-worktree/")) {
            if (std.mem.startsWith(u8, shortened, "refs/")) {
                return CategoryAndShortName { category: Category.mainRef(), short_name: shortened };
            }
            if (isPseudoRef(shortened)) {
                return CategoryAndShortName { category: Category.mainPseudoRef(), short_name: shortened };
            }
            return null;
        }

        if (shortened_with_wt := stripPrefixBytes(name, "worktrees/")) {
            const pos = std.mem.indexOfScalar(u8, shortened_with_wt, '/') ?? return null;
            const wt_name = shortened_with_wt[0..pos];
            const shortened = shortened_with_wt[pos + 1..shortened_with_wt.len];
            if (std.mem.startsWith(u8, shortened, "refs/")) {
                return CategoryAndShortName {
                    category: Category.linkedRef(wt_name),
                    short_name: shortened,
                };
            }
            if (isPseudoRef(shortened)) {
                return CategoryAndShortName {
                    category: Category.linkedPseudoRef(wt_name),
                    short_name: shortened,
                };
            }
            return null;
        }

        return null;
    }

    pub fn fileName(): []const u8 {
        if (pos := std.mem.lastIndexOfScalar(u8, _.raw, '/')) {
            return _.raw[pos + 1.._.raw.len];
        }
        return _.raw;
    }

    pub fn eql(other: FullNameRef): bool { return std.mem.eql(u8, _.raw, other.raw); }
    pub fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.raw, other); }
    pub fn cmp(other: FullNameRef): Ordering { return compareBytes(_.raw, other.raw); }
}

/// Convert a `Category` and `short_name` into a valid `FullName`.
pub fn categoryToFullName(cat: Category, short_name: []const u8): FullNameResult {
    let out = ByteBuf.fromSlice(cat.prefix());

    let partial_name = short_name;
    switch (cat.kind) {
        CategoryKind.Note => {
            if (s := stripPrefixBytes(short_name, "notes/")) { partial_name = s; }
        },
        CategoryKind.MainRef => {
            if (s := stripPrefixBytes(short_name, "refs/")) { partial_name = s; }
        },
        CategoryKind.LinkedPseudoRef, CategoryKind.LinkedRef => {
            out.pushSlice(cat.worktree_name);
            out.push('/');
        },
        CategoryKind.Bisect => {
            if (s := stripPrefixBytes(short_name, "bisect/")) { partial_name = s; }
        },
        CategoryKind.Rewritten => {
            if (s := stripPrefixBytes(short_name, "rewritten/")) { partial_name = s; }
        },
        CategoryKind.WorktreePrivate => {
            if (s := stripPrefixBytes(short_name, "worktree/")) { partial_name = s; }
        },
        else => {},
    }

    if (out.len == 0 || !std.mem.startsWith(u8, partial_name, out.asSlice())) {
        out.pushSlice(partial_name);
        const res = validateReferenceName(out.asSlice());
        if (!res.ok) {
            out.deinit();
            return FullNameResult.failure(res.err);
        }
        return FullNameResult.success(FullName { inner: out });
    } else {
        out.deinit();
        return FullName.tryFrom(partial_name);
    }
}

/// A validated complete and fully qualified reference name (owned `ByteBuf`).
pub struct FullName {
    pub inner: ByteBuf = ByteBuf.new(),

    pub static fn fromUnchecked(v: []const u8): FullName {
        return FullName { inner: ByteBuf.fromSlice(v) };
    }

    pub static fn tryFrom(v: []const u8): FullNameResult {
        const res = validateReferenceName(v);
        if (!res.ok) {
            return FullNameResult.failure(res.err);
        }
        return FullNameResult.success(FullName.fromUnchecked(res.value));
    }

    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn clone(): FullName { return FullName.fromUnchecked(_.inner.asSlice()); }
    pub fn asRef(): FullNameRef { return FullNameRef { raw: _.inner.asSlice() }; }
    pub fn asPartialName(): PartialNameRef { return PartialNameRef.newUnchecked(_.inner.asSlice()); }
    pub fn toPath(): []const u8 { return _.inner.asSlice(); }
    pub fn asBstr(): []const u8 { return _.inner.asSlice(); }

    pub fn intoInner(*_): ByteBuf {
        const v = _.inner;
        _.inner = ByteBuf.new();
        return v;
    }

    pub fn prefixNamespaceBytes(*_, ns_prefix: []const u8) {
        if (std.mem.startsWith(u8, _.inner.asSlice(), ns_prefix)) return;
        let next = ByteBuf.fromSlice(ns_prefix);
        next.pushSlice(_.inner.asSlice());
        _.inner.deinit();
        _.inner = next;
    }

    pub fn stripNamespaceBytes(*_, ns_prefix: []const u8) {
        if (!std.mem.startsWith(u8, _.inner.asSlice(), ns_prefix)) return;
        const remaining = _.inner.len - ns_prefix.len;
        let ms = _.inner.asMutSlice();
        let i: usize = 0;
        while (i < remaining) {
            ms[i] = ms[i + ns_prefix.len];
            i += 1;
        }
        _.inner.len = remaining;
    }

    pub fn shorten(): []const u8 { return _.asRef().shorten(); }
    pub fn category(): Category? { return _.asRef().category(); }
    pub fn categoryAndShortName(): CategoryAndShortName? { return _.asRef().categoryAndShortName(); }
    pub fn fileName(): []const u8 { return _.asRef().fileName(); }
    pub fn eql(other: FullName): bool { return std.mem.eql(u8, _.inner.asSlice(), other.inner.asSlice()); }
    pub fn eqlRef(other: FullNameRef): bool { return std.mem.eql(u8, _.inner.asSlice(), other.raw); }
    pub fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.inner.asSlice(), other); }
    pub fn cmp(other: FullName): Ordering { return compareBytes(_.inner.asSlice(), other.inner.asSlice()); }
}
