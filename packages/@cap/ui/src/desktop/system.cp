// Origin: Ported from _ref/blood/pkg/ui/desktop/system.blood, _ref/blood/pkg/ui/desktop/cred.blood, _ref/blood/pkg/ui/desktop/cred_darwin.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// System theme/dark-mode/reduced-motion observer (`SystemPrefsObserver`), live desktop host ABI
// adapter (`DesktopHostVTable` / `LiveDesktopHost`), and secure credential store contract
// (`CredStoreVTable`, `LiveKeychainCredStore`, and zeroizing `MemoryCredStore`). Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { ThemeKind, isFiniteF32 } from "../gpu/abi.cp";
import { MotionPref } from "../motion/track.cp";
import {
    DesktopError, MAX_CLIPBOARD_FILES_BYTES, MAX_CLIPBOARD_PNG_BYTES, MAX_INPUT_BYTES,
    MAX_RESULT_BYTES, Notification, OpenFileOptions, OwnedStringList, SaveFileOptions,
    decodeNulPaths, decodeSingleUtf8, encodeExtensions, encodeNulPaths,
    validateClipboardFiles, validateClipboardPng, validateDockBadge, validateNotification,
    validateNotificationIdentifier, validateOpenOptions, validateOpenUrl, validateRevealPath,
    validateSaveOptions,
} from "./desktop.cp";

