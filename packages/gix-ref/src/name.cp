// Reference categories, partial names, and Git check-ref-format validation helpers.
// 1:1 port of `gix-ref/src/name.rs`, `Category` from `gix-ref/src/lib.rs`, and Git ref validation rules.

const std = @import("std");
import { Ordering, compareBytes } from "gix-hash";
import { ByteBuf, appendSlice } from "./buf.cp";

/// Error kind for Git reference name validation (`gix_validate::reference::name::Error`).
pub enum ReferenceNameErrorKind {
    None,
    InvalidByte,
    StartsWithSlash,
    RepeatedSlash,
    RepeatedDot,
    LockFileSuffix,
    ReflogPortion,
    Asterisk,
    StartsWithDot,
    EndsWithDot,
    EndsWithSlash,
    Empty,
    SomeLowercase,
    Reserved,
}

/// Validation error for reference names (`gix_ref::name::Error`).
pub struct NameError {
    pub kind: ReferenceNameErrorKind = ReferenceNameErrorKind.None;
    pub invalid_byte: u8 = 0;
    pub reserved_name: []const u8 = "";

    pub static fn ok(): NameError {
        return NameError {};
    }

    pub static fn make(kind: ReferenceNameErrorKind): NameError {
        return NameError { kind: kind };
    }

    pub static fn invalidByte(b: u8): NameError {
        return NameError { kind: ReferenceNameErrorKind.InvalidByte, invalid_byte: b };
    }

    pub static fn reserved(name: []const u8): NameError {
        return NameError { kind: ReferenceNameErrorKind.Reserved, reserved_name: name };
    }

    pub fn isOk(): bool { return _.kind == ReferenceNameErrorKind.None; }
    pub fn isErr(): bool { return _.kind != ReferenceNameErrorKind.None; }

    pub fn displayMessage(): []const u8 {
        return switch (_.kind) {
            ReferenceNameErrorKind.None => "ok",
            ReferenceNameErrorKind.InvalidByte => "Reference name contains invalid byte",
            ReferenceNameErrorKind.StartsWithSlash => "Reference name cannot start with a slash",
            ReferenceNameErrorKind.RepeatedSlash => "Reference name cannot contain repeated slashes",
            ReferenceNameErrorKind.RepeatedDot => "Reference name cannot contain repeated dots",
            ReferenceNameErrorKind.LockFileSuffix => "Reference name cannot end with '.lock'",
            ReferenceNameErrorKind.ReflogPortion => "Reference name cannot contain '@{'",
            ReferenceNameErrorKind.Asterisk => "Reference name cannot contain '*'",
            ReferenceNameErrorKind.StartsWithDot => "Reference name cannot start with a dot",
            ReferenceNameErrorKind.EndsWithDot => "Reference name cannot end with a dot",
            ReferenceNameErrorKind.EndsWithSlash => "Reference name cannot end with a slash",
            ReferenceNameErrorKind.Empty => "Reference name cannot be empty",
            ReferenceNameErrorKind.SomeLowercase => "Standalone references must be all uppercased, like 'HEAD'",
            ReferenceNameErrorKind.Reserved => "Reference name is reserved and cannot be used",
        };
    }
}

/// Result of validating a reference name slice.
pub struct ValidateNameResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: NameError = NameError {};

    pub static fn success(v: []const u8): ValidateNameResult {
        return ValidateNameResult { ok: true, value: v, err: NameError.ok() };
    }

    pub static fn failure(e: NameError): ValidateNameResult {
        return ValidateNameResult { ok: false, value: "", err: e };
    }
}

/// Returns `true` if `name` consists solely of ASCII uppercase letters and underscores
/// (e.g. `HEAD`, `FETCH_HEAD`, `ORIG_HEAD`).
pub fn isPseudoRef(name: []const u8): bool {
    if (name.len == 0) return false;
    for (b of name) {
        if (!((b >= 'A' && b <= 'Z') || b == '_')) {
            return false;
        }
    }
    return true;
}

