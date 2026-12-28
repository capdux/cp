// Origin: Ported from _ref/blood/pkg/ui/desktop/desktop.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Desktop integration contracts, limits, strict input/URL/path/clipboard validators,
// NUL-delimited path codecs, and unified RAII ClipboardData abstraction. Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { isValidUtf8 } from "cap:unicode";

// Constants & Error Model (`desktop.blood`)
/// Maximum byte length accepted for an individual text or path argument sent across FFI.
pub const MAX_INPUT_BYTES: usize = 1048576;
/// Maximum byte length accepted by `openUrl`.
pub const MAX_URL_BYTES: usize = 65536;
/// Maximum aggregate encoded byte length (including NUL separators) for clipboard file lists.
pub const MAX_CLIPBOARD_FILES_BYTES: usize = 16777216;
/// Maximum byte length accepted for clipboard PNG payloads (64 MiB).
pub const MAX_CLIPBOARD_PNG_BYTES: usize = 67108864;
/// Maximum byte length accepted for plain UTF-8 clipboard text (16 MiB).
pub const MAX_CLIPBOARD_TEXT_BYTES: usize = 16777216;
/// Maximum queued clicked notification identifiers kept before dropping the oldest entry.
pub const MAX_NOTIFICATION_CLICKS: usize = 64;
/// Maximum decoded dialog/clipboard result payload bytes (16 MiB).
pub const MAX_RESULT_BYTES: usize = 16777216;
/// Desktop operation error set matching `ui.desktop.Error` plus allocation failure.
pub err DesktopError {
    Unsupported,
    InvalidUrl,
    InvalidInput,
    Failed,
    OutOfMemory,
}
/// Classification enum mirroring `DesktopError` for storing injected test errors and diagnostics.
pub enum DesktopErrorKind: u8 {
    None = 0,
    Unsupported = 1,
    InvalidUrl = 2,
    InvalidInput = 3,
    Failed = 4,
    OutOfMemory = 5,
    fn toError(): DesktopError {
        switch (_) {
            .Unsupported => return DesktopError.Unsupported,
            .InvalidUrl => return DesktopError.InvalidUrl,
            .InvalidInput => return DesktopError.InvalidInput,
            .Failed => return DesktopError.Failed,
            .OutOfMemory => return DesktopError.OutOfMemory,
            .None => return DesktopError.Failed,
        }
    }
    fn eql(other: DesktopErrorKind): bool { return _ == other; }
}
/// Structured diagnostic error record carrying error kind and a bounded message slice.
pub struct DesktopErrorInfo {
    kind: DesktopErrorKind = DesktopErrorKind.None,
    message: OwnedBytes,
    static fn init(alloc: std.mem.Allocator): DesktopErrorInfo {
        return DesktopErrorInfo{ kind: DesktopErrorKind.None, message: OwnedBytes.init(alloc), };
    }
    static fn fromSlice(alloc: std.mem.Allocator, kind: DesktopErrorKind, msg: []const u8): DesktopErrorInfo ! DesktopError {
        let info = DesktopErrorInfo.init(alloc);
        let ok = false;
        defer if (!ok) info.~init();
        info.kind = kind;
        if (msg.len > 0) { info.message.appendSlice(msg) catch return DesktopError.OutOfMemory; } ok = true;
        return info;
    }
    fn clone(alloc: std.mem.Allocator): DesktopErrorInfo ! DesktopError {
        return DesktopErrorInfo.fromSlice(alloc, _.kind, _.message.asSlice());
    }
    fn text(): []const u8 { return _.message.asSlice(); }
    fn deinit(*_) { _.message.deinit(); _.kind = DesktopErrorKind.None; }
    ~init() { _.deinit(); }
}