// System Appearance, Dark Mode & Reduced-Motion Observer
/// High-level OS appearance mode observed from desktop system settings.
pub enum SystemAppearance: u8 {
    Dark = 0,
    Light = 1,
    HighContrastDark = 2,
    HighContrastLight = 3,
    fn themeKind(): ThemeKind {
        return if (_ == SystemAppearance.Light || _ == SystemAppearance.HighContrastLight) ThemeKind.Light else ThemeKind.Dark;
    }
    fn isDark(): bool { return _ == SystemAppearance.Dark || _ == SystemAppearance.HighContrastDark; }
    fn isHighContrast(): bool { return _ == SystemAppearance.HighContrastDark || _ == SystemAppearance.HighContrastLight; }
    fn eql(other: SystemAppearance): bool { return _ == other; }
}
/// Snapshot of desktop OS visual, motion, contrast, accent, scale, and locale preferences.
pub struct SystemPrefs {
    appearance: SystemAppearance = SystemAppearance.Dark,
    reduced_motion: bool = false,
    reduced_transparency: bool = false,
    high_contrast: bool = false,
    accent_rgb: u32 = 0x0A84FF,
    ui_scale: f32 = 1.0,
    locale_buf: [16]u8 = [0; 16],
    locale_len: u8 = 0,
    static fn darkDefault(): SystemPrefs {
        let p = SystemPrefs{};
        p.setLocale("en-US");
        return p;
    }
    static fn lightDefault(): SystemPrefs {
        let p = SystemPrefs{ appearance: SystemAppearance.Light, accent_rgb: 0x007AFF };
        p.setLocale("en-US");
        return p;
    }
    fn setLocale(*_, tag: []const u8) {
        const n: usize = if (tag.len > 16) 16 else tag.len;
        let i: usize = 0;
        while (i < n) : (i += 1) { _.locale_buf[i] = tag[i]; }
        while (i < 16) : (i += 1) { _.locale_buf[i] = 0; } _.locale_len = n as u8;
    }
    fn locale(): []const u8 {
        const n: usize = if ((_.locale_len as usize) > 16) 16 else (_.locale_len as usize);
        return _.locale_buf[0..n];
    }
    fn theme(): ThemeKind { return _.appearance.themeKind(); }
    fn isDarkMode(): bool { return _.appearance.isDark(); }
    fn motionPref(): MotionPref { return if (_.reduced_motion) MotionPref.Reduced else MotionPref.Full; }
    fn effectiveScale(): f32 {
        return if (isFiniteF32(_.ui_scale) && _.ui_scale > 0.25 && _.ui_scale <= 8.0) _.ui_scale else 1.0;
    }
    fn eql(other: SystemPrefs): bool {
        if (_.appearance != other.appearance) return false;
        if (_.reduced_motion != other.reduced_motion) return false;
        if (_.reduced_transparency != other.reduced_transparency) return false;
        if (_.high_contrast != other.high_contrast) return false;
        if (_.accent_rgb != other.accent_rgb) return false;
        if (_.effectiveScale() != other.effectiveScale()) return false;
        return std.mem.eql(u8, _.locale(), other.locale());
    }
}
/// Bitmask diff describing which system preference dimensions changed between two snapshots.
pub struct SystemPrefsDiff {
    theme_changed: bool = false,
    appearance_changed: bool = false,
    motion_changed: bool = false,
    contrast_changed: bool = false,
    transparency_changed: bool = false,
    accent_changed: bool = false,
    scale_changed: bool = false,
    locale_changed: bool = false,
    static fn compute(prev: SystemPrefs, next: SystemPrefs): SystemPrefsDiff {
        return SystemPrefsDiff{
            theme_changed: prev.theme() != next.theme(),
            appearance_changed: prev.appearance != next.appearance,
            motion_changed: prev.reduced_motion != next.reduced_motion,
            contrast_changed: prev.high_contrast != next.high_contrast,
            transparency_changed: prev.reduced_transparency != next.reduced_transparency,
            accent_changed: prev.accent_rgb != next.accent_rgb,
            scale_changed: prev.effectiveScale() != next.effectiveScale(),
            locale_changed: !std.mem.eql(u8, prev.locale(), next.locale()),
        };
    }
    fn anyChanged(): bool {
        return _.theme_changed || _.appearance_changed || _.motion_changed || _.contrast_changed
            || _.transparency_changed || _.accent_changed || _.scale_changed || _.locale_changed;
    }
}
/// Observer callback invoked when desktop system preferences change.
pub type SystemPrefsCallbackFn = fn (u64, SystemPrefs, SystemPrefsDiff) void;
/// One registered subscriber slot inside `SystemPrefsObserver`.
pub struct SystemPrefsListener {
    id: u32 = 0,
    tag: u64 = 0,
    cb: SystemPrefsCallbackFn,
    active: bool = true,
}
/// Queued preference change event recorded for pull-based app runners.
pub struct SystemPrefsEvent {
    seq: u64 = 0,
    timestamp_ns: u64 = 0,
    prefs: SystemPrefs = SystemPrefs{},
    diff: SystemPrefsDiff = SystemPrefsDiff{},
}
/// System theme, dark-mode, high-contrast, and reduced-motion preference observer.
/// Supports both push listeners (`subscribe`) and pull-based change queues (`pollEvent`)
/// so multi-window `AppRunner` turns can react deterministically with zero allocations in steady state.
pub struct SystemPrefsObserver {
    current: SystemPrefs = SystemPrefs{},
    listeners: ManagedVec<SystemPrefsListener>,
    pending_events: ManagedVec<SystemPrefsEvent>,
    next_listener_id: u32 = 1,
    change_seq: u64 = 0,
    last_change_ns: u64 = 0,
    static fn init(alloc: std.mem.Allocator, initial: SystemPrefs): SystemPrefsObserver {
        return SystemPrefsObserver{
            current: initial,
            listeners: ManagedVec<SystemPrefsListener>.init(alloc),
            pending_events: ManagedVec<SystemPrefsEvent>.init(alloc),
        };
    }
    fn prefs(): SystemPrefs { return _.current; }
    fn theme(): ThemeKind { return _.current.theme(); }
    fn isDarkMode(): bool { return _.current.isDarkMode(); }
    fn reducedMotion(): bool { return _.current.reduced_motion; }
    fn motionPref(): MotionPref { return _.current.motionPref(); }
    fn changeSeq(): u64 { return _.change_seq; }
    /// Registers a listener callback and returns its unique subscription ID.
    fn subscribe(*_, tag: u64, cb: SystemPrefsCallbackFn): u32 ! RaiiColError {
        const id = _.next_listener_id;
        _.next_listener_id += 1;
        _.listeners.push(SystemPrefsListener{ id: id, tag: tag, cb: cb, active: true })?;
        return id;
    }
    /// Unregisters a previously subscribed listener by ID.
    fn unsubscribe(*_, id: u32): bool {
        let ls = _.listeners.asMutSlice();
        let i: usize = 0;
        while (i < ls.len) : (i += 1) {
            if (ls[i].id == id && ls[i].active) {
                ls[i].active = false;
                return true;
            }
        }
        return false;
    }
    /// Applies a new OS preference snapshot; returns the diff and notifies listeners only when changed.
    fn update(*_, next: SystemPrefs, now_ns: u64): SystemPrefsDiff ! RaiiColError {
        const diff = SystemPrefsDiff.compute(_.current, next);
        if (!diff.anyChanged()) return diff;
        _.current = next;
        _.change_seq += 1;
        _.last_change_ns = now_ns;
        _.pending_events.push(SystemPrefsEvent{
            seq: _.change_seq,
            timestamp_ns: now_ns,
            prefs: next,
            diff: diff,
        })?;
        const ls = _.listeners.asSlice();
        let i: usize = 0;
        while (i < ls.len) : (i += 1) { if (ls[i].active) ls[i].cb(ls[i].tag, next, diff); } return diff;
    }
    /// Convenience helper toggling dark/light appearance while keeping other settings intact.
    fn setDarkMode(*_, dark: bool, now_ns: u64): SystemPrefsDiff ! RaiiColError {
        let next = _.current;
        if (next.high_contrast) {
            next.appearance = if (dark) SystemAppearance.HighContrastDark else SystemAppearance.HighContrastLight;
        } else { next.appearance = if (dark) SystemAppearance.Dark else SystemAppearance.Light; }
        return _.update(next, now_ns);
    }
    /// Convenience helper toggling OS reduced-motion preference.
    fn setReducedMotion(*_, reduced: bool, now_ns: u64): SystemPrefsDiff ! RaiiColError {
        let next = _.current;
        next.reduced_motion = reduced;
        return _.update(next, now_ns);
    }
    /// Pops the oldest queued preference change event (FIFO) for pull-driven loops.
    fn pollEvent(*_): SystemPrefsEvent? { if (_.pending_events.len == 0) return null; return _.pending_events.orderedRemove(0); }
    fn pendingCount(): usize { return _.pending_events.len; }
    fn deinit(*_) { _.listeners.deinit(); _.pending_events.deinit(); }
    ~init() { _.deinit(); }
}