/// Core Git `check-ref-format` validator shared by partial and complete reference names.
fn validateRefNameInner(path: []const u8, require_complete: bool): ValidateNameResult {
    if (path.len == 0) {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.Empty));
    }
    if (path[0] == '/') {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.StartsWithSlash));
    }
    if (path[path.len - 1] == '/') {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.EndsWithSlash));
    }
    if (path[0] == '.') {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.StartsWithDot));
    }
    if (path[path.len - 1] == '.') {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.EndsWithDot));
    }
    if (std.mem.eql(u8, path, "@")) {
        return ValidateNameResult.failure(NameError.reserved(path));
    }

    let has_slash = false;
    let prev: u8 = 0;
    let comp_start: usize = 0;
    let i: usize = 0;
    while (i < path.len) {
        const b = path[i];
        if (b <= 0x20 || b == 0x7f || b == '~' || b == '^' || b == ':' || b == '?' || b == '[' || b == '\\') {
            return ValidateNameResult.failure(NameError.invalidByte(b));
        }
        if (b == '*') {
            return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.Asterisk));
        }
        if (b == '/' && prev == '/') {
            return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.RepeatedSlash));
        }
        if (b == '.' && prev == '.') {
            return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.RepeatedDot));
        }
        if (b == '{' && prev == '@') {
            return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.ReflogPortion));
        }
        if (b == '/') {
            has_slash = true;
            const comp = path[comp_start..i];
            if (comp.len > 0 && comp[0] == '.') {
                return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.StartsWithDot));
            }
            if (comp.len > 0 && comp[comp.len - 1] == '.') {
                return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.EndsWithDot));
            }
            if (std.mem.endsWith(u8, comp, ".lock")) {
                return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.LockFileSuffix));
            }
            comp_start = i + 1;
        }
        prev = b;
        i += 1;
    }

    const last_comp = path[comp_start..path.len];
    if (last_comp.len > 0 && last_comp[0] == '.') {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.StartsWithDot));
    }
    if (std.mem.endsWith(u8, last_comp, ".lock")) {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.LockFileSuffix));
    }

    if (require_complete && !has_slash && !isPseudoRef(path)) {
        return ValidateNameResult.failure(NameError.make(ReferenceNameErrorKind.SomeLowercase));
    }
    return ValidateNameResult.success(path);
}

/// Validate a complete Git reference name (e.g. `refs/heads/main`, `HEAD`).
pub fn validateReferenceName(path: []const u8): ValidateNameResult {
    return validateRefNameInner(path, true);
}

/// Validate a partial Git reference name (e.g. `main`, `origin/main`, `refs/heads/main`).
pub fn validateReferenceNamePartial(path: []const u8): ValidateNameResult {
    return validateRefNameInner(path, false);
}

