// packages/typed-path/src/unix.cp — UnixPath, UnixPathBuf, UnixComponent, UnixComponents, UnixAncestors
// Mirrors upstream `src/unix/` and `src/common/utf8/{path,pathbuf,iter}.rs` for Unix encoding.

import {
    UNIX_SEPARATOR,
    UNIX_SEPARATOR_STR,
    WINDOWS_SEPARATOR,
    PARENT_DIR_STR,
    CURRENT_DIR_STR,
    PATH_BUF_CAP,
    CheckedPathError,
    CheckedPathResult,
    bytesEq,
    isUnixSep,
    isValidUnixFilename,
    splitFileStemExt,
    extractFilePrefix,
    appendSlice,
    appendByte,
} from "./common.cp";

// ============================================================================
// 1. UnixComponent & UnixComponents
// ============================================================================

/// Discriminant for a single component of a Unix path.
pub enum UnixComponentKind {
    /// The root directory component (`/`).
    RootDir,
    /// A reference to the current directory (`.`).
    CurDir,
    /// A reference to the parent directory (`..`).
    ParentDir,
    /// A normal path segment (file or directory name).
    Normal,
}

/// A single component of a Unix path (`Utf8UnixComponent` parity).
pub struct UnixComponent {
    pub kind: UnixComponentKind = UnixComponentKind.Normal;
    pub text: string = "";

    pub static fn rootDir(): UnixComponent {
        return UnixComponent { kind: UnixComponentKind.RootDir, text: UNIX_SEPARATOR_STR };
    }

    pub static fn curDir(): UnixComponent {
        return UnixComponent { kind: UnixComponentKind.CurDir, text: CURRENT_DIR_STR };
    }

    pub static fn parentDir(): UnixComponent {
        return UnixComponent { kind: UnixComponentKind.ParentDir, text: PARENT_DIR_STR };
    }

    pub static fn normal(name: string): UnixComponent {
        return UnixComponent { kind: UnixComponentKind.Normal, text: name };
    }

    /// Returns the string representation of this component.
    pub fn asStr(): string {
        return _.text;
    }

    /// Returns `true` if this is the root directory component (`/`).
    pub fn isRoot(): bool {
        return _.kind == UnixComponentKind.RootDir;
    }

    /// Returns `true` if this is the current directory component (`.`).
    pub fn isCurrent(): bool {
        return _.kind == UnixComponentKind.CurDir;
    }

    /// Returns `true` if this is the parent directory component (`..`).
    pub fn isParent(): bool {
        return _.kind == UnixComponentKind.ParentDir;
    }

    /// Returns `true` if this is a normal filename/dirname component.
    pub fn isNormal(): bool {
        return _.kind == UnixComponentKind.Normal;
    }

    /// Returns `true` if this component is valid under Unix naming rules.
    pub fn isValid(): bool {
        if (_.kind != UnixComponentKind.Normal) return true;
        return isValidUnixFilename(_.text);
    }

    /// Component equality.
    pub fn eq(other: UnixComponent): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == UnixComponentKind.Normal) {
            return bytesEq(_.text, other.text);
        }
        return true;
    }
}

/// Iterator over the normalized logical components of a `UnixPath`.
///
/// Mirrors Rust `std::path::Components` / `typed_path::Utf8UnixComponents`:
/// - Collapses repeated `/` separators.
/// - Emits a single leading `.` only if the path starts with `.` and has no root.
/// - Drops intermediate `.` segments (e.g. `a/./b` yields `a`, `b`).
/// - Preserves `..` segments.
pub struct UnixComponents {
    pub raw: string;
    pub pos: usize = 0;
    pub end: usize = 0;
    pub started: bool = false;
    pub has_root: bool = false;

    pub static fn new(path: string): UnixComponents {
        const has_root = path.len > 0 && isUnixSep(path[0]);
        let end = path.len;
        // Trim trailing slashes (except keep single root slash)
        while (end > 1 && isUnixSep(path[end - 1])) {
            end -= 1;
        }
        return UnixComponents {
            raw: path,
            pos: 0,
            end: end,
            started: false,
            has_root: has_root,
        };
    }

    /// Returns `true` if the underlying path has a root directory (`/`).
    pub fn hasRoot(): bool {
        return _.has_root;
    }

    /// Returns the remaining unparsed portion of the path.
    pub fn asStr(): string {
        if (_.pos >= _.end) return "";
        return _.raw[_.pos.._.end];
    }