// Live Desktop Host ABI VTable (`system.blood`)

pub const DESKTOP_OK: i32 = 0;
pub const DESKTOP_CANCELLED: i32 = 1;
pub const DESKTOP_ERR_UNSUPPORTED: i32 = -1;
pub const DESKTOP_ERR_INVALID_URL: i32 = -2;
pub const DESKTOP_ERR_INVALID_ARG: i32 = -3;
pub const DESKTOP_ERR_FAILED: i32 = -4;
pub const DESKTOP_ERR_NO_APP: i32 = -5;
pub const DESKTOP_ERR_NO_BUNDLE: i32 = -6;

pub const OPEN_FLAG_FILES: u32 = 1;
pub const OPEN_FLAG_DIRS: u32 = 2;
pub const OPEN_FLAG_MULTI: u32 = 4;
/// Maps a native desktop ABI return code to `DesktopError`.
pub fn desktopStatusToError(code: i32): DesktopError {
    if (code == DESKTOP_ERR_UNSUPPORTED) return DesktopError.Unsupported;
    if (code == DESKTOP_ERR_INVALID_URL) return DesktopError.InvalidUrl;
    if (code == DESKTOP_ERR_INVALID_ARG) return DesktopError.InvalidInput;
    return DesktopError.Failed;
}
/// Native platform C-ABI vtable backing `LiveDesktopHost` (zero `anyopaque`).
pub struct DesktopHostVTable {
    open_files_fn: (fn ([]const u8, []const u8, []const u8, []const u8, u32, *u64, *u64) i32)? = null,
    save_file_fn: (fn ([]const u8, []const u8, []const u8, []const u8, []const u8, *u64, *u64) i32)? = null,
    result_copy_fn: (fn (u64, []u8) u64)? = null,
    result_free_fn: (fn (u64) void)? = null,
    set_dock_badge_fn: (fn (u32, []const u8) i32)? = null,
    open_url_fn: (fn ([]const u8) i32)? = null,
    reveal_file_fn: (fn ([]const u8) i32)? = null,
    notify_fn: (fn ([]const u8, []const u8, u32, []const u8, u32, []const u8) i32)? = null,
    dismiss_notification_fn: (fn ([]const u8) i32)? = null,
    poll_notification_click_fn: (fn (*u64, *u64) i32)? = null,
    clipboard_read_files_fn: (fn (*u64, *u64) i32)? = null,
    clipboard_write_files_fn: (fn ([]const u8) i32)? = null,
    clipboard_read_png_fn: (fn (*u64, *u64) i32)? = null,
    clipboard_write_png_fn: (fn ([]const u8) i32)? = null,
    static fn unsupported(): DesktopHostVTable { return DesktopHostVTable{}; }
}
/// Live platform desktop integration host validating every request before invoking `DesktopHostVTable`.
pub struct LiveDesktopHost {
    alloc: std.mem.Allocator,
    vt: DesktopHostVTable = DesktopHostVTable{},
    static fn init(alloc: std.mem.Allocator, vt: DesktopHostVTable): LiveDesktopHost {
        return LiveDesktopHost{ alloc: alloc, vt: vt };
    }
    fn copyResultBytes(token: u64, n: usize, max_len: usize): OwnedBytes ! DesktopError {
        if (n > max_len) return DesktopError.Failed;
        const copy_fn = _.vt.result_copy_fn ?? return DesktopError.Unsupported;
        let raw = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) raw.~init();
        raw.reserve(n) catch return DesktopError.OutOfMemory;
        let i: usize = 0;
        while (i < n) : (i += 1) { raw.appendByte(0) catch return DesktopError.OutOfMemory; }
        const got = copy_fn(token, raw.asMutSlice());
        if (got != (n as u64)) return DesktopError.Failed;
        ok = true;
        return raw;
    }
    fn freeResult(token: u64) { if (f := _.vt.result_free_fn) f(token); }
    fn openFiles(opts: &OpenFileOptions): OwnedStringList?!DesktopError {
        validateOpenOptions(opts)?;
        let exts = encodeExtensions(_.alloc, &opts.allowed_extensions)?;
        defer exts.~init();
        const f = _.vt.open_files_fn ?? return DesktopError.Unsupported;
        const flags: u32 = (if (opts.can_choose_files) OPEN_FLAG_FILES else 0)
            | (if (opts.can_choose_directories) OPEN_FLAG_DIRS else 0)
            | (if (opts.allows_multiple) OPEN_FLAG_MULTI else 0);
        let token: u64 = 0;
        let n_u64: u64 = 0;
        const rc = f(opts.titleSlice(), opts.promptSlice(), opts.directorySlice(), exts.asSlice(), flags, *token, *n_u64);
        defer _.freeResult(token);
        if (rc == DESKTOP_CANCELLED) return null;
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
        if (n_u64 == 0) return OwnedStringList.init(_.alloc);
        let buf = _.copyResultBytes(token, n_u64 as usize, MAX_RESULT_BYTES)?;
        defer buf.~init();
        return decodeNulPaths(_.alloc, buf.asSlice())?;
    }
    fn saveFile(opts: &SaveFileOptions): OwnedBytes?!DesktopError {
        validateSaveOptions(opts)?;
        let exts = encodeExtensions(_.alloc, &opts.allowed_extensions)?;
        defer exts.~init();
        const f = _.vt.save_file_fn ?? return DesktopError.Unsupported;
        let token: u64 = 0;
        let n_u64: u64 = 0;
        const rc = f(opts.titleSlice(), opts.promptSlice(), opts.directorySlice(), opts.defaultNameSlice(), exts.asSlice(), *token, *n_u64);
        defer _.freeResult(token);
        if (rc == DESKTOP_CANCELLED) return null;
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
        if (n_u64 == 0) return DesktopError.Failed;
        let buf = _.copyResultBytes(token, n_u64 as usize, MAX_RESULT_BYTES)?;
        defer buf.~init();
        return decodeSingleUtf8(_.alloc, buf.asSlice())?;
    }
    fn setDockBadge(label: ([]const u8)?): void ! DesktopError {
        validateDockBadge(label)?;
        const f = _.vt.set_dock_badge_fn ?? return DesktopError.Unsupported;
        const has_label: u32 = if (label != null) 1 else 0;
        const text: []const u8 = label ?? "";
        const rc = f(has_label, text);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
    }
    fn openUrl(url: []const u8): void ! DesktopError {
        validateOpenUrl(url)?;
        const f = _.vt.open_url_fn ?? return DesktopError.Unsupported;
        const rc = f(url);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
    }
    fn revealFile(path: []const u8): void ! DesktopError {
        validateRevealPath(path)?;
        const f = _.vt.reveal_file_fn ?? return DesktopError.Unsupported;
        const rc = f(path);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
    }
    fn notify(note: &Notification): void ! DesktopError {
        validateNotification(note)?;
        const f = _.vt.notify_fn ?? return DesktopError.Unsupported;
        const rc = f(
            note.titleSlice(), note.bodySlice(),
            if (note.has_subtitle) 1 else 0, note.subtitleSlice(), if (note.has_identifier) 1 else 0, note.identifierSlice(), );
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
    }
    fn dismissNotification(identifier: []const u8): void ! DesktopError {
        validateNotificationIdentifier(identifier)?;
        const f = _.vt.dismiss_notification_fn ?? return DesktopError.Unsupported;
        const rc = f(identifier);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
    }
    fn pollNotificationClick(): OwnedBytes?!DesktopError {
        const f = _.vt.poll_notification_click_fn ?? return DesktopError.Unsupported;
        let token: u64 = 0;
        let n_u64: u64 = 0;
        const rc = f(*token, *n_u64);
        defer _.freeResult(token);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
        if (n_u64 == 0) return null;
        let buf = _.copyResultBytes(token, n_u64 as usize, MAX_INPUT_BYTES)?;
        defer buf.~init();
        return decodeSingleUtf8(_.alloc, buf.asSlice())?;
    }
    fn clipboardReadFiles(): OwnedStringList ! DesktopError {
        const f = _.vt.clipboard_read_files_fn ?? return DesktopError.Unsupported;
        let token: u64 = 0;
        let n_u64: u64 = 0;
        const rc = f(*token, *n_u64);
        defer _.freeResult(token);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
        if (n_u64 == 0) return OwnedStringList.init(_.alloc);
        let buf = _.copyResultBytes(token, n_u64 as usize, MAX_CLIPBOARD_FILES_BYTES)?;
        defer buf.~init();
        return decodeNulPaths(_.alloc, buf.asSlice())?;
    }
    fn clipboardWriteFiles(paths: []const []const u8): void ! DesktopError {
        let encoded = encodeNulPaths(_.alloc, paths)?;
        defer encoded.~init();
        const f = _.vt.clipboard_write_files_fn ?? return DesktopError.Unsupported;
        const rc = f(encoded.asSlice());
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
    }
    fn clipboardReadPng(): OwnedBytes?!DesktopError {
        const f = _.vt.clipboard_read_png_fn ?? return DesktopError.Unsupported;
        let token: u64 = 0;
        let n_u64: u64 = 0;
        const rc = f(*token, *n_u64);
        defer _.freeResult(token);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
        if (n_u64 == 0) return null;
        return _.copyResultBytes(token, n_u64 as usize, MAX_CLIPBOARD_PNG_BYTES)?;
    }
    fn clipboardWritePng(png: []const u8): void ! DesktopError {
        validateClipboardPng(png)?;
        const f = _.vt.clipboard_write_png_fn ?? return DesktopError.Unsupported;
        const rc = f(png);
        if (rc != DESKTOP_OK) return desktopStatusToError(rc);
    }
}

