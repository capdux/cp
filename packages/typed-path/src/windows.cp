// packages/typed-path/src/windows.cp — WindowsPrefix, WindowsComponent, WindowsComponents, WindowsPath, WindowsPathBuf
// Mirrors upstream `src/windows/` and `src/common/utf8/{path,pathbuf,iter}.rs` for Windows encoding.

import {
    UNIX_SEPARATOR,
    WINDOWS_SEPARATOR,
    WINDOWS_SEPARATOR_STR,
    PARENT_DIR_STR,
    CURRENT_DIR_STR,
    PATH_BUF_CAP,
    CheckedPathError,
    CheckedPathResult,
    bytesEq,
    bytesEqIgnoreAsciiCase,
    toAsciiUpper,
    isAsciiAlphabetic,
    isWindowsSep,
    isValidWindowsFilename,
    splitFileStemExt,
    extractFilePrefix,
    appendSlice,
    appendByte,
} from "./common.cp";

// ============================================================================
// 1. WindowsPrefix & WindowsPrefixComponent
// ============================================================================

/// Discriminant for Windows path prefixes (`Utf8WindowsPrefix` parity).
pub enum WindowsPrefixKind {
    /// Verbatim prefix, e.g., `\\?\cat_pics`.
    Verbatim,
    /// Verbatim UNC prefix, e.g., `\\?\UNC\server\share`.
    VerbatimUNC,
    /// Verbatim disk prefix, e.g., `\\?\C:`.
    VerbatimDisk,
    /// Device namespace prefix, e.g., `\\.\COM42`.
    DeviceNS,
    /// UNC prefix, e.g., `\\server\share`.
    UNC,
    /// Disk prefix, e.g., `C:`.
    Disk,
}

/// Parsed Windows path prefix data.
pub struct WindowsPrefix {
    pub kind: WindowsPrefixKind = WindowsPrefixKind.Disk;
    /// Uppercase ASCII drive letter for `Disk` / `VerbatimDisk`.
    pub drive: u8 = 0;
    /// Server name for `UNC` / `VerbatimUNC`.
    pub server: string = "";
    /// Share name for `UNC` / `VerbatimUNC`.
    pub share: string = "";
    /// Component or device name for `Verbatim` / `DeviceNS`.
    pub name: string = "";

    /// Returns `true` if this is a verbatim prefix (`\\?\...`).
    pub fn isVerbatim(): bool {
        return _.kind == WindowsPrefixKind.Verbatim
            || _.kind == WindowsPrefixKind.VerbatimUNC
            || _.kind == WindowsPrefixKind.VerbatimDisk;
    }

    /// Returns `true` if this prefix implies a root directory (all except `Disk`).
    pub fn hasImplicitRoot(): bool {
        return _.kind != WindowsPrefixKind.Disk;
    }

    /// Case-insensitive comparison matching Windows prefix semantics.
    pub fn eq(other: WindowsPrefix): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == WindowsPrefixKind.Disk || _.kind == WindowsPrefixKind.VerbatimDisk) {
            return _.drive == other.drive;
        }
        if (_.kind == WindowsPrefixKind.UNC || _.kind == WindowsPrefixKind.VerbatimUNC) {
            return bytesEqIgnoreAsciiCase(_.server, other.server)
                && bytesEqIgnoreAsciiCase(_.share, other.share);
        }
        return bytesEq(_.name, other.name);
    }
}

/// A Windows path prefix paired with its unparsed raw string slice.
pub struct WindowsPrefixComponent {
    pub raw: string = "";
    pub parsed: WindowsPrefix = WindowsPrefix {};

    /// Returns the parsed `WindowsPrefix` details.
    pub fn kind(): WindowsPrefix {
        return _.parsed;
    }

    /// Returns the raw prefix slice (e.g. `"c:"`, `"\\\\server\\share"`).
    pub fn asStr(): string {
        return _.raw;
    }

    /// Returns the byte length of the prefix.
    pub fn len(): usize {
        return _.raw.len;
    }

