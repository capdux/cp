// Figment Magic types: `RelativePathBuf`, `Tagged<T>`, `Either<A, B>`,
// `SelectedProfile`, and `SourceLocation`.
// Mirrors `figment::value::magic`.

const std = @import("std");
import { Profile } from "../profile.cp";
import { Metadata, Source, SourceLocation } from "../metadata.cp";
import { Tag } from "./tag.cp";
import { Value } from "./value.cp";

/// Re-export `SourceLocation` for `value/magic.cp` consumers.
pub type MagicSourceLocation = SourceLocation;

/// Returns the parent directory slice of a POSIX/Windows path, or `null` if none.
fn pathParent(p: []const u8): ([]const u8)? {
    if (p.len == 0) return null;
    let end = p.len;
    while (end > 1 && (p[end - 1] == '/' || p[end - 1] == '\\')) {
        end -= 1;
    }
    let i = end;
    while (i > 0) {
        i -= 1;
        if (p[i] == '/' || p[i] == '\\') {
            if (i == 0) return p[0..1];
            return p[0..i];
        }
    }
    return null;
}

/// Returns `true` if `p` is an absolute path.
fn isPathAbsolute(p: []const u8): bool {
    if (p.len == 0) return false;
    if (p[0] == '/' || p[0] == '\\') return true;
    if (p.len >= 3 && p[1] == ':' && (p[2] == '/' || p[2] == '\\')) return true;
    return false;
}

/// Joins two path components with `/` if needed.
fn joinTwoPaths(alloc: std.mem.Allocator, base: []const u8, child: []const u8): ([]u8)! {
    if (base.len == 0) return unsafe { alloc.dupe(u8, child) };
    if (child.len == 0) return unsafe { alloc.dupe(u8, base) };
    if (isPathAbsolute(child)) return unsafe { alloc.dupe(u8, child) };

    const has_sep = base[base.len - 1] == '/' || base[base.len - 1] == '\\';
    if (has_sep) {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ base, child });
    }
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ base, child });
}

/// A `Magic` path value that resolves relative paths against the directory of the
/// configuration file from which the value was sourced.
///
/// Mirrors `figment::value::magic::RelativePathBuf`.
pub struct RelativePathBuf {
    /// The original path as written in the configuration source.
    orig: []const u8 = "",
    orig_owned: bool = false,
    /// The path to the configuration file from which this value came, if any.
    meta_path: ([]const u8)? = null,
    meta_owned: bool = false,
    /// Provenance tag of the value.
    tag_val: Tag = Tag.Default(),

    /// Constructs a `RelativePathBuf` from a borrowed path with no metadata path.
    static fn fromPath(path: []const u8): RelativePathBuf {
        return RelativePathBuf{
            orig: path,
            orig_owned: false,
            meta_path: null,
            meta_owned: false,
            tag_val: Tag.Default(),
        };
    }

    /// Constructs an owned `RelativePathBuf` duplicating `path`.
    static fn fromPathOwned(alloc: std.mem.Allocator, path: []const u8): RelativePathBuf! {
        const dup = unsafe { alloc.dupe(u8, path) }?;
        return RelativePathBuf{
            orig: dup,
            orig_owned: true,
            meta_path: null,
            meta_owned: false,
            tag_val: Tag.Default(),
        };
    }

    /// Constructs a `RelativePathBuf` resolved against an optional `Metadata` source file.
    static fn fromValueAndMetadata(
        alloc: std.mem.Allocator,
        path: []const u8,
        t: Tag,
        metadata: Metadata?,
    ): RelativePathBuf! {
        const dup_orig = unsafe { alloc.dupe(u8, path) }?;
        errdefer { unsafe { alloc.free(dup_orig); } }

        let mpath: ([]const u8)? = null;
        let m_owned: bool = false;
        if (md := metadata) {
            if (src := md.source) {
                if (fp := src.filePath()) {
                    mpath = unsafe { alloc.dupe(u8, fp) }?;
                    m_owned = true;
                }
            }
        }

        return RelativePathBuf{
            orig: dup_orig,
            orig_owned: true,
            meta_path: mpath,
            meta_owned: m_owned,
            tag_val: t,
        };
    }

    /// Returns the original path as declared in the configuration source.
    fn original(): []const u8 {
        return _.orig;
    }

    /// Returns the path to the configuration file this value came from, if any.
    fn metadataPath(): ([]const u8)? {
        return _.meta_path;
    }

    /// Returns the provenance `Tag` of this value.
    fn tag(): Tag {
        return _.tag_val;
    }