// Owned String List Helper (Zero-Leak RAII)
/// Owned list of UTF-8 byte slices packed inside a single `OwnedBytes` arena with `(off, len)` spans.
pub struct OwnedStringSpan {
    off: usize = 0,
    len: usize = 0,
}
/// Zero-leak RAII list of strings used by file dialogs, extension filters, and clipboard file URLs.
pub struct OwnedStringList {
    bytes: OwnedBytes,
    spans: ManagedVec<OwnedStringSpan>,
    static fn init(alloc: std.mem.Allocator): OwnedStringList {
        return OwnedStringList{ bytes: OwnedBytes.init(alloc), spans: ManagedVec<OwnedStringSpan>.init(alloc), };
    }
    static fn fromSlices(alloc: std.mem.Allocator, items: []const []const u8): OwnedStringList ! DesktopError {
        let out = OwnedStringList.init(alloc);
        let ok = false;
        defer if (!ok) out.~init();
        let i: usize = 0;
        while (i < items.len) : (i += 1) { out.push(items[i])?; } ok = true;
        return out;
    }
    fn len(): usize { return _.spans.len; }
    fn isEmpty(): bool { return _.spans.len == 0; }
    fn push(*_, s: []const u8): void ! DesktopError {
        const off = _.bytes.len;
        _.bytes.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.spans.push(OwnedStringSpan{ off: off, len: s.len }) catch return DesktopError.OutOfMemory;
    }
    fn at(idx: usize): []const u8 {
        if (idx >= _.spans.len) return "";
        const sp = _.spans.buf[idx];
        const raw = _.bytes.asSlice();
        if (sp.off > raw.len || sp.len > raw.len - sp.off) return "";
        return raw[sp.off .. sp.off + sp.len];
    }
    fn clearRetainingCapacity(*_) { _.bytes.clearRetainingCapacity(); _.spans.clearRetainingCapacity(); }
    fn clone(alloc: std.mem.Allocator): OwnedStringList ! DesktopError {
        let out = OwnedStringList.init(alloc);
        let ok = false;
        defer if (!ok) out.~init();
        if (_.bytes.len > 0) { out.bytes.appendSlice(_.bytes.asSlice()) catch return DesktopError.OutOfMemory; }
        if (_.spans.len > 0) { out.spans.appendSlice(_.spans.asSlice()) catch return DesktopError.OutOfMemory; } ok = true;
        return out;
    }
    fn eql(other: &OwnedStringList): bool {
        if (_.spans.len != other.spans.len) return false;
        let i: usize = 0;
        while (i < _.spans.len) : (i += 1) { if (!std.mem.eql(u8, _.at(i), other.at(i))) return false; } return true;
    }
    fn deinit(*_) { _.bytes.deinit(); _.spans.deinit(); }
    ~init() { _.deinit(); }
}

