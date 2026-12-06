// Git path component validation (Windows, HFS+, NTFS protections).
// 1:1 port of `gix-validate/src/path.rs`.

import { ClassificationMarker } from "./tag.cp";

/// The error kind returned by `pathComponent()`.
/// Mirrors `gix_validate::path::component::Error`.
pub enum PathComponentErrorKind {
    Empty,
    PathSeparator,
    WindowsPathPrefix,
    WindowsReservedName,
    WindowsIllegalCharacter,
    DotGitDir,
    SymlinkedGitModules,
    Relative,
}

/// The error returned by `pathComponent()`.
/// Mirrors `gix_validate::path::component::Error`.
pub struct PathComponentError {
    pub kind: PathComponentErrorKind = PathComponentErrorKind.Empty;

    /// Construct a `PathComponentError` from a kind.
    pub static fn fromKind(k: PathComponentErrorKind): PathComponentError {
        return PathComponentError { kind: k };
    }

    /// Return the human-readable error message matching `std::fmt::Display`.
    pub fn displayMessage(): string {
        match (_.kind) {
            PathComponentErrorKind.Empty => return "A path component must not be empty",
            PathComponentErrorKind.PathSeparator => return "Path separators like / or \\ are not allowed",
            PathComponentErrorKind.WindowsPathPrefix => return "Windows path prefixes are not allowed",
            PathComponentErrorKind.WindowsReservedName => return "Windows device-names may have side-effects and are not allowed",
            PathComponentErrorKind.WindowsIllegalCharacter => return "Trailing spaces or dots, and the following characters anywhere, are forbidden in Windows paths, along with non-printable ones: <>:\"|?*",
            PathComponentErrorKind.DotGitDir => return "The .git name may never be used",
            PathComponentErrorKind.SymlinkedGitModules => return "The .gitmodules file must not be a symlink",
            PathComponentErrorKind.Relative => return "Relative components '.' and '..' are disallowed",
        }
    }

    /// Classification source mirroring `std::error::Error::source()`.
    pub fn classification(): ClassificationMarker {
        return ClassificationMarker.Validation;
    }

    /// Returns `true` as all errors in `gix-validate` are validation errors.
    pub fn isValidation(): bool {
        return true;
    }
}

/// Further specify what to check for in `pathComponent()`.
///
/// Note that `PathComponentOptions.defaultOptions()` maximizes safety by enabling all protections.
/// Mirrors `gix_validate::path::component::Options`.
pub struct PathComponentOptions {
    /// This flag should be turned on when on Windows, but can be turned on when on other platforms
    /// as well to prevent path components that can cause trouble on Windows.
    pub protect_windows: bool = true;
    /// If `true`, protections for the MacOS HFS+ filesystem will be active, checking for
    /// special directories that we should never write while ignoring codepoints just like HFS+ would.
    ///
    /// This field is equivalent to `core.protectHFS`.
    pub protect_hfs: bool = true;
    /// If `true`, protections for Windows NTFS specific features will be active. This adds special handling
    /// for `8.3` filenames and alternate data streams, both of which could be used to mask the true name of
    /// what would be created on disk.
    ///
    /// This field is equivalent to `core.protectNTFS`.
    pub protect_ntfs: bool = true;

    /// Returns default options with all protections enabled (`Default::default()`).
    pub static fn defaultOptions(): PathComponentOptions {
        return PathComponentOptions {
            protect_windows: true,
            protect_hfs: true,
            protect_ntfs: true,
        };
    }

    /// Returns options with all platform protections disabled.
    pub static fn none(): PathComponentOptions {
        return PathComponentOptions {
            protect_windows: false,
            protect_hfs: false,
            protect_ntfs: false,
        };
    }
}

/// The mode of the component, if it's the leaf of a path.
/// Mirrors `gix_validate::path::component::Mode`.
pub enum PathComponentMode {
    /// The item is a symbolic link.
    Symlink,
}