// Secure Credential Store Contract & Zeroizing In-Memory Backend (`cred.blood`, `cred_darwin.blood`)
/// Maximum byte length accepted for a credential `service_name` or `account` key.
pub const MAX_CREDENTIAL_KEY_BYTES: usize = 256;
/// Maximum byte length accepted for a credential secret payload.
pub const MAX_CREDENTIAL_SECRET_BYTES: usize = 65536;

pub const CRED_OK: i32 = 0;
pub const CRED_ERR_NOT_FOUND: i32 = -1;
pub const CRED_ERR_ACCESS_DENIED: i32 = -2;
pub const CRED_ERR_INVALID_KEY: i32 = -3;
pub const CRED_ERR_INVALID_SECRET: i32 = -4;
pub const CRED_ERR_BUFFER_TOO_SMALL: i32 = -5;
pub const CRED_ERR_FAILED: i32 = -6;
/// Failure returned by a `CredStore` operation or credential validator.
pub err CredentialError {
    NotFound,
    InvalidKey,
    InvalidSecret,
    AccessDenied,
    Unsupported,
    Failed,
    OutOfMemory,
}
/// Tag enum mirroring `CredentialError` for deterministic error injection in `MemoryCredStore`.
pub enum CredentialErrorKind: u8 {
    None = 0,
    NotFound = 1,
    InvalidKey = 2,
    InvalidSecret = 3,
    AccessDenied = 4,
    Unsupported = 5,
    Failed = 6,
    fn toError(): CredentialError {
        switch (_) {
            .NotFound => return CredentialError.NotFound,
            .InvalidKey => return CredentialError.InvalidKey,
            .InvalidSecret => return CredentialError.InvalidSecret,
            .AccessDenied => return CredentialError.AccessDenied,
            .Unsupported => return CredentialError.Unsupported,
            .Failed => return CredentialError.Failed,
            .None => return CredentialError.Failed,
        }
    }
}