    /// Parses a leading Windows prefix from `s`, returning `null` if none is present.
    pub static fn parse(s: string): WindowsPrefixComponent? {
        // 1. Verbatim prefixes: `\\?\...` (strict backslashes for verbatim)
        if (s.len >= 4 && s[0] == '\\' && s[1] == '\\' && s[2] == '?' && s[3] == '\\') {
            const rest = s[4..];
            // Verbatim UNC: `\\?\UNC\server\share`
            if (rest.len >= 4
                && (rest[0] == 'U' || rest[0] == 'u')
                && (rest[1] == 'N' || rest[1] == 'n')
                && (rest[2] == 'C' || rest[2] == 'c')
                && rest[3] == '\\')
            {
                const unc_rest = rest[4..];
                let srv_end: usize = 0;
                while (srv_end < unc_rest.len && unc_rest[srv_end] != '\\') {
                    srv_end += 1;
                }
                const server = unc_rest[0..srv_end];
                let share: string = "";
                let total_end: usize = 8 + srv_end;
                if (srv_end < unc_rest.len) {
                    const share_start = srv_end + 1;
                    let share_end = share_start;
                    while (share_end < unc_rest.len && unc_rest[share_end] != '\\') {
                        share_end += 1;
                    }
                    share = unc_rest[share_start..share_end];
                    total_end = 8 + share_end;
                }
                return WindowsPrefixComponent {
                    raw: s[0..total_end],
                    parsed: WindowsPrefix {
                        kind: WindowsPrefixKind.VerbatimUNC,
                        drive: 0,
                        server: server,
                        share: share,
                        name: "",
                    },
                };
            }
            // Verbatim Disk: `\\?\C:` (followed by end or `\`)
            if (rest.len >= 2 && isAsciiAlphabetic(rest[0]) && rest[1] == ':'
                && (rest.len == 2 || rest[2] == '\\'))
            {
                return WindowsPrefixComponent {
                    raw: s[0..6],
                    parsed: WindowsPrefix {
                        kind: WindowsPrefixKind.VerbatimDisk,
                        drive: toAsciiUpper(rest[0]),
                        server: "",
                        share: "",
                        name: "",
                    },
                };
            }
            // Generic Verbatim: `\\?\<component>`
            let comp_end: usize = 0;
            while (comp_end < rest.len && rest[comp_end] != '\\') {
                comp_end += 1;
            }
            if (comp_end > 0) {
                return WindowsPrefixComponent {
                    raw: s[0..4 + comp_end],
                    parsed: WindowsPrefix {
                        kind: WindowsPrefixKind.Verbatim,
                        drive: 0,
                        server: "",
                        share: "",
                        name: rest[0..comp_end],
                    },
                };
            }
            return null;
        }

        // 2. Device Namespace: `\\.\<device>` or `//./<device>`
        if (s.len >= 4 && isWindowsSep(s[0]) && isWindowsSep(s[1]) && s[2] == '.' && isWindowsSep(s[3])) {
            const rest = s[4..];
            let dev_end: usize = 0;
            while (dev_end < rest.len && !isWindowsSep(rest[dev_end])) {
                dev_end += 1;
            }
            if (dev_end > 0) {
                return WindowsPrefixComponent {
                    raw: s[0..4 + dev_end],
                    parsed: WindowsPrefix {
                        kind: WindowsPrefixKind.DeviceNS,
                        drive: 0,
                        server: "",
                        share: "",
                        name: rest[0..dev_end],
                    },
                };
            }
            return null;
        }

        // 3. UNC prefix: `\\server\share` (not `\\\...`)
        if (s.len >= 3 && isWindowsSep(s[0]) && isWindowsSep(s[1]) && !isWindowsSep(s[2])) {
            let srv_end: usize = 2;
            while (srv_end < s.len && !isWindowsSep(s[srv_end])) {
                srv_end += 1;
            }
            const server = s[2..srv_end];
            if (srv_end < s.len) {
                const share_start = srv_end + 1;
                let share_end = share_start;
                while (share_end < s.len && !isWindowsSep(s[share_end])) {
                    share_end += 1;
                }
                if (share_end > share_start) {
                    return WindowsPrefixComponent {
                        raw: s[0..share_end],
                        parsed: WindowsPrefix {
                            kind: WindowsPrefixKind.UNC,
                            drive: 0,
                            server: server,
                            share: s[share_start..share_end],
                            name: "",
                        },
                    };
                }
            }
            return null;
        }

        // 4. Disk prefix: `C:`
        if (s.len >= 2 && isAsciiAlphabetic(s[0]) && s[1] == ':') {
            return WindowsPrefixComponent {
                raw: s[0..2],
                parsed: WindowsPrefix {
                    kind: WindowsPrefixKind.Disk,
                    drive: toAsciiUpper(s[0]),
                    server: "",
                    share: "",
                    name: "",
                },
            };
        }

        return null;
    }
}