    /// Advance and return the next `UnixComponent`, or `null` when exhausted.
    pub fn next(*_): UnixComponent? {
        if (!_.started) {
            _.started = true;
            if (_.has_root) {
                while (_.pos < _.end && isUnixSep(_.raw[_.pos])) {
                    _.pos += 1;
                }
                return UnixComponent.rootDir();
            }
        }

        while (_.pos < _.end) {
            while (_.pos < _.end && isUnixSep(_.raw[_.pos])) {
                _.pos += 1;
            }
            if (_.pos >= _.end) {
                return null;
            }
            const seg_start = _.pos;
            while (_.pos < _.end && !isUnixSep(_.raw[_.pos])) {
                _.pos += 1;
            }
            const seg = _.raw[seg_start.._.pos];
            if (bytesEq(seg, CURRENT_DIR_STR)) {
                // Only emit CurDir if it is at the very start of a relative path
                if (seg_start == 0) {
                    return UnixComponent.curDir();
                }
                continue;
            }
            if (bytesEq(seg, PARENT_DIR_STR)) {
                return UnixComponent.parentDir();
            }
            return UnixComponent.normal(seg);
        }

        return null;
    }
}

/// Iterator over a `UnixPath` and its ancestors (`parent()` chain).
pub struct UnixAncestors {
    pub current: UnixPath? = null;

    pub static fn new(path: UnixPath): UnixAncestors {
        return UnixAncestors { current: path };
    }

    pub fn next(*_): UnixPath? {
        if (cur := _.current) {
            _.current = cur.parent();
            return cur;
        }
        return null;
    }
}

// ============================================================================
// 2. UnixPath (borrowed slice view)
// ============================================================================

/// A slice of a Unix path (`Utf8UnixPath` / `UnixPath` parity).
pub struct UnixPath {
    pub raw: string;

    /// Wraps a string slice as a `UnixPath`.
    pub static fn new(s: string): UnixPath {
        return UnixPath { raw: s };
    }

    /// Returns the underlying string slice.
    pub fn asStr(): string {
        return _.raw;
    }

    /// Returns the underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    /// Returns the byte length of the path.
    pub fn len(): usize {
        return _.raw.len;
    }

    /// Returns `true` if the path is empty.
    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    /// Returns `true` if the path starts with `/` (absolute on Unix).
    pub fn isAbsolute(): bool {
        return _.hasRoot();
    }

    /// Returns `true` if the path is relative (`!isAbsolute()`).
    pub fn isRelative(): bool {
        return !_.isAbsolute();
    }

    /// Returns `true` if the path has a root directory (`/`).
    pub fn hasRoot(): bool {
        return _.raw.len > 0 && isUnixSep(_.raw[0]);
    }

    /// Returns `true` if every normal component is a valid Unix filename.
    pub fn isValid(): bool {
        let it = _.components();
        while (comp := it.next()) {
            if (!comp.isValid()) return false;
        }
        return true;
    }

    /// Produces an iterator over the logical `UnixComponent`s of this path.
    pub fn components(): UnixComponents {
        return UnixComponents.new(_.raw);
    }

    /// Produces an iterator over this path and its ancestors.
    pub fn ancestors(): UnixAncestors {
        return UnixAncestors.new(UnixPath { raw: _.raw });
    }

    /// Returns the path without its final component, if there is one.
    pub fn parent(): UnixPath? {
        if (_.raw.len == 0) return null;
        let end = _.raw.len;
        // Strip trailing slashes
        while (end > 0 && isUnixSep(_.raw[end - 1])) {
            end -= 1;
        }
        if (end == 0) {
            // Path was "/" or "///" -> root has no parent
            return null;
        }
        // Strip final segment
        let pos = end;
        while (pos > 0 && !isUnixSep(_.raw[pos - 1])) {
            pos -= 1;
        }
        if (pos == 0) {
            return UnixPath.new("");
        }
        // Strip redundant separators before final segment, keeping root '/'
        while (pos > 1 && isUnixSep(_.raw[pos - 1])) {
            pos -= 1;
        }
        return UnixPath.new(_.raw[0..pos]);
    }

    /// Returns the final normal component of the path, if it is a normal file/dir name.
    pub fn fileName(): string? {
        let last: UnixComponent? = null;
        let it = _.components();
        while (comp := it.next()) {
            last = comp;
        }
        if (c := last) {
            if (c.isNormal()) {
                return c.text;
            }
        }
        return null;
    }