// Dialog & Notification Options (`OpenFileOptions`, `SaveFileOptions`, `Notification`)
/// Options for `openFiles`.
pub struct OpenFileOptions {
    title: OwnedBytes,
    has_title: bool = false,
    prompt: OwnedBytes,
    has_prompt: bool = false,
    directory: OwnedBytes,
    has_directory: bool = false,
    can_choose_files: bool = true,
    can_choose_directories: bool = false,
    allows_multiple: bool = false,
    allowed_extensions: OwnedStringList,
    static fn init(alloc: std.mem.Allocator): OpenFileOptions {
        return OpenFileOptions{
            title: OwnedBytes.init(alloc),
            prompt: OwnedBytes.init(alloc),
            directory: OwnedBytes.init(alloc),
            allowed_extensions: OwnedStringList.init(alloc),
        };
    }
    fn setTitle(*_, s: []const u8): void ! DesktopError {
        _.title.clearRetainingCapacity();
        _.title.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_title = true;
    }
    fn setPrompt(*_, s: []const u8): void ! DesktopError {
        _.prompt.clearRetainingCapacity();
        _.prompt.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_prompt = true;
    }
    fn setDirectory(*_, s: []const u8): void ! DesktopError {
        _.directory.clearRetainingCapacity();
        _.directory.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_directory = true;
    }
    fn addExtension(*_, ext: []const u8): void ! DesktopError { _.allowed_extensions.push(ext)?; }
    fn titleSlice(): []const u8 { return if (_.has_title) _.title.asSlice() else ""; }
    fn promptSlice(): []const u8 { return if (_.has_prompt) _.prompt.asSlice() else ""; }
    fn directorySlice(): []const u8 { return if (_.has_directory) _.directory.asSlice() else ""; }
    fn clone(alloc: std.mem.Allocator): OpenFileOptions ! DesktopError {
        let out = OpenFileOptions.init(alloc);
        let ok = false;
        defer if (!ok) out.~init();
        if (_.has_title) out.setTitle(_.title.asSlice())?;
        if (_.has_prompt) out.setPrompt(_.prompt.asSlice())?;
        if (_.has_directory) out.setDirectory(_.directory.asSlice())?;
        out.can_choose_files = _.can_choose_files;
        out.can_choose_directories = _.can_choose_directories;
        out.allows_multiple = _.allows_multiple;
        let i: usize = 0;
        while (i < _.allowed_extensions.len()) : (i += 1) { out.allowed_extensions.push(_.allowed_extensions.at(i))?; } ok = true;
        return out;
    }
    fn deinit(*_) { _.title.deinit(); _.prompt.deinit(); _.directory.deinit(); _.allowed_extensions.deinit(); }
    ~init() { _.deinit(); }
}
/// Options for `saveFile`.
pub struct SaveFileOptions {
    title: OwnedBytes,
    has_title: bool = false,
    prompt: OwnedBytes,
    has_prompt: bool = false,
    directory: OwnedBytes,
    has_directory: bool = false,
    default_name: OwnedBytes,
    has_default_name: bool = false,
    allowed_extensions: OwnedStringList,
    static fn init(alloc: std.mem.Allocator): SaveFileOptions {
        return SaveFileOptions{
            title: OwnedBytes.init(alloc),
            prompt: OwnedBytes.init(alloc),
            directory: OwnedBytes.init(alloc),
            default_name: OwnedBytes.init(alloc),
            allowed_extensions: OwnedStringList.init(alloc),
        };
    }
    fn setTitle(*_, s: []const u8): void ! DesktopError {
        _.title.clearRetainingCapacity();
        _.title.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_title = true;
    }
    fn setPrompt(*_, s: []const u8): void ! DesktopError {
        _.prompt.clearRetainingCapacity();
        _.prompt.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_prompt = true;
    }
    fn setDirectory(*_, s: []const u8): void ! DesktopError {
        _.directory.clearRetainingCapacity();
        _.directory.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_directory = true;
    }
    fn setDefaultName(*_, s: []const u8): void ! DesktopError {
        _.default_name.clearRetainingCapacity();
        _.default_name.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_default_name = true;
    }
    fn addExtension(*_, ext: []const u8): void ! DesktopError { _.allowed_extensions.push(ext)?; }
    fn titleSlice(): []const u8 { return if (_.has_title) _.title.asSlice() else ""; }
    fn promptSlice(): []const u8 { return if (_.has_prompt) _.prompt.asSlice() else ""; }
    fn directorySlice(): []const u8 { return if (_.has_directory) _.directory.asSlice() else ""; }
    fn defaultNameSlice(): []const u8 { return if (_.has_default_name) _.default_name.asSlice() else ""; }
    fn clone(alloc: std.mem.Allocator): SaveFileOptions ! DesktopError {
        let out = SaveFileOptions.init(alloc);
        let ok = false;
        defer if (!ok) out.~init();
        if (_.has_title) out.setTitle(_.title.asSlice())?;
        if (_.has_prompt) out.setPrompt(_.prompt.asSlice())?;
        if (_.has_directory) out.setDirectory(_.directory.asSlice())?;
        if (_.has_default_name) out.setDefaultName(_.default_name.asSlice())?;
        let i: usize = 0;
        while (i < _.allowed_extensions.len()) : (i += 1) { out.allowed_extensions.push(_.allowed_extensions.at(i))?; } ok = true;
        return out;
    }
    fn deinit(*_) {
        _.title.deinit();
        _.prompt.deinit();
        _.directory.deinit();
        _.default_name.deinit();
        _.allowed_extensions.deinit();
    }
    ~init() { _.deinit(); }
}
/// Content for a local desktop notification.
pub struct Notification {
    title: OwnedBytes,
    body: OwnedBytes,
    subtitle: OwnedBytes,
    has_subtitle: bool = false,
    identifier: OwnedBytes,
    has_identifier: bool = false,
    static fn init(alloc: std.mem.Allocator, title: []const u8, body: []const u8): Notification ! DesktopError {
        let n = Notification{
            title: OwnedBytes.init(alloc),
            body: OwnedBytes.init(alloc),
            subtitle: OwnedBytes.init(alloc),
            identifier: OwnedBytes.init(alloc),
        };
        let ok = false;
        defer if (!ok) n.~init();
        if (title.len > 0) n.title.appendSlice(title) catch return DesktopError.OutOfMemory;
        if (body.len > 0) n.body.appendSlice(body) catch return DesktopError.OutOfMemory;
        ok = true;
        return n;
    }
    fn setSubtitle(*_, s: []const u8): void ! DesktopError {
        _.subtitle.clearRetainingCapacity();
        _.subtitle.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.has_subtitle = true;
    }
    fn setIdentifier(*_, id: []const u8): void ! DesktopError {
        _.identifier.clearRetainingCapacity();
        _.identifier.appendSlice(id) catch return DesktopError.OutOfMemory;
        _.has_identifier = true;
    }
    fn titleSlice(): []const u8 { return _.title.asSlice(); }
    fn bodySlice(): []const u8 { return _.body.asSlice(); }
    fn subtitleSlice(): []const u8 { return if (_.has_subtitle) _.subtitle.asSlice() else ""; }
    fn identifierSlice(): []const u8 { return if (_.has_identifier) _.identifier.asSlice() else ""; }
    fn clone(alloc: std.mem.Allocator): Notification ! DesktopError {
        let out = Notification.init(alloc, _.title.asSlice(), _.body.asSlice())?;
        let ok = false;
        defer if (!ok) out.~init();
        if (_.has_subtitle) out.setSubtitle(_.subtitle.asSlice())?;
        if (_.has_identifier) out.setIdentifier(_.identifier.asSlice())?;
        ok = true;
        return out;
    }
    fn deinit(*_) { _.title.deinit(); _.body.deinit(); _.subtitle.deinit(); _.identifier.deinit(); }
    ~init() { _.deinit(); }
}