// ============================================================================
// 2. WindowsComponent & WindowsComponents
// ============================================================================

/// Discriminant for a single component of a Windows path.
pub enum WindowsComponentKind {
    Prefix,
    RootDir,
    CurDir,
    ParentDir,
    Normal,
}

/// A single component of a Windows path (`Utf8WindowsComponent` parity).
pub struct WindowsComponent {
    pub kind: WindowsComponentKind = WindowsComponentKind.Normal;
    pub prefix: WindowsPrefixComponent = WindowsPrefixComponent {};
    pub text: string = "";

    pub static fn fromPrefix(p: WindowsPrefixComponent): WindowsComponent {
        return WindowsComponent {
            kind: WindowsComponentKind.Prefix,
            prefix: p,
            text: p.raw,
        };
    }

    pub static fn rootDir(): WindowsComponent {
        return WindowsComponent {
            kind: WindowsComponentKind.RootDir,
            prefix: WindowsPrefixComponent {},
            text: WINDOWS_SEPARATOR_STR,
        };
    }

    pub static fn curDir(): WindowsComponent {
        return WindowsComponent {
            kind: WindowsComponentKind.CurDir,
            prefix: WindowsPrefixComponent {},
            text: CURRENT_DIR_STR,
        };
    }

    pub static fn parentDir(): WindowsComponent {
        return WindowsComponent {
            kind: WindowsComponentKind.ParentDir,
            prefix: WindowsPrefixComponent {},
            text: PARENT_DIR_STR,
        };
    }

    pub static fn normal(name: string): WindowsComponent {
        return WindowsComponent {
            kind: WindowsComponentKind.Normal,
            prefix: WindowsPrefixComponent {},
            text: name,
        };
    }

    pub fn asStr(): string {
        return _.text;
    }

    pub fn isPrefix(): bool {
        return _.kind == WindowsComponentKind.Prefix;
    }

    pub fn isRoot(): bool {
        return _.kind == WindowsComponentKind.RootDir;
    }

    pub fn isCurrent(): bool {
        return _.kind == WindowsComponentKind.CurDir;
    }

    pub fn isParent(): bool {
        return _.kind == WindowsComponentKind.ParentDir;
    }

    pub fn isNormal(): bool {
        return _.kind == WindowsComponentKind.Normal;
    }

    pub fn isValid(): bool {
        if (_.kind != WindowsComponentKind.Normal) return true;
        return isValidWindowsFilename(_.text);
    }

    pub fn eq(other: WindowsComponent): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == WindowsComponentKind.Prefix) {
            return _.prefix.parsed.eq(other.prefix.parsed);
        }
        if (_.kind == WindowsComponentKind.Normal) {
            return bytesEq(_.text, other.text);
        }
        return true;
    }
}

/// Iterator over the logical components of a `WindowsPath`.
pub struct WindowsComponents {
    pub raw: string;
    pub prefix_comp: WindowsPrefixComponent? = null;
    pub has_root: bool = false;
    pub pos: usize = 0;
    pub end: usize = 0;
    pub body_start: usize = 0;
    pub emitted_prefix: bool = false;
    pub emitted_root: bool = false;