/// Result of validating a path component (`Result<&BStr, path::component::Error>`).
pub struct PathComponentResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: PathComponentError = PathComponentError {};

    pub static fn fromOk(val: []const u8): PathComponentResult {
        return PathComponentResult {
            ok: true,
            value: val,
            err: PathComponentError {},
        };
    }

    pub static fn fromErr(e: PathComponentError): PathComponentResult {
        return PathComponentResult {
            ok: false,
            value: "",
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

struct DecodedUtf8 {
    cp: u32 = 0xFFFD;
    width: usize = 1;
}

/// Decode one UTF-8 codepoint starting at `pos`, returning U+FFFD on invalid bytes
/// (matching `bstr::ByteSlice::chars()`).
fn decodeUtf8At(input: []const u8, pos: usize): DecodedUtf8 {
    const b0 = input[pos];
    if (b0 < 0x80) {
        return DecodedUtf8 { cp: @as(u32, b0), width: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < input.len) {
        const b1 = input[pos + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp = (@as(u32, b0 & 0x1F) << 6) | @as(u32, b1 & 0x3F);
            if (cp >= 0x80) {
                return DecodedUtf8 { cp: cp, width: 2 };
            }
        }
    } else if ((b0 & 0xF0) == 0xE0 && pos + 2 < input.len) {
        const b1 = input[pos + 1];
        const b2 = input[pos + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, b1 & 0x3F) << 6) | @as(u32, b2 & 0x3F);
            if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                return DecodedUtf8 { cp: cp, width: 3 };
            }
        }
    } else if ((b0 & 0xF8) == 0xF0 && pos + 3 < input.len) {
        const b1 = input[pos + 1];
        const b2 = input[pos + 2];
        const b3 = input[pos + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp = (@as(u32, b0 & 0x07) << 18)
                | (@as(u32, b1 & 0x3F) << 12)
                | (@as(u32, b2 & 0x3F) << 6)
                | @as(u32, b3 & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) {
                return DecodedUtf8 { cp: cp, width: 4 };
            }
        }
    }
    return DecodedUtf8 { cp: 0xFFFD, width: 1 };
}

fn toAsciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) return false;
        i += 1;
    }
    return true;
}

fn isAsciiDigit(b: u8): bool {
    return b >= '0' && b <= '9';
}

fn containsBytePath(haystack: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) return true;
        i += 1;
    }
    return false;
}

fn isHfsIgnorable(cp: u32): bool {
    // Case-insensitive HFS+ skips these code points as "ignorable" when comparing filenames.
    return cp == 0x200c // ZERO WIDTH NON-JOINER
        || cp == 0x200d // ZERO WIDTH JOINER
        || cp == 0x200e // LEFT-TO-RIGHT MARK
        || cp == 0x200f // RIGHT-TO-LEFT MARK
        || cp == 0x202a // LEFT-TO-RIGHT EMBEDDING
        || cp == 0x202b // RIGHT-TO-LEFT EMBEDDING
        || cp == 0x202c // POP DIRECTIONAL FORMATTING
        || cp == 0x202d // LEFT-TO-RIGHT OVERRIDE
        || cp == 0x202e // RIGHT-TO-LEFT OVERRIDE
        || cp == 0x206a // INHIBIT SYMMETRIC SWAPPING
        || cp == 0x206b // ACTIVATE SYMMETRIC SWAPPING
        || cp == 0x206c // INHIBIT ARABIC FORM SHAPING
        || cp == 0x206d // ACTIVATE ARABIC FORM SHAPING
        || cp == 0x206e // NATIONAL DIGIT SHAPES
        || cp == 0x206f // NOMINAL DIGIT SHAPES
        || cp == 0xfeff; // ZERO WIDTH NO-BREAK SPACE
}

fn nextNonIgnorableHfs(input: []const u8, pos: *usize): u32? {
    while (pos.* < input.len) {
        const decoded = decodeUtf8At(input, pos.*);
        pos.* += decoded.width;
        if (!isHfsIgnorable(decoded.cp)) {
            return decoded.cp;
        }
    }
    return null;
}

fn isDotHfs(input: []const u8, search_case_insensitive: []const u8): bool {
    let pos: usize = 0;
    const first_cp = nextNonIgnorableHfs(input, &pos);
    if (first_cp == null || first_cp.? != @as(u32, '.')) {
        return false;
    }

    let comp_idx: usize = 0;
    while (comp_idx < search_case_insensitive.len) {
        const next_cp = nextNonIgnorableHfs(input, &pos);
        if (next_cp == null) return false;
        const cp = next_cp.?;
        if (cp >= 0x80) return false;
        if (toAsciiLower(@as(u8, @intCast(cp))) != toAsciiLower(search_case_insensitive[comp_idx])) {
            return false;
        }
        comp_idx += 1;
    }
    return nextNonIgnorableHfs(input, &pos) == null;
}