// Unified Clipboard Abstraction (Text / Files / PNG — Mutual Exclusion)
/// Active payload flavor currently stored on the desktop clipboard.
pub enum ClipboardKind: u8 {
    Empty = 0,
    Text = 1,
    Files = 2,
    Png = 3,
    fn eql(other: ClipboardKind): bool { return _ == other; }
}
/// Platform-neutral RAII clipboard payload supporting UTF-8 text, file-URL lists, and PNG images.
/// Writing one flavor clears incompatible slots (matching macOS `NSPasteboard.clearContents`).
pub struct ClipboardData {
    kind: ClipboardKind = ClipboardKind.Empty,
    text: OwnedBytes,
    files: OwnedStringList,
    png: OwnedBytes,
    revision: u64 = 0,
    static fn init(alloc: std.mem.Allocator): ClipboardData {
        return ClipboardData{ text: OwnedBytes.init(alloc), files: OwnedStringList.init(alloc), png: OwnedBytes.init(alloc), };
    }
    fn clear(*_) {
        _.kind = ClipboardKind.Empty;
        _.text.clearRetainingCapacity();
        _.files.clearRetainingCapacity();
        _.png.clearRetainingCapacity();
        _.revision += 1;
    }
    fn writeText(*_, s: []const u8): void ! DesktopError {
        if (s.len > MAX_CLIPBOARD_TEXT_BYTES) return DesktopError.InvalidInput;
        if (!isValidUtf8(s)) return DesktopError.InvalidInput;
        _.text.clearRetainingCapacity();
        _.files.clearRetainingCapacity();
        _.png.clearRetainingCapacity();
        if (s.len > 0) _.text.appendSlice(s) catch return DesktopError.OutOfMemory;
        _.kind = if (s.len == 0) ClipboardKind.Empty else ClipboardKind.Text;
        _.revision += 1;
    }
    fn writeFiles(*_, paths: []const []const u8): void ! DesktopError {
        * = validateClipboardFiles(paths)?;
        _.text.clearRetainingCapacity();
        _.files.clearRetainingCapacity();
        _.png.clearRetainingCapacity();
        let i: usize = 0;
        while (i < paths.len) : (i += 1) { _.files.push(paths[i])?; } _.kind = ClipboardKind.Files;
        _.revision += 1;
    }
    fn writePng(*_, png_bytes: []const u8): void ! DesktopError {
        validateClipboardPng(png_bytes)?;
        _.text.clearRetainingCapacity();
        _.files.clearRetainingCapacity();
        _.png.clearRetainingCapacity();
        _.png.appendSlice(png_bytes) catch return DesktopError.OutOfMemory;
        _.kind = ClipboardKind.Png;
        _.revision += 1;
    }
    fn readText(): []const u8 { return if (_.kind == ClipboardKind.Text) _.text.asSlice() else ""; }
    fn readPng(): ([]const u8)? { return if (_.kind == ClipboardKind.Png && _.png.len > 0) _.png.asSlice() else null; }
    fn fileCount(): usize { return if (_.kind == ClipboardKind.Files) _.files.len() else 0; }
    fn fileAt(idx: usize): []const u8 { return if (_.kind == ClipboardKind.Files) _.files.at(idx) else ""; }
    fn deinit(*_) { _.text.deinit(); _.files.deinit(); _.png.deinit(); }
    ~init() { _.deinit(); }
}