    pub static fn new(path: string): WindowsComponents {
        const pfx = WindowsPrefixComponent.parse(path);
        let after_pfx: usize = 0;
        let has_implicit_root = false;
        let is_verbatim = false;
        if (p := pfx) {
            after_pfx = p.raw.len;
            has_implicit_root = p.parsed.hasImplicitRoot();
            is_verbatim = p.parsed.isVerbatim();
        }

        let has_root = has_implicit_root;
        if (after_pfx < path.len) {
            const sep_ok = if (is_verbatim) (path[after_pfx] == '\\') else isWindowsSep(path[after_pfx]);
            if (sep_ok) {
                has_root = true;
            }
        }

        let end = path.len;
        while (end > after_pfx && isWindowsSep(path[end - 1])) {
            end -= 1;
        }

        return WindowsComponents {
            raw: path,
            prefix_comp: pfx,
            has_root: has_root,
            pos: after_pfx,
            end: end,
            body_start: after_pfx,
            emitted_prefix: false,
            emitted_root: false,
        };
    }

    /// Returns the parsed prefix component, if any.
    pub fn prefix(): WindowsPrefixComponent? {
        return _.prefix_comp;
    }

    /// Returns `true` if the path has a root directory (explicit or implicit via UNC/verbatim).
    pub fn hasRoot(): bool {
        return _.has_root;
    }

    /// Advance and return the next `WindowsComponent`, or `null` when exhausted.
    pub fn next(*_): WindowsComponent? {
        if (!_.emitted_prefix) {
            _.emitted_prefix = true;
            if (p := _.prefix_comp) {
                return WindowsComponent.fromPrefix(p);
            }
        }
        if (!_.emitted_root) {
            _.emitted_root = true;
            if (_.has_root) {
                while (_.pos < _.end && isWindowsSep(_.raw[_.pos])) {
                    _.pos += 1;
                }
                return WindowsComponent.rootDir();
            }
        }

        while (_.pos < _.end) {
            while (_.pos < _.end && isWindowsSep(_.raw[_.pos])) {
                _.pos += 1;
            }
            if (_.pos >= _.end) {
                return null;
            }
            const seg_start = _.pos;
            while (_.pos < _.end && !isWindowsSep(_.raw[_.pos])) {
                _.pos += 1;
            }
            const seg = _.raw[seg_start.._.pos];
            if (bytesEq(seg, CURRENT_DIR_STR)) {
                if (seg_start == _.body_start && !_.has_root) {
                    return WindowsComponent.curDir();
                }
                continue;
            }
            if (bytesEq(seg, PARENT_DIR_STR)) {
                return WindowsComponent.parentDir();
            }
            return WindowsComponent.normal(seg);
        }

        return null;
    }
}

/// Iterator over a `WindowsPath` and its ancestors.
pub struct WindowsAncestors {
    pub current: WindowsPath? = null;

    pub static fn new(path: WindowsPath): WindowsAncestors {
        return WindowsAncestors { current: path };
    }

    pub fn next(*_): WindowsPath? {
        if (cur := _.current) {
            _.current = cur.parent();
            return cur;
        }
        return null;
    }
}

// ============================================================================
// 3. WindowsPath (borrowed slice view)
// ============================================================================

/// A slice of a Windows path (`Utf8WindowsPath` / `WindowsPath` parity).
pub struct WindowsPath {
    pub raw: string;

    pub static fn new(s: string): WindowsPath {
        return WindowsPath { raw: s };
    }

    pub fn asStr(): string {
        return _.raw;
    }

    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    pub fn len(): usize {
        return _.raw.len;
    }

    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    /// Returns the leading `WindowsPrefixComponent`, if present.
    pub fn prefix(): WindowsPrefixComponent? {
        return WindowsPrefixComponent.parse(_.raw);
    }

    /// Returns `true` if the path has a root directory (explicit `\`/`/` or implicit via UNC/verbatim).
    pub fn hasRoot(): bool {
        return _.components().hasRoot();
    }

