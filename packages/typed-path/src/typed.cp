// packages/typed-path/src/typed.cp — Utf8TypedPath, Utf8TypedPathBuf, Utf8TypedComponent
// Mirrors upstream `src/typed/utf8/{path,pathbuf,components,component}.rs`.

import {
    PathEncoding,
    PATH_BUF_CAP,
    CheckedPathError,
    CheckedPathResult,
    WINDOWS_SEPARATOR,
} from "./common.cp";
import { UnixPath, UnixPathBuf, UnixComponent, UnixComponents } from "./unix.cp";
import { WindowsPath, WindowsPathBuf, WindowsComponent, WindowsComponents, WindowsPrefixComponent } from "./windows.cp";

// ============================================================================
// 1. Utf8TypedComponent
// ============================================================================

/// A component belonging to either a Unix or Windows `Utf8TypedPath`.
pub struct Utf8TypedComponent {
    pub encoding: PathEncoding = PathEncoding.Unix;
    pub unix: UnixComponent = UnixComponent {};
    pub windows: WindowsComponent = WindowsComponent {};

    pub static fn fromUnix(c: UnixComponent): Utf8TypedComponent {
        return Utf8TypedComponent {
            encoding: PathEncoding.Unix,
            unix: c,
            windows: WindowsComponent {},
        };
    }

    pub static fn fromWindows(c: WindowsComponent): Utf8TypedComponent {
        return Utf8TypedComponent {
            encoding: PathEncoding.Windows,
            unix: UnixComponent {},
            windows: c,
        };
    }

    pub fn isUnix(): bool {
        return _.encoding == PathEncoding.Unix;
    }

    pub fn isWindows(): bool {
        return _.encoding == PathEncoding.Windows;
    }

    pub fn asStr(): string {
        if (_.encoding == PathEncoding.Unix) return _.unix.asStr();
        return _.windows.asStr();
    }

    pub fn isRoot(): bool {
        if (_.encoding == PathEncoding.Unix) return _.unix.isRoot();
        return _.windows.isRoot();
    }

    pub fn isCurrent(): bool {
        if (_.encoding == PathEncoding.Unix) return _.unix.isCurrent();
        return _.windows.isCurrent();
    }

    pub fn isParent(): bool {
        if (_.encoding == PathEncoding.Unix) return _.unix.isParent();
        return _.windows.isParent();
    }

    pub fn isNormal(): bool {
        if (_.encoding == PathEncoding.Unix) return _.unix.isNormal();
        return _.windows.isNormal();
    }

    pub fn isValid(): bool {
        if (_.encoding == PathEncoding.Unix) return _.unix.isValid();
        return _.windows.isValid();
    }
}

/// Iterator over the components of a `Utf8TypedPath` (either Unix or Windows).
pub struct Utf8TypedComponents {
    pub encoding: PathEncoding = PathEncoding.Unix;
    pub unix: UnixComponents = UnixComponents.new("");
    pub windows: WindowsComponents = WindowsComponents.new("");

    pub static fn fromUnix(it: UnixComponents): Utf8TypedComponents {
        return Utf8TypedComponents {
            encoding: PathEncoding.Unix,
            unix: it,
            windows: WindowsComponents.new(""),
        };
    }

    pub static fn fromWindows(it: WindowsComponents): Utf8TypedComponents {
        return Utf8TypedComponents {
            encoding: PathEncoding.Windows,
            unix: UnixComponents.new(""),
            windows: it,
        };
    }

    /// Returns `true` if the underlying path has a root component.
    pub fn hasRoot(): bool {
        if (_.encoding == PathEncoding.Unix) return _.unix.hasRoot();
        return _.windows.hasRoot();
    }

    /// Returns `true` if this iterator is traversing a Unix path.
    pub fn isUnix(): bool {
        return _.encoding == PathEncoding.Unix;
    }

    /// Returns `true` if this iterator is traversing a Windows path.
    pub fn isWindows(): bool {
        return _.encoding == PathEncoding.Windows;
    }

    /// Advance and return the next `Utf8TypedComponent`, or `null` when exhausted.
    pub fn next(*_): Utf8TypedComponent? {
        if (_.encoding == PathEncoding.Unix) {
            if (c := _.unix.next()) {
                return Utf8TypedComponent.fromUnix(c);
            }
            return null;
        }
        if (c := _.windows.next()) {
            return Utf8TypedComponent.fromWindows(c);
        }
        return null;
    }
}

// ============================================================================
// 2. Utf8TypedPath (borrowed runtime-typed path)
// ============================================================================

/// A runtime-typed path representing either a `UnixPath` or a `WindowsPath`.
///
/// Mirrors `typed_path::Utf8TypedPath`, including `Utf8TypedPath.derive(s)` which
/// inspects prefixes and separators to classify a path string automatically.
pub struct Utf8TypedPath {
    pub encoding: PathEncoding = PathEncoding.Unix;
    pub raw: string = "";