// Strict Input, Path, Extension, Clipboard & URL Validators (`desktop.blood`)
/// Rejects embedded NUL bytes and values exceeding `MAX_INPUT_BYTES`.
pub fn validateText(value: []const u8): void ! DesktopError {
    if (value.len > MAX_INPUT_BYTES) return DesktopError.InvalidInput;
    if (std.mem.indexOfScalar(u8, value, 0) != null) return DesktopError.InvalidInput;
}

fn validateOptText(present: bool, value: []const u8): void ! DesktopError { if (present) validateText(value)?; }
/// Validates bare filename extension filters (non-empty, no '.', whitespace, controls, or slashes).
pub fn validateExtensions(exts: &OwnedStringList): void ! DesktopError {
    let total: usize = 0;
    let i: usize = 0;
    while (i < exts.len()) : (i += 1) {
        const ext = exts.at(i);
        if (ext.len == 0) return DesktopError.InvalidInput;
        validateText(ext)?;
        let j: usize = 0;
        while (j < ext.len) : (j += 1) {
            const b = ext[j];
            if (b == '.') return DesktopError.InvalidInput;
            if (b <= ' ' || b == 127) return DesktopError.InvalidInput;
            if (b == '/' || b == '\\') return DesktopError.InvalidInput;
        }
        const sep: usize = if (i > 0) 1 else 0;
        const rem: usize = MAX_INPUT_BYTES - total;
        if (sep > rem || ext.len > rem - sep) return DesktopError.InvalidInput;
        total += sep + ext.len;
    }
}
/// Validates `OpenFileOptions` before dispatching to a host layer.
pub fn validateOpenOptions(opts: &OpenFileOptions): void ! DesktopError {
    if (!opts.can_choose_files && !opts.can_choose_directories) return DesktopError.InvalidInput;
    validateOptText(opts.has_title, opts.title.asSlice())?;
    validateOptText(opts.has_prompt, opts.prompt.asSlice())?;
    validateOptText(opts.has_directory, opts.directory.asSlice())?;
    validateExtensions(&opts.allowed_extensions)?;
}
/// Validates `SaveFileOptions` before dispatching to a host layer.
pub fn validateSaveOptions(opts: &SaveFileOptions): void ! DesktopError {
    validateOptText(opts.has_title, opts.title.asSlice())?;
    validateOptText(opts.has_prompt, opts.prompt.asSlice())?;
    validateOptText(opts.has_directory, opts.directory.asSlice())?;
    validateOptText(opts.has_default_name, opts.default_name.asSlice())?;
    validateExtensions(&opts.allowed_extensions)?;
}
/// Validates an optional dock badge label.
pub fn validateDockBadge(label: ([]const u8)?): void ! DesktopError { if (s := label) validateText(s)?; }
/// Validates a non-empty notification identifier (at most `MAX_INPUT_BYTES`, no NUL, valid UTF-8).
pub fn validateNotificationIdentifier(identifier: []const u8): void ! DesktopError {
    if (identifier.len == 0) return DesktopError.InvalidInput;
    validateText(identifier)?;
    if (!isValidUtf8(identifier)) return DesktopError.InvalidInput;
}
/// Validates a `Notification` payload.
pub fn validateNotification(note: &Notification): void ! DesktopError {
    validateText(note.title.asSlice())?;
    validateText(note.body.asSlice())?;
    validateOptText(note.has_subtitle, note.subtitle.asSlice())?;
    if (note.has_identifier) { validateNotificationIdentifier(note.identifier.asSlice())?; }
}