    /// Extracts the stem (non-extension) portion of `fileName()`.
    pub fn fileStem(): string? {
        if (name := _.fileName()) {
            return splitFileStemExt(name).stem;
        }
        return null;
    }

    /// Extracts the prefix (before the first non-leading dot) of `fileName()`.
    pub fn filePrefix(): string? {
        if (name := _.fileName()) {
            return extractFilePrefix(name);
        }
        return null;
    }

    /// Extracts the extension of `fileName()`, if any.
    pub fn extension(): string? {
        if (name := _.fileName()) {
            return splitFileStemExt(name).ext;
        }
        return null;
    }

    /// Component-wise equality between two `UnixPath`s.
    pub fn eq(other: UnixPath): bool {
        let a = _.components();
        let b = other.components();
        while (true) {
            const ca = a.next();
            const cb = b.next();
            if (ca == null && cb == null) return true;
            if (ca == null || cb == null) return false;
            if (x := ca) {
                if (y := cb) {
                    if (!x.eq(y)) return false;
                }
            }
        }
    }

    /// Determines whether `base` is a component-wise prefix of `self`.
    pub fn startsWith(base: UnixPath): bool {
        let a = _.components();
        let b = base.components();
        while (cb := b.next()) {
            const ca = a.next();
            if (ca == null) return false;
            if (x := ca) {
                if (!x.eq(cb)) return false;
            }
        }
        return true;
    }