    /// Construct a Unix-typed path.
    pub static fn unix(s: string): Utf8TypedPath {
        return Utf8TypedPath { encoding: PathEncoding.Unix, raw: s };
    }

    /// Construct a Windows-typed path.
    pub static fn windows(s: string): Utf8TypedPath {
        return Utf8TypedPath { encoding: PathEncoding.Windows, raw: s };
    }

    /// Automatically infer whether `s` is a Windows or Unix path (matches `Utf8TypedPath::derive`):
    /// - If `s` has a Windows prefix (`C:`, `\\server\share`, `\\?\...`, `\\.\...`) -> Windows
    /// - Else if `s` contains `\` -> Windows
    /// - Otherwise -> Unix
    pub static fn derive(s: string): Utf8TypedPath {
        if (WindowsPrefixComponent.parse(s) != null) {
            return Utf8TypedPath.windows(s);
        }
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == WINDOWS_SEPARATOR) {
                return Utf8TypedPath.windows(s);
            }
            i += 1;
        }
        return Utf8TypedPath.unix(s);
    }

    pub fn isUnix(): bool {
        return _.encoding == PathEncoding.Unix;
    }

    pub fn isWindows(): bool {
        return _.encoding == PathEncoding.Windows;
    }

    pub fn asUnix(): UnixPath? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw);
        }
        return null;
    }

    pub fn asWindows(): WindowsPath? {
        if (_.encoding == PathEncoding.Windows) {
            return WindowsPath.new(_.raw);
        }
        return null;
    }

    pub fn asStr(): string {
        return _.raw;
    }

    pub fn len(): usize {
        return _.raw.len;
    }

    pub fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    pub fn isAbsolute(): bool {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).isAbsolute();
        }
        return WindowsPath.new(_.raw).isAbsolute();
    }

    pub fn isRelative(): bool {
        return !_.isAbsolute();
    }

    pub fn hasRoot(): bool {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).hasRoot();
        }
        return WindowsPath.new(_.raw).hasRoot();
    }

    pub fn isValid(): bool {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).isValid();
        }
        return WindowsPath.new(_.raw).isValid();
    }

    /// Returns a component iterator over this typed path.
    pub fn components(): Utf8TypedComponents {
        if (_.encoding == PathEncoding.Unix) {
            return Utf8TypedComponents.fromUnix(UnixPath.new(_.raw).components());
        }
        return Utf8TypedComponents.fromWindows(WindowsPath.new(_.raw).components());
    }

    pub fn parent(): Utf8TypedPath? {
        if (_.encoding == PathEncoding.Unix) {
            if (p := UnixPath.new(_.raw).parent()) {
                return Utf8TypedPath.unix(p.raw);
            }
            return null;
        }
        if (p := WindowsPath.new(_.raw).parent()) {
            return Utf8TypedPath.windows(p.raw);
        }
        return null;
    }

    pub fn fileName(): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).fileName();
        }
        return WindowsPath.new(_.raw).fileName();
    }

    pub fn fileStem(): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).fileStem();
        }
        return WindowsPath.new(_.raw).fileStem();
    }

    pub fn filePrefix(): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).filePrefix();
        }
        return WindowsPath.new(_.raw).filePrefix();
    }

    pub fn extension(): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).extension();
        }
        return WindowsPath.new(_.raw).extension();
    }

    pub fn eq(other: Utf8TypedPath): bool {
        if (_.encoding != other.encoding) return false;
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).eq(UnixPath.new(other.raw));
        }
        return WindowsPath.new(_.raw).eq(WindowsPath.new(other.raw));
    }

    pub fn startsWith(base: string): bool {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).startsWith(UnixPath.new(base));
        }
        return WindowsPath.new(_.raw).startsWith(WindowsPath.new(base));
    }

    pub fn endsWith(child: string): bool {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).endsWith(UnixPath.new(child));
        }
        return WindowsPath.new(_.raw).endsWith(WindowsPath.new(child));
    }

    pub fn stripPrefix(base: string): Utf8TypedPath? {
        if (_.encoding == PathEncoding.Unix) {
            if (p := UnixPath.new(_.raw).stripPrefix(UnixPath.new(base))) {
                return Utf8TypedPath.unix(p.raw);
            }
            return null;
        }
        if (p := WindowsPath.new(_.raw).stripPrefix(WindowsPath.new(base))) {
            return Utf8TypedPath.windows(p.raw);
        }
        return null;
    }

    pub fn normalize(out: []u8): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).normalize(out);
        }
        return WindowsPath.new(_.raw).normalize(out);
    }

    pub fn join(other: string, out: []u8): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).join(UnixPath.new(other), out);
        }
        return WindowsPath.new(_.raw).join(WindowsPath.new(other), out);
    }

    pub fn joinChecked(other: string, out: []u8): CheckedPathResult {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).joinChecked(UnixPath.new(other), out);
        }
        return WindowsPath.new(_.raw).joinChecked(WindowsPath.new(other), out);
    }

    pub fn withFileName(name: string, out: []u8): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).withFileName(name, out);
        }
        return WindowsPath.new(_.raw).withFileName(name, out);
    }

    pub fn withExtension(ext: string, out: []u8): string? {
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).withExtension(ext, out);
        }
        return WindowsPath.new(_.raw).withExtension(ext, out);
    }

    pub fn relativeTo(base: Utf8TypedPath, out: []u8): string? {
        if (_.encoding != base.encoding) return null;
        if (_.encoding == PathEncoding.Unix) {
            return UnixPath.new(_.raw).relativeTo(UnixPath.new(base.raw), out);
        }
        return WindowsPath.new(_.raw).relativeTo(WindowsPath.new(base.raw), out);
    }

    pub fn withUnixEncoding(out: []u8): string? {
        if (_.encoding == PathEncoding.Unix) {
            if (_.raw.len > out.len) return null;
            let i: usize = 0;
            while (i < _.raw.len) {
                out[i] = _.raw[i];
                i += 1;
            }
            return out[0.._.raw.len];
        }
        return WindowsPath.new(_.raw).withUnixEncoding(out);
    }

    pub fn withWindowsEncoding(out: []u8): string? {
        if (_.encoding == PathEncoding.Windows) {
            if (_.raw.len > out.len) return null;
            let i: usize = 0;
            while (i < _.raw.len) {
                out[i] = _.raw[i];
                i += 1;
            }
            return out[0.._.raw.len];
        }
        return UnixPath.new(_.raw).withWindowsEncoding(out);
    }
}