fn validateCredentialKeyPart(value: []const u8): void ! CredentialError {
    if (value.len == 0 || value.len > MAX_CREDENTIAL_KEY_BYTES) return CredentialError.InvalidKey;
    if (std.mem.indexOfScalar(u8, value, 0) != null) return CredentialError.InvalidKey;
}
/// Validates that `service_name` and `account` are non-empty, `<= MAX_CREDENTIAL_KEY_BYTES`, and NUL-free.
pub fn validateCredentialKey(service_name: []const u8, account: []const u8): void ! CredentialError {
    validateCredentialKeyPart(service_name)?;
    validateCredentialKeyPart(account)?;
}
/// Validates that `secret` is non-empty and `<= MAX_CREDENTIAL_SECRET_BYTES`.
pub fn validateCredentialSecret(secret: []const u8): void ! CredentialError {
    if (secret.len == 0 || secret.len > MAX_CREDENTIAL_SECRET_BYTES) return CredentialError.InvalidSecret;
}
/// Maps Darwin Keychain / native credential ABI status codes to `CredentialError`.
pub fn credStatusToError(code: i32): CredentialError {
    if (code == CRED_ERR_NOT_FOUND) return CredentialError.NotFound;
    if (code == CRED_ERR_ACCESS_DENIED) return CredentialError.AccessDenied;
    if (code == CRED_ERR_INVALID_KEY) return CredentialError.InvalidKey;
    if (code == CRED_ERR_INVALID_SECRET) return CredentialError.InvalidSecret;
    return CredentialError.Failed;
}
/// Explicitly overwrites a secret byte slice in place with zeros before deallocation.
pub fn zeroizeBytes(buf: []u8) { std.crypto.secureZero(u8, buf); }
/// Native platform credential store vtable (e.g. Darwin Security.framework Keychain).
pub struct CredStoreVTable {
    cred_get_fn: (fn ([]const u8, []const u8, []u8, *u64) i32)? = null,
    cred_set_fn: (fn ([]const u8, []const u8, []const u8) i32)? = null,
    cred_delete_fn: (fn ([]const u8, []const u8) i32)? = null,
    static fn unsupported(): CredStoreVTable { return CredStoreVTable{}; }
}
/// Live credential store adapter (`cred_darwin.blood`) validating inputs and zeroizing scratch buffers.
pub struct LiveKeychainCredStore {
    alloc: std.mem.Allocator,
    vt: CredStoreVTable = CredStoreVTable{},
    static fn init(alloc: std.mem.Allocator, vt: CredStoreVTable): LiveKeychainCredStore {
        return LiveKeychainCredStore{ alloc: alloc, vt: vt };
    }
    fn get(service_name: []const u8, account: []const u8): OwnedBytes ! CredentialError {
        validateCredentialKey(service_name, account)?;
        const f = _.vt.cred_get_fn ?? return CredentialError.Unsupported;
        let scratch = OwnedBytes.init(_.alloc);
        defer {
            zeroizeBytes(scratch.asMutSlice());
            scratch.~init();
        }
        scratch.reserve(MAX_CREDENTIAL_SECRET_BYTES) catch return CredentialError.OutOfMemory;
        let i: usize = 0;
        while (i < MAX_CREDENTIAL_SECRET_BYTES) : (i += 1) { scratch.appendByte(0) catch return CredentialError.OutOfMemory; }
        let out_len_u64: u64 = 0;
        const rc = f(service_name, account, scratch.asMutSlice(), *out_len_u64);
        if (rc != CRED_OK) return credStatusToError(rc);
        const out_len = out_len_u64 as usize;
        if (out_len == 0 || out_len > MAX_CREDENTIAL_SECRET_BYTES) return CredentialError.Failed;
        let out = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) { zeroizeBytes(out.asMutSlice()); out.~init(); }
        out.appendSlice(scratch.asSlice()[0..out_len]) catch return CredentialError.OutOfMemory;
        ok = true;
        return out;
    }
    fn set(service_name: []const u8, account: []const u8, secret: []const u8): void ! CredentialError {
        validateCredentialKey(service_name, account)?;
        validateCredentialSecret(secret)?;
        const f = _.vt.cred_set_fn ?? return CredentialError.Unsupported;
        const rc = f(service_name, account, secret);
        if (rc != CRED_OK) return credStatusToError(rc);
    }
    fn delete(service_name: []const u8, account: []const u8): void ! CredentialError {
        validateCredentialKey(service_name, account)?;
        const f = _.vt.cred_delete_fn ?? return CredentialError.Unsupported;
        const rc = f(service_name, account);
        if (rc != CRED_OK) return credStatusToError(rc);
    }
}