    /// On Windows, a path is absolute iff it has BOTH a prefix AND a root
    /// (e.g. `C:\foo`, `\\server\share\foo`, `\\?\C:\foo` are absolute; `C:foo` and `\foo` are not).
    pub fn isAbsolute(): bool {
        const comps = _.components();
        return comps.prefix_comp != null && comps.has_root;
    }

    /// Returns `true` if the path is relative (`!isAbsolute()`).
    pub fn isRelative(): bool {
        return !_.isAbsolute();
    }

    /// Returns `true` if every normal component satisfies Windows filename rules.
    pub fn isValid(): bool {
        let it = _.components();
        while (comp := it.next()) {
            if (!comp.isValid()) return false;
        }
        return true;
    }

    pub fn components(): WindowsComponents {
        return WindowsComponents.new(_.raw);
    }

    pub fn ancestors(): WindowsAncestors {
        return WindowsAncestors.new(WindowsPath { raw: _.raw });
    }

    /// Returns the path without its final component, if there is one.
    pub fn parent(): WindowsPath? {
        if (_.raw.len == 0) return null;
        const pfx = WindowsPrefixComponent.parse(_.raw);
        let pfx_len: usize = 0;
        if (p := pfx) {
            pfx_len = p.raw.len;
        }

        let end = _.raw.len;
        while (end > pfx_len && isWindowsSep(_.raw[end - 1])) {
            end -= 1;
        }
        if (end <= pfx_len) {
            // Only prefix (and optional root slashes) remain -> no parent
            return null;
        }

        let pos = end;
        while (pos > pfx_len && !isWindowsSep(_.raw[pos - 1])) {
            pos -= 1;
        }
        if (pos == pfx_len) {
            return WindowsPath.new(_.raw[0..pfx_len]);
        }
        // Keep one root separator after prefix if we stripped down to it
        while (pos > pfx_len + 1 && isWindowsSep(_.raw[pos - 1])) {
            pos -= 1;
        }
        return WindowsPath.new(_.raw[0..pos]);
    }