/// Check if trailing filename bytes leave a match to special files like `.git` unchanged in NTFS.
fn isDoneNtfs(tail: ([]const u8)?): bool {
    // Skip spaces and dots. Then return true if we are at the end or a colon.
    if (tail == null) return true;
    const s = tail.?;
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == ':') return true;
        if (b != ' ' && b != '.') return false;
        i += 1;
    }
    return true;
}

/// Check if trailing filename bytes leave a match to Windows reserved device names unchanged.
fn isDoneWindows(tail: ([]const u8)?): bool {
    // Skip spaces. Then return true if we are at the end or a dot or colon.
    if (tail == null) return true;
    const s = tail.?;
    let skip: usize = 0;
    while (skip < s.len && s[skip] == ' ') {
        skip += 1;
    }
    if (skip >= s.len) return true;
    return s[skip] == '.' || s[skip] == ':';
}

fn sliceFrom(input: []const u8, start: usize): ([]const u8)? {
    if (start > input.len) return null;
    return input[start..input.len];
}

fn isDotGitNtfs(input: []const u8): bool {
    if (input.len >= 4 && eqIgnoreAsciiCase(input[0..4], ".git")) {
        return isDoneNtfs(sliceFrom(input, 4));
    }
    if (input.len >= 5 && eqIgnoreAsciiCase(input[0..5], "git~1")) {
        return isDoneNtfs(sliceFrom(input, 5));
    }
    return false;
}

/// The `search_case_insensitive` name is the actual name to look for (in a case-insensitive way).
/// Opposed to that there is the special `ntfs_shortname_prefix` which is derived from `search_case_insensitive`
/// but looks more like a hash, one that NTFS uses to disambiguate things, for when there are a lot of files
/// with the same prefix.
fn isDotNtfs(input: []const u8, search_case_insensitive: []const u8, ntfs_shortname_prefix: []const u8): bool {
    if (input.len > 0 && input[0] == '.') {
        const end_pos = 1 + search_case_insensitive.len;
        if (input.len >= end_pos && eqIgnoreAsciiCase(input[1..end_pos], search_case_insensitive)) {
            return isDoneNtfs(sliceFrom(input, end_pos));
        }
        return false;
    }

    if (search_case_insensitive.len >= 6 && input.len >= 8) {
        if (eqIgnoreAsciiCase(input[0..6], search_case_insensitive[0..6])
            && input[6] == '~'
            && input[7] >= '1'
            && input[7] <= '4')
        {
            return isDoneNtfs(sliceFrom(input, 8));
        }
    }

    let saw_tilde = false;
    let pos: usize = 0;
    while (pos < 8) {
        if (pos >= input.len) return false;
        const b = input[pos];
        if (saw_tilde) {
            if (!isAsciiDigit(b)) return false;
        } else if (b == '~') {
            saw_tilde = true;
            pos += 1;
            if (pos >= input.len) return false;
            const nb = input[pos];
            if (nb < '1' || nb > '9') return false;
        } else {
            if (pos >= 6 || (b & 0x80) == 0x80) return false;
            if (pos >= ntfs_shortname_prefix.len) return false;
            if (toAsciiLower(b) != toAsciiLower(ntfs_shortname_prefix[pos])) return false;
        }
        pos += 1;
    }
    return isDoneNtfs(sliceFrom(input, pos));
}

fn isWinDevice(input: []const u8): bool {
    if (input.len < 3) return false;
    const in3 = input[0..3];
    if (eqIgnoreAsciiCase(in3, "AUX") && isDoneWindows(sliceFrom(input, 3))) {
        return true;
    }
    if (eqIgnoreAsciiCase(in3, "NUL") && isDoneWindows(sliceFrom(input, 3))) {
        return true;
    }
    if (eqIgnoreAsciiCase(in3, "PRN") && isDoneWindows(sliceFrom(input, 3))) {
        return true;
    }
    // Note that the following allows `COM0`, even though `LPT0` is not allowed.
    // Justification for this asymmetry is merely to do exactly the same as Git does.
    if (eqIgnoreAsciiCase(in3, "COM")
        && input.len >= 4
        && input[3] >= '1'
        && input[3] <= '9'
        && isDoneWindows(sliceFrom(input, 4)))
    {
        return true;
    }
    if (eqIgnoreAsciiCase(in3, "LPT")
        && input.len >= 4
        && isAsciiDigit(input[3])
        && isDoneWindows(sliceFrom(input, 4)))
    {
        return true;
    }
    if (eqIgnoreAsciiCase(in3, "CON")) {
        if (isDoneWindows(sliceFrom(input, 3))) return true;
        if (input.len >= 6 && eqIgnoreAsciiCase(input[3..6], "IN$") && isDoneWindows(sliceFrom(input, 6))) {
            return true;
        }
        if (input.len >= 7 && eqIgnoreAsciiCase(input[3..7], "OUT$") && isDoneWindows(sliceFrom(input, 7))) {
            return true;
        }
    }
    return false;
}