/// Return `true` if `comp` is a reserved Windows device name (CON, PRN, AUX, NUL, COM1..9, LPT1..9).
pub fn isWindowsDeviceComponent(comp: []const u8): bool {
    const base_end = std.mem.indexOfScalar(u8, comp, '.') ?? comp.len;
    const base = comp[0..base_end];
    if (base.len < 3 || base.len > 4) return false;
    let upper: [4]u8 = @splat(0);
    let i: usize = 0;
    while (i < base.len) {
        const c = base[i];
        upper[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
        i += 1;
    }
    const u = upper[0..base.len];
    if (base.len == 3) {
        return std.mem.eql(u8, u, "CON")
            || std.mem.eql(u8, u, "PRN")
            || std.mem.eql(u8, u, "AUX")
            || std.mem.eql(u8, u, "NUL");
    }
    const d = u[3];
    if (d < '1' || d > '9') return false;
    return std.mem.eql(u8, u[0..3], "COM") || std.mem.eql(u8, u[0..3], "LPT");
}

/// Discriminant for `Category`.
pub enum CategoryKind {
    Tag,
    LocalBranch,
    RemoteBranch,
    Note,
    PseudoRef,
    MainPseudoRef,
    MainRef,
    LinkedPseudoRef,
    LinkedRef,
    Bisect,
    Rewritten,
    WorktreePrivate,
}

/// The various known categories of Git references (`gix_ref::Category`).
pub struct Category {
    pub kind: CategoryKind = CategoryKind.LocalBranch;
    pub worktree_name: []const u8 = "";

    pub static fn tag(): Category { return Category { kind: CategoryKind.Tag }; }
    pub static fn localBranch(): Category { return Category { kind: CategoryKind.LocalBranch }; }
    pub static fn remoteBranch(): Category { return Category { kind: CategoryKind.RemoteBranch }; }
    pub static fn note(): Category { return Category { kind: CategoryKind.Note }; }
    pub static fn pseudoRef(): Category { return Category { kind: CategoryKind.PseudoRef }; }
    pub static fn mainPseudoRef(): Category { return Category { kind: CategoryKind.MainPseudoRef }; }
    pub static fn mainRef(): Category { return Category { kind: CategoryKind.MainRef }; }
    pub static fn linkedPseudoRef(name: []const u8): Category {
        return Category { kind: CategoryKind.LinkedPseudoRef, worktree_name: name };
    }
    pub static fn linkedRef(name: []const u8): Category {
        return Category { kind: CategoryKind.LinkedRef, worktree_name: name };
    }
    pub static fn bisect(): Category { return Category { kind: CategoryKind.Bisect }; }
    pub static fn rewritten(): Category { return Category { kind: CategoryKind.Rewritten }; }
    pub static fn worktreePrivate(): Category { return Category { kind: CategoryKind.WorktreePrivate }; }

    /// Return the prefix that would contain all references of our kind.
    pub fn prefix(): []const u8 {
        return switch (_.kind) {
            CategoryKind.Tag => "refs/tags/",
            CategoryKind.LocalBranch => "refs/heads/",
            CategoryKind.RemoteBranch => "refs/remotes/",
            CategoryKind.Note => "refs/notes/",
            CategoryKind.MainPseudoRef => "main-worktree/",
            CategoryKind.MainRef => "main-worktree/refs/",
            CategoryKind.PseudoRef => "",
            CategoryKind.LinkedPseudoRef => "worktrees/",
            CategoryKind.LinkedRef => "worktrees/",
            CategoryKind.Bisect => "refs/bisect/",
            CategoryKind.Rewritten => "refs/rewritten/",
            CategoryKind.WorktreePrivate => "refs/worktree/",
        };
    }

    /// Returns `true` if the category is private to its worktree and never shared.
    pub fn isWorktreePrivate(): bool {
        return switch (_.kind) {
            CategoryKind.MainPseudoRef,
            CategoryKind.PseudoRef,
            CategoryKind.LinkedPseudoRef,
            CategoryKind.WorktreePrivate,
            CategoryKind.Rewritten,
            CategoryKind.Bisect => true,
            else => false,
        };
    }

    /// Returns `true` if this category represents remote-tracking branches.
    pub fn isRemoteTrackingBranch(): bool {
        return _.kind == CategoryKind.RemoteBranch;
    }

    /// Returns `true` if this category is a pseudo-ref (local, main, or linked).
    pub fn isPseudoRef(): bool {
        return switch (_.kind) {
            CategoryKind.PseudoRef,
            CategoryKind.MainPseudoRef,
            CategoryKind.LinkedPseudoRef => true,
            else => false,
        };
    }

    /// Returns the worktree name if this is a linked worktree category.
    pub fn linkedWorktreeName(): ([]const u8)? {
        return switch (_.kind) {
            CategoryKind.LinkedPseudoRef, CategoryKind.LinkedRef => _.worktree_name,
            else => null,
        };
    }

    /// Equality comparison against another `Category`.
    pub fn eql(other: Category): bool {
        if (_.kind != other.kind) return false;
        return std.mem.eql(u8, _.worktree_name, other.worktree_name);
    }
}

/// Result of parsing or validating a `PartialNameRef`.
pub struct PartialNameRefResult {
    pub ok: bool = false;
    pub value: PartialNameRef = PartialNameRef {};
    pub err: NameError = NameError {};

    pub static fn success(v: PartialNameRef): PartialNameRefResult {
        return PartialNameRefResult { ok: true, value: v, err: NameError.ok() };
    }

    pub static fn failure(e: NameError): PartialNameRefResult {
        return PartialNameRefResult { ok: false, value: PartialNameRef {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

/// Result of parsing or validating an owned `PartialName`.
pub struct PartialNameResult {
    pub ok: bool = false;
    pub value: PartialName = PartialName {};
    pub err: NameError = NameError {};

    pub static fn success(v: PartialName): PartialNameResult {
        return PartialNameResult { ok: true, value: v, err: NameError.ok() };
    }

    pub static fn failure(e: NameError): PartialNameResult {
        return PartialNameResult { ok: false, value: PartialName {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }

    pub fn deinit(*_) {
        if (_.ok) {
            _.value.deinit();
        }
    }
}

/// A validated and potentially partial reference name (borrowed slice).
pub struct PartialNameRef {
    pub raw: []const u8 = "";

    pub static fn newUnchecked(v: []const u8): PartialNameRef {
        return PartialNameRef { raw: v };
    }

    pub static fn tryFrom(v: []const u8): PartialNameRefResult {
        const res = validateReferenceNamePartial(v);
        if (!res.ok) {
            return PartialNameRefResult.failure(res.err);
        }
        return PartialNameRefResult.success(PartialNameRef { raw: res.value });
    }

    pub fn asBstr(): []const u8 { return _.raw; }
    pub fn toPartialPath(): []const u8 { return _.raw; }

    pub fn toOwned(): PartialName {
        return PartialName.fromUnchecked(_.raw);
    }

    pub fn looksLikeFullName(consider_pseudo_ref: bool): bool {
        const name = _.raw;
        if (std.mem.startsWith(u8, name, "refs/")) return true;
        if (std.mem.startsWith(u8, name, "main-worktree/")) return true;
        if (std.mem.startsWith(u8, name, "worktrees/")) return true;
        if (consider_pseudo_ref && isPseudoRef(name)) return true;
        return false;
    }

    pub fn constructFullNameBytes(inbetween: []const u8, buf: *ByteBuf, consider_pseudo_ref: bool): []const u8 {
        buf.clear();
        if (!_.looksLikeFullName(consider_pseudo_ref)) {
            appendSlice(buf, "refs/");
        }
        if (inbetween.len > 0) {
            appendSlice(buf, inbetween);
            buf.push('/');
        }
        appendSlice(buf, _.raw);
        return buf.asSlice();
    }

    pub fn eql(other: PartialNameRef): bool { return std.mem.eql(u8, _.raw, other.raw); }
    pub fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.raw, other); }
    pub fn cmp(other: PartialNameRef): Ordering { return compareBytes(_.raw, other.raw); }
}

/// A validated and potentially partial reference name (owned `ByteBuf`).
pub struct PartialName {
    pub inner: ByteBuf = ByteBuf.new(),

    pub static fn fromUnchecked(v: []const u8): PartialName {
        return PartialName { inner: ByteBuf.fromSlice(v) };
    }

    pub static fn tryFrom(v: []const u8): PartialNameResult {
        const res = validateReferenceNamePartial(v);
        if (!res.ok) {
            return PartialNameResult.failure(res.err);
        }
        return PartialNameResult.success(PartialName.fromUnchecked(res.value));
    }

    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn clone(): PartialName { return PartialName.fromUnchecked(_.inner.asSlice()); }
    pub fn asRef(): PartialNameRef { return PartialNameRef { raw: _.inner.asSlice() }; }
    pub fn asBstr(): []const u8 { return _.inner.asSlice(); }

    pub fn join(component: []const u8): PartialNameResult {
        let buf = ByteBuf.fromSlice(_.inner.asSlice());
        buf.push('/');
        buf.pushSlice(component);
        const res = validateReferenceNamePartial(buf.asSlice());
        if (!res.ok) {
            buf.deinit();
            return PartialNameResult.failure(res.err);
        }
        return PartialNameResult.success(PartialName { inner: buf });
    }

    pub fn joinInPlace(*_, component: []const u8): NameError? {
        const prev_len = _.inner.len;
        _.inner.push('/');
        _.inner.pushSlice(component);
        const res = validateReferenceNamePartial(_.inner.asSlice());
        if (!res.ok) {
            _.inner.len = prev_len;
            return res.err;
        }
        return null;
    }

    pub fn eql(other: PartialName): bool { return std.mem.eql(u8, _.inner.asSlice(), other.inner.asSlice()); }
    pub fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.inner.asSlice(), other); }
    pub fn cmp(other: PartialName): Ordering { return compareBytes(_.inner.asSlice(), other.inner.asSlice()); }
}