    /// Determines whether `child` is a component-wise suffix of `self`.
    pub fn endsWith(child: UnixPath): bool {
        let a_list: [128]UnixComponent = [UnixComponent {}; 128];
        let a_len: usize = 0;
        let ait = _.components();
        while (c := ait.next()) {
            if (a_len < 128) {
                a_list[a_len] = c;
                a_len += 1;
            }
        }

        let b_list: [128]UnixComponent = [UnixComponent {}; 128];
        let b_len: usize = 0;
        let bit = child.components();
        while (c := bit.next()) {
            if (b_len < 128) {
                b_list[b_len] = c;
                b_len += 1;
            }
        }

        if (b_len > a_len) return false;
        let i: usize = 0;
        while (i < b_len) {
            if (!a_list[a_len - b_len + i].eq(b_list[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Returns a path that, when joined onto `base`, yields `self`.
    /// Returns `null` if `self` does not start with `base`.
    pub fn stripPrefix(base: UnixPath): UnixPath? {
        let a = _.components();
        let b = base.components();
        while (cb := b.next()) {
            const ca = a.next();
            if (ca == null) return null;
            if (x := ca) {
                if (!x.eq(cb)) return null;
            }
        }
        // Skip any leading '/' remaining in `a.raw[a.pos..a.end]`
        let p = a.pos;
        while (p < a.end && isUnixSep(a.raw[p])) {
            p += 1;
        }
        return UnixPath.new(a.raw[p..a.end]);
    }

    /// Lexically normalizes this path into `out`, resolving `.` and `..` components
    /// without touching the filesystem (matches `typed_path::Path::normalize`).
    pub fn normalize(out: []u8): string? {
        let stack: [128]UnixComponent = [UnixComponent {}; 128];
        let sp: usize = 0;
        const abs = _.hasRoot();

        let it = _.components();
        while (comp := it.next()) {
            if (comp.kind == UnixComponentKind.RootDir) {
                continue;
            }
            if (comp.kind == UnixComponentKind.CurDir) {
                continue;
            }
            if (comp.kind == UnixComponentKind.ParentDir) {
                if (sp > 0 && stack[sp - 1].kind == UnixComponentKind.Normal) {
                    sp -= 1;
                } else if (!abs) {
                    if (sp < 128) {
                        stack[sp] = comp;
                        sp += 1;
                    }
                }
                continue;
            }
            if (sp < 128) {
                stack[sp] = comp;
                sp += 1;
            }
        }

        let pos: usize = 0;
        if (abs) {
            pos = appendByte(out, pos, UNIX_SEPARATOR) ?? return null;
        }
        let i: usize = 0;
        while (i < sp) {
            if (i > 0) {
                pos = appendByte(out, pos, UNIX_SEPARATOR) ?? return null;
            }
            pos = appendSlice(out, pos, stack[i].text) ?? return null;
            i += 1;
        }
        return out[0..pos];
    }

    /// Joins `other` onto `self` into `out`. If `other` is absolute, replaces `self`.
    pub fn join(other: UnixPath, out: []u8): string? {
        if (other.isAbsolute() || _.raw.len == 0) {
            const end = appendSlice(out, 0, other.raw) ?? return null;
            return out[0..end];
        }
        if (other.raw.len == 0) {
            const end = appendSlice(out, 0, _.raw) ?? return null;
            return out[0..end];
        }
        let pos: usize = 0;
        pos = appendSlice(out, pos, _.raw) ?? return null;
        if (!isUnixSep(_.raw[_.raw.len - 1])) {
            pos = appendByte(out, pos, UNIX_SEPARATOR) ?? return null;
        }
        pos = appendSlice(out, pos, other.raw) ?? return null;
        return out[0..pos];
    }

    /// Safely joins `other` onto `self` into `out`, rejecting root replacement,
    /// invalid filenames, and `..` traversal that would escape `self`.
    pub fn joinChecked(other: UnixPath, out: []u8): CheckedPathResult {
        if (other.hasRoot()) {
            return CheckedPathResult { path: "", err: CheckedPathError.UnexpectedRoot };
        }
        let depth: usize = 0;
        let it = other.components();
        while (comp := it.next()) {
            if (comp.kind == UnixComponentKind.RootDir) {
                return CheckedPathResult { path: "", err: CheckedPathError.UnexpectedRoot };
            }
            if (comp.kind == UnixComponentKind.ParentDir) {
                if (depth == 0) {
                    return CheckedPathResult { path: "", err: CheckedPathError.PathEscape };
                }
                depth -= 1;
            } else if (comp.kind == UnixComponentKind.Normal) {
                if (!comp.isValid()) {
                    return CheckedPathResult { path: "", err: CheckedPathError.InvalidFilename };
                }
                depth += 1;
            }
        }
        if (joined := _.join(other, out)) {
            return CheckedPathResult { path: joined, err: CheckedPathError.None };
        }
        return CheckedPathResult { path: "", err: CheckedPathError.BufferTooSmall };
    }

    /// Creates a path like `self` but with `file_name` replacing the final segment.
    pub fn withFileName(file_name: string, out: []u8): string? {
        if (p := _.parent()) {
            return p.join(UnixPath.new(file_name), out);
        }
        const end = appendSlice(out, 0, file_name) ?? return null;
        return out[0..end];
    }

    /// Creates a path like `self` but with its extension replaced by `ext` (or removed if `""`).
    pub fn withExtension(ext: string, out: []u8): string? {
        const stem = _.fileStem() ?? return null;
        let name_buf: [256]u8 = [0; 256];
        let npos: usize = 0;
        npos = appendSlice(name_buf[0..256], npos, stem) ?? return null;
        if (ext.len > 0) {
            npos = appendByte(name_buf[0..256], npos, '.') ?? return null;
            npos = appendSlice(name_buf[0..256], npos, ext) ?? return null;
        }
        return _.withFileName(name_buf[0..npos], out);
    }

    /// Computes a relative Unix path from `base` to `self` into `out`.
    /// Returns `null` if one path is absolute and the other is relative.
    pub fn relativeTo(base: UnixPath, out: []u8): string? {
        if (_.isAbsolute() != base.isAbsolute()) {
            return null;
        }
        let norm_self_buf: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        let norm_base_buf: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        const ns = _.normalize(norm_self_buf[0..PATH_BUF_CAP]) ?? return null;
        const nb = base.normalize(norm_base_buf[0..PATH_BUF_CAP]) ?? return null;

        let s_comps: [128]UnixComponent = [UnixComponent {}; 128];
        let s_len: usize = 0;
        let sit = UnixPath.new(ns).components();
        while (c := sit.next()) {
            if (c.kind != UnixComponentKind.RootDir && s_len < 128) {
                s_comps[s_len] = c;
                s_len += 1;
            }
        }

        let b_comps: [128]UnixComponent = [UnixComponent {}; 128];
        let b_len: usize = 0;
        let bit = UnixPath.new(nb).components();
        while (c := bit.next()) {
            if (c.kind != UnixComponentKind.RootDir && b_len < 128) {
                b_comps[b_len] = c;
                b_len += 1;
            }
        }

        let common: usize = 0;
        while (common < s_len && common < b_len && s_comps[common].eq(b_comps[common])) {
            common += 1;
        }

        let pos: usize = 0;
        let up = common;
        while (up < b_len) {
            if (pos > 0) {
                pos = appendByte(out, pos, UNIX_SEPARATOR) ?? return null;
            }
            pos = appendSlice(out, pos, PARENT_DIR_STR) ?? return null;
            up += 1;
        }
        let down = common;
        while (down < s_len) {
            if (pos > 0) {
                pos = appendByte(out, pos, UNIX_SEPARATOR) ?? return null;
            }
            pos = appendSlice(out, pos, s_comps[down].text) ?? return null;
            down += 1;
        }
        if (pos == 0) {
            pos = appendSlice(out, pos, CURRENT_DIR_STR) ?? return null;
        }
        return out[0..pos];
    }

    /// Converts this Unix path to Windows separator encoding (`/` -> `\`) into `out`.
    pub fn withWindowsEncoding(out: []u8): string? {
        if (_.raw.len > out.len) return null;
        let i: usize = 0;
        while (i < _.raw.len) {
            out[i] = if (_.raw[i] == UNIX_SEPARATOR) WINDOWS_SEPARATOR else _.raw[i];
            i += 1;
        }
        return out[0.._.raw.len];
    }
}

// ============================================================================
// 3. UnixPathBuf (owned mutable path buffer)
// ============================================================================

/// Owned, mutable Unix path buffer (`Utf8UnixPathBuf` / `UnixPathBuf` parity).
pub struct UnixPathBuf {
    pub buf: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
    pub len: usize = 0;

    pub static fn new(): UnixPathBuf {
        return UnixPathBuf {};
    }

    pub static fn from(s: string): UnixPathBuf {
        let pb = UnixPathBuf {};
        const n: usize = if (s.len <= PATH_BUF_CAP) s.len else PATH_BUF_CAP;
        let i: usize = 0;
        while (i < n) {
            pb.buf[i] = s[i];
            i += 1;
        }
        pb.len = n;
        return pb;
    }

    pub fn asStr(): string {
        return _.buf[0.._.len];
    }

    pub fn asPath(): UnixPath {
        return UnixPath.new(_.buf[0.._.len]);
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    /// Appends `other` onto this buffer (replacing if `other` is absolute).
    pub fn push(*_, other: string): bool {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        if (joined := _.asPath().join(UnixPath.new(other), tmp[0..PATH_BUF_CAP])) {
            let i: usize = 0;
            while (i < joined.len) {
                _.buf[i] = joined[i];
                i += 1;
            }
            _.len = joined.len;
            return true;
        }
        return false;
    }

    /// Checked push rejecting root replacement, invalid filenames, and path escape.
    pub fn pushChecked(*_, other: string): CheckedPathError {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        const res = _.asPath().joinChecked(UnixPath.new(other), tmp[0..PATH_BUF_CAP]);
        if (!res.isOk()) return res.err;
        let i: usize = 0;
        while (i < res.path.len) {
            _.buf[i] = res.path[i];
            i += 1;
        }
        _.len = res.path.len;
        return CheckedPathError.None;
    }

    /// Truncates this path to `parent()`. Returns `false` if there was no parent.
    pub fn pop(*_): bool {
        if (p := _.asPath().parent()) {
            _.len = p.raw.len;
            return true;
        }
        return false;
    }

    /// Normalizes this path buffer in-place.
    pub fn normalizeInPlace(*_): bool {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        if (norm := _.asPath().normalize(tmp[0..PATH_BUF_CAP])) {
            let i: usize = 0;
            while (i < norm.len) {
                _.buf[i] = norm[i];
                i += 1;
            }
            _.len = norm.len;
            return true;
        }
        return false;
    }

    /// Replaces the final filename segment in-place.
    pub fn setFileName(*_, name: string): bool {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        if (updated := _.asPath().withFileName(name, tmp[0..PATH_BUF_CAP])) {
            let i: usize = 0;
            while (i < updated.len) {
                _.buf[i] = updated[i];
                i += 1;
            }
            _.len = updated.len;
            return true;
        }
        return false;
    }

    /// Replaces (or removes when `""`) the extension in-place.
    pub fn setExtension(*_, ext: string): bool {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        if (updated := _.asPath().withExtension(ext, tmp[0..PATH_BUF_CAP])) {
            let i: usize = 0;
            while (i < updated.len) {
                _.buf[i] = updated[i];
                i += 1;
            }
            _.len = updated.len;
            return true;
        }
        return false;
    }
}