fn checkWinDevicesAndIllegalCharacters(input: []const u8): PathComponentError? {
    if (isWinDevice(input)) {
        return PathComponentError.fromKind(PathComponentErrorKind.WindowsReservedName);
    }
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b < 0x20 || b == ':' || b == '<' || b == '>' || b == '"' || b == '|' || b == '?' || b == '*') {
            return PathComponentError.fromKind(PathComponentErrorKind.WindowsIllegalCharacter);
        }
        i += 1;
    }
    if (input.len > 0 && (input[input.len - 1] == '.' || input[input.len - 1] == ' ')) {
        return PathComponentError.fromKind(PathComponentErrorKind.WindowsIllegalCharacter);
    }
    return null;
}

fn isSymlinkMode(mode: PathComponentMode?): bool {
    if (mode == null) return false;
    return mode.? == PathComponentMode.Symlink;
}

/// Assure the given `input` resembles a valid name for a tree or blob, and in that sense, a path component.
/// `mode` indicates the kind of `input` and it should be `PathComponentMode.Symlink` if `input` is a symlink leaf.
///
/// `input` must not make it possible to exit the repository, or to specify absolute paths.
/// Mirrors `gix_validate::path::component()`.
pub fn pathComponent(
    input: []const u8,
    mode: PathComponentMode?,
    options: PathComponentOptions,
): PathComponentResult {
    if (input.len == 0) {
        return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.Empty));
    }
    if ((input.len == 1 && input[0] == '.') || (input.len == 2 && input[0] == '.' && input[1] == '.')) {
        return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.Relative));
    }

    if (options.protect_windows) {
        if (containsBytePath(input, '/') || containsBytePath(input, '\\')) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.PathSeparator));
        }
        // Check if 2nd UTF-8 char is ':'
        const first = decodeUtf8At(input, 0);
        if (first.width < input.len) {
            const second = decodeUtf8At(input, first.width);
            if (second.cp == @as(u32, ':')) {
                return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.WindowsPathPrefix));
            }
        }
    } else if (containsBytePath(input, '/')) {
        return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.PathSeparator));
    }

    if (options.protect_hfs) {
        if (isDotHfs(input, "git")) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.DotGitDir));
        }
        if (isSymlinkMode(mode) && isDotHfs(input, "gitmodules")) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.SymlinkedGitModules));
        }
    }

    if (options.protect_ntfs) {
        if (isDotGitNtfs(input)) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.DotGitDir));
        }
        if (isSymlinkMode(mode) && isDotNtfs(input, "gitmodules", "gi7eba")) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.SymlinkedGitModules));
        }
        if (options.protect_windows) {
            const win_err = checkWinDevicesAndIllegalCharacters(input);
            if (win_err != null) {
                return PathComponentResult.fromErr(win_err.?);
            }
        }
    }

    if (!options.protect_hfs && !options.protect_ntfs) {
        if (eqIgnoreAsciiCase(input, ".git")) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.DotGitDir));
        }
        if (isSymlinkMode(mode) && eqIgnoreAsciiCase(input, ".gitmodules")) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.SymlinkedGitModules));
        }
    }

    return PathComponentResult.fromOk(input);
}

/// Return `true` if the path component at `input` looks like a Windows device, like `CON`
/// or `LPT1` (case-insensitively).
///
/// This is relevant only on Windows, where one may be tricked into reading or writing to such devices.
/// When reading from `CON`, a console-program may block until the user provided input.
/// Mirrors `gix_validate::path::component_is_windows_device()`.
pub fn componentIsWindowsDevice(input: []const u8): bool {
    return isWinDevice(input);
}