// ============================================================================
// 3. Utf8TypedPathBuf (owned runtime-typed path buffer)
// ============================================================================

/// Owned, mutable runtime-typed path buffer (`Utf8TypedPathBuf` parity).
pub struct Utf8TypedPathBuf {
    pub encoding: PathEncoding = PathEncoding.Unix;
    pub buf: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
    pub len: usize = 0;

    pub static fn fromUnix(s: string): Utf8TypedPathBuf {
        let pb = Utf8TypedPathBuf { encoding: PathEncoding.Unix };
        const n: usize = if (s.len <= PATH_BUF_CAP) s.len else PATH_BUF_CAP;
        let i: usize = 0;
        while (i < n) {
            pb.buf[i] = s[i];
            i += 1;
        }
        pb.len = n;
        return pb;
    }

    pub static fn fromWindows(s: string): Utf8TypedPathBuf {
        let pb = Utf8TypedPathBuf { encoding: PathEncoding.Windows };
        const n: usize = if (s.len <= PATH_BUF_CAP) s.len else PATH_BUF_CAP;
        let i: usize = 0;
        while (i < n) {
            pb.buf[i] = s[i];
            i += 1;
        }
        pb.len = n;
        return pb;
    }

    pub static fn derive(s: string): Utf8TypedPathBuf {
        const tp = Utf8TypedPath.derive(s);
        if (tp.isWindows()) {
            return Utf8TypedPathBuf.fromWindows(s);
        }
        return Utf8TypedPathBuf.fromUnix(s);
    }

    pub fn isUnix(): bool {
        return _.encoding == PathEncoding.Unix;
    }

    pub fn isWindows(): bool {
        return _.encoding == PathEncoding.Windows;
    }

    pub fn asStr(): string {
        return _.buf[0.._.len];
    }

    pub fn asPath(): Utf8TypedPath {
        return Utf8TypedPath { encoding: _.encoding, raw: _.buf[0.._.len] };
    }

    pub fn push(*_, other: string): bool {
        let tmp: [PATH_BUF_CAP]u8 = [0; PATH_BUF_CAP];
        if (joined := _.asPath().join(other, tmp[0..PATH_BUF_CAP])) {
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
        const res = _.asPath().joinChecked(other, tmp[0..PATH_BUF_CAP]);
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

    pub fn convertToUnix(*_) {
        if (_.encoding == PathEncoding.Unix) return;
        let i: usize = 0;
        while (i < _.len) {
            if (_.buf[i] == '\\') {
                _.buf[i] = '/';
            }
            i += 1;
        }
        _.encoding = PathEncoding.Unix;
    }

    pub fn convertToWindows(*_) {
        if (_.encoding == PathEncoding.Windows) return;
        let i: usize = 0;
        while (i < _.len) {
            if (_.buf[i] == '/') {
                _.buf[i] = '\\';
            }
            i += 1;
        }
        _.encoding = PathEncoding.Windows;
    }
}
