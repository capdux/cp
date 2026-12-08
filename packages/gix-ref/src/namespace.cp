// Git reference namespaces (`Namespace` and `expand`).
// 1:1 port of `gix-ref/src/namespace.rs`.

const std = @import("std");
import { Ordering, compareBytes } from "gix-hash";
import { ByteBuf, appendSlice } from "./buf.cp";
import { NameError, PartialNameRef } from "./name.cp";
import { FullNameRef, FullName } from "./fullname.cp";

/// Result of expanding a namespace string.
pub struct NamespaceResult {
    pub ok: bool = false;
    pub value: Namespace = Namespace {};
    pub err: NameError = NameError {};

    pub static fn success(v: Namespace): NamespaceResult {
        return NamespaceResult { ok: true, value: v, err: NameError.ok() };
    }

    pub static fn failure(e: NameError): NamespaceResult {
        return NamespaceResult { ok: false, value: Namespace {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

/// A validated prefix for references to act as a Git namespace (`gix_ref::Namespace`).
pub struct Namespace {
    pub inner: ByteBuf = ByteBuf.new(),

    pub static fn fromUnchecked(v: []const u8): Namespace {
        return Namespace { inner: ByteBuf.fromSlice(v) };
    }

    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn clone(): Namespace { return Namespace.fromUnchecked(_.inner.asSlice()); }

    pub fn intoBstring(*_): ByteBuf {
        const v = _.inner;
        _.inner = ByteBuf.new();
        return v;
    }

    pub fn asBstr(): []const u8 { return _.inner.asSlice(); }
    pub fn toPath(): []const u8 { return _.inner.asSlice(); }

    pub fn intoNamespacedPrefix(prefix: []const u8): ByteBuf {
        let out = ByteBuf.fromSlice(_.inner.asSlice());
        for (b of prefix) {
            out.push(if (b == '\\') '/' else b);
        }
        return out;
    }

    pub fn intoNamespacedName(name: FullNameRef): FullName {
        let out = ByteBuf.fromSlice(_.inner.asSlice());
        out.pushSlice(name.asBstr());
        return FullName { inner: out };
    }

    pub fn prefixFullName(name: *FullName) {
        name.prefixNamespaceBytes(_.inner.asSlice());
    }

    pub fn stripFullName(name: *FullName) {
        name.stripNamespaceBytes(_.inner.asSlice());
    }

    pub fn stripFromRef(name: FullNameRef): FullNameRef? {
        const raw = name.asBstr();
        const ns = _.inner.asSlice();
        if (std.mem.startsWith(u8, raw, ns)) {
            return FullNameRef.newUnchecked(raw[ns.len..raw.len]);
        }
        return null;
    }

    pub fn eql(other: Namespace): bool { return std.mem.eql(u8, _.inner.asSlice(), other.inner.asSlice()); }
    pub fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.inner.asSlice(), other); }
    pub fn cmp(other: Namespace): Ordering { return compareBytes(_.inner.asSlice(), other.inner.asSlice()); }
}

/// Expand `"foo"` -> `"refs/namespaces/foo/"`, `"foo/bar"` -> `"refs/namespaces/foo/refs/namespaces/bar/"`.
pub fn expand(namespace_input: []const u8): NamespaceResult {
    const partial = PartialNameRef.tryFrom(namespace_input);
    if (!partial.ok) {
        return NamespaceResult.failure(partial.err);
    }
    const raw = partial.value.asBstr();
    let out = ByteBuf.new();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= raw.len) {
        if (i == raw.len || raw[i] == '/') {
            appendSlice(&out, "refs/namespaces/");
            appendSlice(&out, raw[start..i]);
            out.push('/');
            start = i + 1;
        }
        i += 1;
    }
    return NamespaceResult.success(Namespace { inner: out });
}