struct CredEntry {
    service_name: OwnedBytes,
    account: OwnedBytes,
    secret: OwnedBytes,
    fn deinitZeroized(*_) {
        zeroizeBytes(_.secret.asMutSlice());
        _.service_name.deinit();
        _.account.deinit();
        _.secret.deinit();
    }
}
/// Deterministic in-memory credential store (`CredentialHost.Memory` + `MemoryCredentialCtrl`).
/// Validates keys and secrets before checking injected errors or mutating state, and explicitly
/// zeroizes every overwritten, deleted, reset, or dropped secret buffer in place.
pub struct MemoryCredStore {
    alloc: std.mem.Allocator,
    entries: ManagedVec<CredEntry>,
    next_error: CredentialErrorKind = CredentialErrorKind.None,
    zeroized_count: u64 = 0,
    static fn init(alloc: std.mem.Allocator): MemoryCredStore {
        return MemoryCredStore{ alloc: alloc, entries: ManagedVec<CredEntry>.init(alloc), };
    }
    fn findIndex(service_name: []const u8, account: []const u8): usize? {
        const es = _.entries.asSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (std.mem.eql(u8, es[i].service_name.asSlice(), service_name)
                && std.mem.eql(u8, es[i].account.asSlice(), account))
            { return i; }
        }
        return null;
    }
    fn takeInjectedError(*_): CredentialErrorKind {
        const e = _.next_error;
        _.next_error = CredentialErrorKind.None;
        return e;
    }
    fn setNextError(*_, err_kind: CredentialErrorKind) { _.next_error = err_kind; }
    fn count(): usize { return _.entries.len; }
    fn contains(service_name: []const u8, account: []const u8): bool { return _.findIndex(service_name, account) != null; }
    fn zeroizedCount(): u64 { return _.zeroized_count; }
    fn get(*_, service_name: []const u8, account: []const u8): OwnedBytes ! CredentialError {
        validateCredentialKey(service_name, account)?;
        const inj = _.takeInjectedError();
        if (inj != CredentialErrorKind.None) return inj.toError();
        const idx = _.findIndex(service_name, account) ?? return CredentialError.NotFound;
        let out = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) { zeroizeBytes(out.asMutSlice()); out.~init(); }
        out.appendSlice(_.entries.buf[idx].secret.asSlice()) catch return CredentialError.OutOfMemory;
        ok = true;
        return out;
    }
    fn set(*_, service_name: []const u8, account: []const u8, secret: []const u8): void ! CredentialError {
        validateCredentialKey(service_name, account)?;
        validateCredentialSecret(secret)?;
        const inj = _.takeInjectedError();
        if (inj != CredentialErrorKind.None) return inj.toError();
        if (idx := _.findIndex(service_name, account)) {
            let sec_copy = OwnedBytes.init(_.alloc);
            let sec_ok = false;
            defer if (!sec_ok) { zeroizeBytes(sec_copy.asMutSlice()); sec_copy.~init(); }
            sec_copy.appendSlice(secret) catch return CredentialError.OutOfMemory;
            zeroizeBytes(_.entries.buf[idx].secret.asMutSlice());
            _.entries.buf[idx].secret.deinit();
            _.zeroized_count += 1;
            _.entries.buf[idx].secret = move sec_copy;
            sec_ok = true;
            return;
        }
        let sec_copy = OwnedBytes.init(_.alloc);
        let sec_ok = false;
        defer if (!sec_ok) { zeroizeBytes(sec_copy.asMutSlice()); sec_copy.~init(); }
        sec_copy.appendSlice(secret) catch return CredentialError.OutOfMemory;
        let svc_copy = OwnedBytes.init(_.alloc);
        let svc_ok = false;
        defer if (!svc_ok) svc_copy.~init();
        svc_copy.appendSlice(service_name) catch return CredentialError.OutOfMemory;
        let acct_copy = OwnedBytes.init(_.alloc);
        let acct_ok = false;
        defer if (!acct_ok) acct_copy.~init();
        acct_copy.appendSlice(account) catch return CredentialError.OutOfMemory;
        _.entries.reserve(1) catch return CredentialError.OutOfMemory;
        _.entries.appendAssumeCapacity(CredEntry{
            service_name: move svc_copy,
            account: move acct_copy,
            secret: move sec_copy,
        });
        svc_ok = true;
        acct_ok = true;
        sec_ok = true;
    }
    fn delete(*_, service_name: []const u8, account: []const u8): void ! CredentialError {
        validateCredentialKey(service_name, account)?;
        const inj = _.takeInjectedError();
        if (inj != CredentialErrorKind.None) return inj.toError();
        const idx = _.findIndex(service_name, account) ?? return CredentialError.NotFound;
        _.entries.buf[idx].deinitZeroized();
        _.zeroized_count += 1;
        * = _.entries.swapRemove(idx);
    }
    fn reset(*_) {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            _.entries.buf[i].deinitZeroized();
            _.zeroized_count += 1;
        }
        _.entries.clearRetainingCapacity();
        _.next_error = CredentialErrorKind.None;
    }
    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            _.entries.buf[i].deinitZeroized();
            _.zeroized_count += 1;
        }
        _.entries.deinit();
    }
    ~init() { _.deinit(); }
}
/// Alias matching the prompt's `CredStore` naming convention for the in-memory test backend.
pub type CredStore = MemoryCredStore;