fn isAsciiAlpha(b: u8): bool { return (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z'); }
/// True for POSIX absolute paths (`/`) or Windows drive-letter paths (`C:\`, `C:/`),
/// rejecting UNC (`\\server\share`) and Windows device prefixes (`\\?\`, `\\.\`).
pub fn isAbsoluteRevealPath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    return path.len >= 3 && isAsciiAlpha(path[0]) && path[1] == ':' && (path[2] == '\\' || path[2] == '/');
}
/// Validates a path for `revealFile`.
pub fn validateRevealPath(path: []const u8): void ! DesktopError {
    if (path.len == 0) return DesktopError.InvalidInput;
    validateText(path)?;
    if (!isValidUtf8(path)) return DesktopError.InvalidInput;
    if (!isAbsoluteRevealPath(path)) return DesktopError.InvalidInput;
}
/// Validates file paths for `clipboardWriteFiles` and returns the NUL-separated encoded byte length.
pub fn validateClipboardFiles(paths: []const []const u8): usize ! DesktopError {
    if (paths.len == 0) return DesktopError.InvalidInput;
    let total: usize = 0;
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        const path = paths[i];
        if (path.len == 0) return DesktopError.InvalidInput;
        validateText(path)?;
        const sep: usize = if (i > 0) 1 else 0;
        const rem: usize = MAX_CLIPBOARD_FILES_BYTES - total;
        if (sep > rem || path.len > rem - sep) return DesktopError.InvalidInput;
        total += sep + path.len;
    }
    return total;
}
/// Validates PNG bytes for `clipboardWritePng`.
pub fn validateClipboardPng(png: []const u8): void ! DesktopError {
    if (png.len == 0) return DesktopError.InvalidInput;
    if (png.len > MAX_CLIPBOARD_PNG_BYTES) return DesktopError.InvalidInput;
}

fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const ca: u8 = if (a[i] >= 'A' && a[i] <= 'Z') (a[i] + 32) else a[i];
        const cb: u8 = if (b[i] >= 'A' && b[i] <= 'Z') (b[i] + 32) else b[i];
        if (ca != cb) return false;
    }
    return true;
}

