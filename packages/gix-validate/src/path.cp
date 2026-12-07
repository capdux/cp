// Git path component validation (`gix-validate/src/path.rs`).
const std = @import("std");
import { ClassificationMarker } from "./tag.cp";

/// The error kind returned by `pathComponent()`.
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
pub struct PathComponentError {
    pub kind: PathComponentErrorKind = PathComponentErrorKind.Empty;

    pub static fn fromKind(k: PathComponentErrorKind): PathComponentError {
        return PathComponentError { kind: k };
    }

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

    pub fn classification(): ClassificationMarker {
        return ClassificationMarker.Validation;
    }

    pub fn isValidation(): bool {
        return true;
    }
}

/// Options controlling platform-specific path component protections.
pub struct PathComponentOptions {
    pub protect_windows: bool = true;
    pub protect_hfs: bool = true;
    pub protect_ntfs: bool = true;

    pub static fn defaultOptions(): PathComponentOptions {
        return PathComponentOptions {};
    }

    pub static fn none(): PathComponentOptions {
        return PathComponentOptions {
            protect_windows: false,
            protect_hfs: false,
            protect_ntfs: false,
        };
    }
}

pub enum PathComponentMode {
    Symlink,
}

pub struct PathComponentResult {
    pub ok: bool = false;
    pub value: []const u8 = "";
    pub err: PathComponentError = PathComponentError {};

    pub static fn fromOk(val: []const u8): PathComponentResult {
        return PathComponentResult { ok: true, value: val };
    }