    /// Resolves `self.original()` relative to the parent directory of `self.metadataPath()`.
    ///
    /// - If `self.original()` is already absolute, returns a copy of `self.original()`.
    /// - If `self.metadataPath()` has a parent directory `dir`, returns `dir / self.original()`.
    /// - Otherwise returns a copy of `self.original()`.
    fn relative(alloc: std.mem.Allocator): ([]u8)! {
        if (isPathAbsolute(_.orig)) {
            return unsafe { alloc.dupe(u8, _.orig) };
        }
        if (mp := _.meta_path) {
            if (parent := pathParent(mp)) {
                return joinTwoPaths(alloc, parent, _.orig);
            }
        }
        return unsafe { alloc.dupe(u8, _.orig) };
    }

    /// Equality compares the original path and metadata path.
    fn eq(other: RelativePathBuf): bool {
        if (!std.mem.eql(u8, _.orig, other.orig)) return false;
        if (a := _.meta_path) {
            if (b := other.meta_path) {
                return std.mem.eql(u8, a, b);
            }
            return false;
        }
        return other.meta_path == null;
    }

    fn clone(alloc: std.mem.Allocator): RelativePathBuf! {
        const orig_c = unsafe { alloc.dupe(u8, _.orig) }?;
        errdefer { unsafe { alloc.free(orig_c); } }
        let mp_c: ([]const u8)? = null;
        if (mp := _.meta_path) {
            mp_c = unsafe { alloc.dupe(u8, mp) }?;
        }
        return RelativePathBuf{
            orig: orig_c,
            orig_owned: true,
            meta_path: mp_c,
            meta_owned: mp_c != null,
            tag_val: _.tag_val,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.orig_owned && _.orig.len > 0) {
            unsafe { alloc.free(_.orig); }
        }
        if (_.meta_owned) {
            if (mp := _.meta_path) {
                if (mp.len > 0) unsafe { alloc.free(mp); }
            }
        }
        _.orig = "";
        _.orig_owned = false;
        _.meta_path = null;
        _.meta_owned = false;
    }
}

/// A `Magic` value wrapper that preserves the provenance `Tag` of any extracted value `T`.
/// Mirrors `figment::value::magic::Tagged<T>`.
pub struct Tagged<T> {
    tag_val: Tag = Tag.Default(),
    inner: T = undefined,

    /// Constructs a `Tagged<T>` pairing `t` and `val`.
    static fn init(t: Tag, val: T): Tagged<T> {
        return Tagged<T>{ tag_val: t, inner: val };
    }

    /// Returns the provenance `Tag` of the inner value.
    fn tag(): Tag {
        return _.tag_val;
    }

    /// Returns the inner value `T`.
    fn intoInner(): T {
        return _.inner;
    }

    /// Returns a copy of the inner value `T`.
    fn value(): T {
        return _.inner;
    }

    /// Returns the `Profile` encoded in the tag if it is `Default` or `Global`.
    fn profile(): Profile? {
        return _.tag_val.profile();
    }
}

/// Discriminant for `Either<A, B>`.
pub enum EitherKind {
    Left,
    Right,
}

/// A value that deserializes as either `A` (`Left`) or `B` (`Right`), trying `Left` first.
/// Mirrors `figment::value::magic::Either<A, B>`.
pub struct Either<A, B> {
    kind: EitherKind = .Left,
    left_val: A = undefined,
    right_val: B = undefined,

    static fn left(v: A): Either<A, B> {
        return Either<A, B>{ kind: .Left, left_val: v, right_val: undefined };
    }

    static fn right(v: B): Either<A, B> {
        return Either<A, B>{ kind: .Right, left_val: undefined, right_val: v };
    }

    fn isLeft(): bool {
        return _.kind == .Left;
    }

    fn isRight(): bool {
        return _.kind == .Right;
    }

    fn asLeft(): A? {
        if (_.kind == .Left) return _.left_val;
        return null;
    }

    fn asRight(): B? {
        if (_.kind == .Right) return _.right_val;
        return null;
    }

    fn unwrapLeft(): A {
        if (_.kind != .Left) @panic("Either.unwrapLeft called on Right");
        return _.left_val;
    }

    fn unwrapRight(): B {
        if (_.kind != .Right) @panic("Either.unwrapRight called on Left");
        return _.right_val;
    }
}

/// A `Magic` value representing the currently selected `Profile` of the extracting `Figment`.
pub struct SelectedProfile {
    profile: Profile = Profile.Default(),

    static fn init(profile: Profile): SelectedProfile {
        return SelectedProfile{ profile: profile };
    }

    fn asStr(): []const u8 {
        return _.profile.asStr();
    }

    fn isDefault(): bool {
        return _.profile.isDefault();
    }

    fn isGlobal(): bool {
        return _.profile.isGlobal();
    }

    fn isCustom(): bool {
        return _.profile.isCustom();
    }

    fn eq(other: SelectedProfile): bool {
        return _.profile.eq(other.profile);
    }

    fn eqStr(name: []const u8): bool {
        return _.profile.eqStr(name);
    }

    fn clone(alloc: std.mem.Allocator): SelectedProfile! {
        return SelectedProfile{ profile: _.profile.clone(alloc)? };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.profile.deinit(alloc);
    }
}