fn hasInvalidUrlChars(url: []const u8): bool {
    let i: usize = 0;
    while (i < url.len) : (i += 1) {
        const b = url[i];
        // Reject ASCII controls, whitespace, DEL, and backslashes.
        if (b <= 0x20 || b == 0x7F || b == '\\') return true;
        // Reject C1 control characters U+0080..U+009F (UTF-8: 0xC2 0x80..0x9F).
        if (b == 0xC2 && i + 1 < url.len && url[i + 1] >= 0x80 && url[i + 1] <= 0x9F) return true;
    }
    return false;
}
/// Strictly validates a URL for `openUrl`: allows only `https://`, `http://`, and `mailto:`.
/// Rejects empty input, NUL, ASCII whitespace, ASCII/C1 controls, backslashes, missing hosts,
/// empty `mailto:` targets (including `mailto:?`, `mailto:/`, `mailto:#frag`), and other schemes.
pub fn validateOpenUrl(url: []const u8): void ! DesktopError {
    if (url.len == 0 || url.len > MAX_URL_BYTES) return DesktopError.InvalidUrl;
    if (!isValidUtf8(url) || hasInvalidUrlChars(url)) return DesktopError.InvalidUrl;
    const colon = std.mem.indexOfScalar(u8, url, ':') ?? return DesktopError.InvalidUrl;
    if (colon == 0) return DesktopError.InvalidUrl;
    const scheme = url[0..colon];
    if (eqIgnoreAsciiCase(scheme, "https") || eqIgnoreAsciiCase(scheme, "http")) {
        if (url.len < colon + 3 || url[colon + 1] != '/' || url[colon + 2] != '/') { return DesktopError.InvalidUrl; }
        const rest = url[colon + 3 ..];
        if (rest.len == 0) return DesktopError.InvalidUrl;
        // Authority ends at '/', '?', or '#'.
        let auth_end: usize = rest.len;
        let i: usize = 0;
        while (i < rest.len) : (i += 1) {
            if (rest[i] == '/' || rest[i] == '?' || rest[i] == '#') {
                auth_end = i;
                break;
            }
        }
        const authority = rest[0..auth_end];
        if (authority.len == 0) return DesktopError.InvalidUrl;
        // Strip optional RFC 3986 userinfo@ prefix.
        let hostport = authority;
        if (at_pos := std.mem.lastIndexOfScalar(u8, authority, '@')) { hostport = authority[at_pos + 1 ..]; }
        if (hostport.len == 0) return DesktopError.InvalidUrl;
        // Handle IPv6 literal `[::1]` or host[:port].
        if (hostport[0] == '[') {
            const close_br = std.mem.indexOfScalar(u8, hostport, ']') ?? return DesktopError.InvalidUrl;
            if (close_br <= 1) return DesktopError.InvalidUrl;
            if (close_br + 1 < hostport.len) {
                if (hostport[close_br + 1] != ':') return DesktopError.InvalidUrl;
                const port_s = hostport[close_br + 2 ..];
                let pi: usize = 0;
                while (pi < port_s.len) : (pi += 1) { if (port_s[pi] < '0' || port_s[pi] > '9') return DesktopError.InvalidUrl; }
            }
        } else {
            let host = hostport;
            if (pcol := std.mem.indexOfScalar(u8, hostport, ':')) {
                host = hostport[0..pcol];
                const port_s = hostport[pcol + 1 ..];
                let pi: usize = 0;
                while (pi < port_s.len) : (pi += 1) { if (port_s[pi] < '0' || port_s[pi] > '9') return DesktopError.InvalidUrl; }
            }
            if (host.len == 0) return DesktopError.InvalidUrl;
        }
        return;
    }
    if (eqIgnoreAsciiCase(scheme, "mailto")) {
        const after = url[colon + 1 ..];
        if (after.len == 0 || after[0] == '/') return DesktopError.InvalidUrl;
        // Strip fragment starting at '#'.
        const before_frag = if (hpos := std.mem.indexOfScalar(u8, after, '#')) after[0..hpos] else after;
        if (before_frag.len == 0) return DesktopError.InvalidUrl;
        if (qpos := std.mem.indexOfScalar(u8, before_frag, '?')) {
            const recipient = before_frag[0..qpos];
            const query = before_frag[qpos + 1 ..];
            if (recipient.len == 0 && query.len == 0) return DesktopError.InvalidUrl;
        }
        return;
    }
    return DesktopError.InvalidUrl;
}