    pub static fn fromErr(e: PathComponentError): PathComponentResult {
        return PathComponentResult { ok: false, err: e };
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

fn decodeUtf8At(input: []const u8, pos: usize): DecodedUtf8 {
    const seq_len = std.unicode.utf8ByteSequenceLength(input[pos]) catch return DecodedUtf8 {};
    if (pos + seq_len > input.len) {
        return DecodedUtf8 {};
    }
    const cp = std.unicode.utf8Decode(input[pos .. pos + seq_len]) catch return DecodedUtf8 {};
    return DecodedUtf8 { cp: @as(u32, cp), width: seq_len };
}

fn isHfsIgnorable(cp: u32): bool {
    return (cp >= 0x200c && cp <= 0x200f)
        || (cp >= 0x202a && cp <= 0x202e)
        || (cp >= 0x206a && cp <= 0x206f)
        || cp == 0xfeff;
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

fn isDotHfs(input: []const u8, search: []const u8): bool {
    let pos: usize = 0;
    const first_cp = nextNonIgnorableHfs(input, &pos);
    if (first_cp == null || first_cp.? != @as(u32, '.')) {
        return false;
    }
    for (ch of search) {
        const next_cp = nextNonIgnorableHfs(input, &pos) orelse return false;
        if (next_cp >= 0x80) {
            return false;
        }
        if (std.ascii.toLower(@as(u8, @intCast(next_cp))) != std.ascii.toLower(ch)) {
            return false;
        }
    }
    return nextNonIgnorableHfs(input, &pos) == null;
}

fn isDoneNtfs(tail: []const u8): bool {
    for (b of tail) {
        if (b == ':') return true;
        if (b != ' ' && b != '.') return false;
    }
    return true;
}

fn isDoneWindows(tail: []const u8): bool {
    const s = std.mem.trimStart(u8, tail, " ");
    return s.len == 0 || s[0] == '.' || s[0] == ':';
}

fn isDotGitNtfs(input: []const u8): bool {
    if (input.len >= 4 && std.ascii.eqlIgnoreCase(input[0..4], ".git")) {
        return isDoneNtfs(input[4..]);
    }
    if (input.len >= 5 && std.ascii.eqlIgnoreCase(input[0..5], "git~1")) {
        return isDoneNtfs(input[5..]);
    }
    return false;
}

fn isDotNtfs(input: []const u8, search: []const u8, short_prefix: []const u8): bool {
    if (input.len > 0 && input[0] == '.') {
        const end_pos = 1 + search.len;
        return input.len >= end_pos && std.ascii.eqlIgnoreCase(input[1..end_pos], search) && isDoneNtfs(input[end_pos..]);
    }
    if (search.len >= 6 && input.len >= 8
        && std.ascii.eqlIgnoreCase(input[0..6], search[0..6])
        && input[6] == '~' && input[7] >= '1' && input[7] <= '4')
    {
        return isDoneNtfs(input[8..]);
    }
    let saw_tilde = false;
    let pos: usize = 0;
    while (pos < 8) {
        if (pos >= input.len) return false;
        const b = input[pos];
        if (saw_tilde) {
            if (!std.ascii.isDigit(b)) return false;
        } else if (b == '~') {
            saw_tilde = true;
            pos += 1;
            if (pos >= input.len || input[pos] < '1' || input[pos] > '9') return false;
        } else {
            if (pos >= 6 || (b & 0x80) == 0x80 || pos >= short_prefix.len) return false;
            if (std.ascii.toLower(b) != std.ascii.toLower(short_prefix[pos])) return false;
        }
        pos += 1;
    }
    return isDoneNtfs(input[pos..]);
}

fn isWinDevice(input: []const u8): bool {
    if (input.len < 3) return false;
    const in3 = input[0..3];
    if ((std.ascii.eqlIgnoreCase(in3, "AUX") || std.ascii.eqlIgnoreCase(in3, "NUL") || std.ascii.eqlIgnoreCase(in3, "PRN"))
        && isDoneWindows(input[3..]))
    {
        return true;
    }
    if (std.ascii.eqlIgnoreCase(in3, "COM") && input.len >= 4 && input[3] >= '1' && input[3] <= '9' && isDoneWindows(input[4..])) {
        return true;
    }
    if (std.ascii.eqlIgnoreCase(in3, "LPT") && input.len >= 4 && std.ascii.isDigit(input[3]) && isDoneWindows(input[4..])) {
        return true;
    }
    if (std.ascii.eqlIgnoreCase(in3, "CON")) {
        if (isDoneWindows(input[3..])) return true;
        if (input.len >= 6 && std.ascii.eqlIgnoreCase(input[3..6], "IN$") && isDoneWindows(input[6..])) return true;
        if (input.len >= 7 && std.ascii.eqlIgnoreCase(input[3..7], "OUT$") && isDoneWindows(input[7..])) return true;
    }
    return false;
}

fn checkWinDevicesAndIllegalCharacters(input: []const u8): PathComponentError? {
    if (isWinDevice(input)) {
        return PathComponentError.fromKind(PathComponentErrorKind.WindowsReservedName);
    }
    for (b of input) {
        if (b < 0x20 || b == ':' || b == '<' || b == '>' || b == '"' || b == '|' || b == '?' || b == '*') {
            return PathComponentError.fromKind(PathComponentErrorKind.WindowsIllegalCharacter);
        }
    }
    if (input.len > 0 && (input[input.len - 1] == '.' || input[input.len - 1] == ' ')) {
        return PathComponentError.fromKind(PathComponentErrorKind.WindowsIllegalCharacter);
    }
    return null;
}

fn isSymlinkMode(mode: PathComponentMode?): bool {
    return mode != null && mode.? == PathComponentMode.Symlink;
}

/// Validate a git tree or blob path component (`gix_validate::path::component`).
pub fn pathComponent(input: []const u8, mode: PathComponentMode?, options: PathComponentOptions): PathComponentResult {
    if (input.len == 0) {
        return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.Empty));
    }
    if (std.mem.eql(u8, input, ".") || std.mem.eql(u8, input, "..")) {
        return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.Relative));
    }

    if (options.protect_windows) {
        if (std.mem.indexOfAny(u8, input, "/\\") != null) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.PathSeparator));
        }
        const first = decodeUtf8At(input, 0);
        if (first.width < input.len && decodeUtf8At(input, first.width).cp == @as(u32, ':')) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.WindowsPathPrefix));
        }
    } else if (std.mem.indexOfScalar(u8, input, '/') != null) {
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
            if (win_err := checkWinDevicesAndIllegalCharacters(input)) {
                return PathComponentResult.fromErr(win_err);
            }
        }
    }

    if (!options.protect_hfs && !options.protect_ntfs) {
        if (std.ascii.eqlIgnoreCase(input, ".git")) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.DotGitDir));
        }
        if (isSymlinkMode(mode) && std.ascii.eqlIgnoreCase(input, ".gitmodules")) {
            return PathComponentResult.fromErr(PathComponentError.fromKind(PathComponentErrorKind.SymlinkedGitModules));
        }
    }

    return PathComponentResult.fromOk(input);
}

/// Return `true` if `input` looks like a Windows reserved device name.
pub fn componentIsWindowsDevice(input: []const u8): bool {
    return isWinDevice(input);
}