    /// Returns the final normal component of the path, if any.
    pub fn fileName(): string? {
        let last: WindowsComponent? = null;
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

    pub fn fileStem(): string? {
        if (name := _.fileName()) {
            return splitFileStemExt(name).stem;
        }
        return null;
    }

    pub fn filePrefix(): string? {
        if (name := _.fileName()) {
            return extractFilePrefix(name);
        }
        return null;
    }

    pub fn extension(): string? {
        if (name := _.fileName()) {
            return splitFileStemExt(name).ext;
        }
        return null;
    }

    /// Component-wise equality (normalizing separators and drive letter case).
    pub fn eq(other: WindowsPath): bool {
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

    pub fn startsWith(base: WindowsPath): bool {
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

    pub fn endsWith(child: WindowsPath): bool {
        let a_list: [128]WindowsComponent = [WindowsComponent {}; 128];
        let a_len: usize = 0;
        let ait = _.components();
        while (c := ait.next()) {
            if (a_len < 128) {
                a_list[a_len] = c;
                a_len += 1;
            }
        }

        let b_list: [128]WindowsComponent = [WindowsComponent {}; 128];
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

    pub fn stripPrefix(base: WindowsPath): WindowsPath? {
        let a = _.components();
        let b = base.components();
        while (cb := b.next()) {
            const ca = a.next();
            if (ca == null) return null;
            if (x := ca) {
                if (!x.eq(cb)) return null;
            }
        }
        let p = a.pos;
        while (p < a.end && isWindowsSep(a.raw[p])) {
            p += 1;
        }
        return WindowsPath.new(a.raw[p..a.end]);
    }

    /// Lexically normalizes this Windows path into `out`, unifying separators to `\`
    /// and resolving `.` and `..` components.
    pub fn normalize(out: []u8): string? {
        let stack: [128]WindowsComponent = [WindowsComponent {}; 128];
        let sp: usize = 0;
        let pfx_opt: WindowsPrefixComponent? = null;
        let has_root = false;

        let it = _.components();
        while (comp := it.next()) {
            if (comp.kind == WindowsComponentKind.Prefix) {
                pfx_opt = comp.prefix;
                continue;
            }
            if (comp.kind == WindowsComponentKind.RootDir) {
                has_root = true;
                continue;
            }
            if (comp.kind == WindowsComponentKind.CurDir) {
                continue;
            }
            if (comp.kind == WindowsComponentKind.ParentDir) {
                if (sp > 0 && stack[sp - 1].kind == WindowsComponentKind.Normal) {
                    sp -= 1;
                } else if (!has_root) {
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
        if (pfx := pfx_opt) {
            pos = appendSlice(out, pos, pfx.raw) ?? return null;
        }
        if (has_root) {
            pos = appendByte(out, pos, WINDOWS_SEPARATOR) ?? return null;
        }
        let i: usize = 0;
        while (i < sp) {
            if (i > 0) {
                pos = appendByte(out, pos, WINDOWS_SEPARATOR) ?? return null;
            }
            pos = appendSlice(out, pos, stack[i].text) ?? return null;
            i += 1;
        }
        return out[0..pos];
    }

    /// Joins `other` onto `self` into `out` following Windows path join semantics:
    /// - If `other` has a prefix or is absolute, replaces `self`.
    /// - If `other` has a root (`\foo`) without prefix, preserves `self`'s prefix (if any).
    pub fn join(other: WindowsPath, out: []u8): string? {
        const other_pfx = other.prefix();
        if (other_pfx != null || _.raw.len == 0) {
            const end = appendSlice(out, 0, other.raw) ?? return null;
            return out[0..end];
        }
        if (other.raw.len == 0) {
            const end = appendSlice(out, 0, _.raw) ?? return null;
            return out[0..end];
        }
        if (other.hasRoot()) {
            let pos: usize = 0;
            if (self_pfx := _.prefix()) {
                pos = appendSlice(out, pos, self_pfx.raw) ?? return null;
            }
            pos = appendSlice(out, pos, other.raw) ?? return null;
            return out[0..pos];
        }

        let pos: usize = 0;
        pos = appendSlice(out, pos, _.raw) ?? return null;
        const last = _.raw[_.raw.len - 1];
        if (!isWindowsSep(last) && last != ':') {
            pos = appendByte(out, pos, WINDOWS_SEPARATOR) ?? return null;
        }
        pos = appendSlice(out, pos, other.raw) ?? return null;
        return out[0..pos];
    }

    /// Safely joins `other` onto `self` into `out`, rejecting unexpected prefixes,
    /// unexpected roots, invalid Windows filenames, and `..` path escapes.
    pub fn joinChecked(other: WindowsPath, out: []u8): CheckedPathResult {
        if (other.prefix() != null) {
            return CheckedPathResult { path: "", err: CheckedPathError.UnexpectedPrefix };
        }
        if (other.hasRoot()) {
            return CheckedPathResult { path: "", err: CheckedPathError.UnexpectedRoot };
        }
        let depth: usize = 0;
        let it = other.components();
        while (comp := it.next()) {
            if (comp.kind == WindowsComponentKind.Prefix) {
                return CheckedPathResult { path: "", err: CheckedPathError.UnexpectedPrefix };
            }
            if (comp.kind == WindowsComponentKind.RootDir) {
                return CheckedPathResult { path: "", err: CheckedPathError.UnexpectedRoot };
            }
            if (comp.kind == WindowsComponentKind.ParentDir) {
                if (depth == 0) {
                    return CheckedPathResult { path: "", err: CheckedPathError.PathEscape };
                }
                depth -= 1;
            } else if (comp.kind == WindowsComponentKind.Normal) {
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

    pub fn withFileName(file_name: string, out: []u8): string? {
        if (p := _.parent()) {
            return p.join(WindowsPath.new(file_name), out);
        }
        const end = appendSlice(out, 0, file_name) ?? return null;
        return out[0..end];
    }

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

    /// Computes a relative Windows path from `base` to `self` into `out`.
    /// Returns `null` if roots/prefixes are incompatible (e.g. `C:\a` vs `D:\b`).
    pub fn relativeTo(base: WindowsPath, out: []u8): string? {
        const sc = _.components();
        const bc = base.components();
        if (sc.has_root != bc.has_root) return null;
        if (sp := sc.prefix_comp) {
            if (bp := bc.prefix_comp) {
                if (!sp.parsed.eq(bp.parsed)) return null;
            } else {
                return null;
            }
        } else if (bc.prefix_comp != null) {
            return null;
        }

        let norm_self_buf: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        let norm_base_buf: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        const ns = _.normalize(norm_self_buf[0..PATH_BUF_CAP]) ?? return null;
        const nb = base.normalize(norm_base_buf[0..PATH_BUF_CAP]) ?? return null;

        let s_comps: [128]WindowsComponent = [WindowsComponent {}; 128];
        let s_len: usize = 0;
        let sit = WindowsPath.new(ns).components();
        while (c := sit.next()) {
            if (c.kind != WindowsComponentKind.Prefix && c.kind != WindowsComponentKind.RootDir && s_len < 128) {
                s_comps[s_len] = c;
                s_len += 1;
            }
        }

        let b_comps: [128]WindowsComponent = [WindowsComponent {}; 128];
        let b_len: usize = 0;
        let bit = WindowsPath.new(nb).components();
        while (c := bit.next()) {
            if (c.kind != WindowsComponentKind.Prefix && c.kind != WindowsComponentKind.RootDir && b_len < 128) {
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
                pos = appendByte(out, pos, WINDOWS_SEPARATOR) ?? return null;
            }
            pos = appendSlice(out, pos, PARENT_DIR_STR) ?? return null;
            up += 1;
        }
        let down = common;
        while (down < s_len) {
            if (pos > 0) {
                pos = appendByte(out, pos, WINDOWS_SEPARATOR) ?? return null;
            }
            pos = appendSlice(out, pos, s_comps[down].text) ?? return null;
            down += 1;
        }
        if (pos == 0) {
            pos = appendSlice(out, pos, CURRENT_DIR_STR) ?? return null;
        }
        return out[0..pos];
    }

    /// Converts this Windows path to Unix separator encoding (`\` -> `/`) into `out`.
    pub fn withUnixEncoding(out: []u8): string? {
        if (_.raw.len > out.len) return null;
        let i: usize = 0;
        while (i < _.raw.len) {
            out[i] = if (_.raw[i] == WINDOWS_SEPARATOR) UNIX_SEPARATOR else _.raw[i];
            i += 1;
        }
        return out[0.._.raw.len];
    }
}

// ============================================================================
// 4. WindowsPathBuf (owned mutable path buffer)
// ============================================================================

/// Owned, mutable Windows path buffer (`Utf8WindowsPathBuf` / `WindowsPathBuf` parity).
pub struct WindowsPathBuf {
    pub buf: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
    pub len: usize = 0;

    pub static fn new(): WindowsPathBuf {
        return WindowsPathBuf {};
    }

    pub static fn from(s: string): WindowsPathBuf {
        let pb = WindowsPathBuf {};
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

    pub fn asPath(): WindowsPath {
        return WindowsPath.new(_.buf[0.._.len]);
    }

    pub fn clear(*_) {
        _.len = 0;
    }

    pub fn push(*_, other: string): bool {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        if (joined := _.asPath().join(WindowsPath.new(other), tmp[0..PATH_BUF_CAP])) {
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

    pub fn pushChecked(*_, other: string): CheckedPathError {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        const res = _.asPath().joinChecked(WindowsPath.new(other), tmp[0..PATH_BUF_CAP]);
        if (!res.isOk()) return res.err;
        let i: usize = 0;
        while (i < res.path.len) {
            _.buf[i] = res.path[i];
            i += 1;
        }
        _.len = res.path.len;
        return CheckedPathError.None;
    }

    pub fn pop(*_): bool {
        if (p := _.asPath().parent()) {
            _.len = p.raw.len;
            return true;
        }
        return false;
    }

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