// Wire Codecs for Extensions & NUL-Delimited Host Paths (`system.blood`)
/// Encodes allowed filename extensions as newline-separated UTF-8 bytes.
pub fn encodeExtensions(alloc: std.mem.Allocator, exts: &OwnedStringList): OwnedBytes ! DesktopError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    let total: usize = 0;
    let i: usize = 0;
    while (i < exts.len()) : (i += 1) {
        const sep: usize = if (i > 0) 1 else 0;
        const elen = exts.at(i).len;
        const rem = MAX_INPUT_BYTES - total;
        if (sep > rem || elen > rem - sep) return DesktopError.InvalidInput;
        total += sep + elen;
    }
    if (total > 0) {
        out.reserve(total) catch return DesktopError.OutOfMemory;
        i = 0;
        while (i < exts.len()) : (i += 1) {
            if (i > 0) out.appendByte('\n') catch return DesktopError.OutOfMemory;
            out.appendSlice(exts.at(i)) catch return DesktopError.OutOfMemory;
        }
        if (!isValidUtf8(out.asSlice())) return DesktopError.InvalidInput;
    }
    ok = true;
    return out;
}
/// Encodes a slice of file paths into a NUL-separated byte buffer.
pub fn encodeNulPaths(alloc: std.mem.Allocator, paths: []const []const u8): OwnedBytes ! DesktopError {
    const total = validateClipboardFiles(paths)?;
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    out.reserve(total) catch return DesktopError.OutOfMemory;
    let i: usize = 0;
    while (i < paths.len) : (i += 1) {
        if (i > 0) out.appendByte(0) catch return DesktopError.OutOfMemory;
        out.appendSlice(paths[i]) catch return DesktopError.OutOfMemory;
    }
    ok = true;
    return out;
}
/// Decodes a NUL-separated UTF-8 path list returned by a desktop host, rejecting empty segments
/// (leading, trailing, or consecutive NUL bytes) and malformed UTF-8.
pub fn decodeNulPaths(alloc: std.mem.Allocator, bytes: []const u8): OwnedStringList ! DesktopError {
    let out = OwnedStringList.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    if (bytes.len == 0) {
        ok = true;
        return out;
    }
    let start: usize = 0;
    while (true) {
        let end: usize = bytes.len;
        if (nul_rel := std.mem.indexOfScalar(u8, bytes[start..], 0)) { end = start + nul_rel; }
        if (end == start) return DesktopError.Failed;
        const seg = bytes[start..end];
        if (!isValidUtf8(seg)) return DesktopError.Failed;
        out.push(seg)?;
        if (end == bytes.len) break;
        start = end + 1;
        if (start == bytes.len) return DesktopError.Failed;
    }
    ok = true;
    return out;
}
/// Decodes a single non-empty UTF-8 string returned by a desktop host, rejecting empty slices,
/// embedded NUL bytes, and invalid UTF-8.
pub fn decodeSingleUtf8(alloc: std.mem.Allocator, bytes: []const u8): OwnedBytes ! DesktopError {
    if (bytes.len == 0) return DesktopError.Failed;
    if (std.mem.indexOfScalar(u8, bytes, 0) != null) return DesktopError.Failed;
    if (!isValidUtf8(bytes)) return DesktopError.Failed;
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    out.appendSlice(bytes) catch return DesktopError.OutOfMemory;
    ok = true;
    return out;
}
