// Origin: Ported from _ref/blood/pkg/ui/desktop/memory.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Deterministic in-memory desktop test double (`MemoryDesktopHost` porting `Host.Memory` +
// `MemoryDesktopCtrl`) and desktop memory pressure monitor (`MemoryLevel`: Normal/Warning/Critical,
// hysteresis thresholds, priority-ordered trim callbacks, and trim telemetry). Pure Safe CP Strict-RAII.
import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    ClipboardData, ClipboardKind, DesktopError, DesktopErrorKind, MAX_NOTIFICATION_CLICKS,
    Notification, OpenFileOptions, OwnedStringList, SaveFileOptions,
    validateClipboardFiles, validateClipboardPng, validateDockBadge, validateNotification,
    validateNotificationIdentifier, validateOpenOptions, validateOpenUrl, validateRevealPath,
    validateSaveOptions,
} from "./desktop.cp";

// Memory Pressure Monitor (`MemoryLevel`, `MemoryPressureMonitor`, Trim Callbacks)
/// OS/process memory pressure severity tier.
pub enum MemoryLevel: u8 {
    Normal = 0,
    Warning = 1,
    Critical = 2,
    fn severity(): u8 { return (@intFromEnum(_)) as u8; }
    fn isElevated(): bool { return _ != MemoryLevel.Normal; }
    fn eql(other: MemoryLevel): bool { return _ == other; }
}
/// Byte thresholds and hysteresis margins governing `MemoryLevel` transitions.
pub struct MemoryBudgetConfig {
    /// Enter `Warning` when resident bytes >= `warning_bytes` (default 256 MiB).
    warning_bytes: u64 = 256 * 1024 * 1024,
    /// Enter `Critical` when resident bytes >= `critical_bytes` (default 512 MiB).
    critical_bytes: u64 = 512 * 1024 * 1024,
    /// Hysteresis band subtracted when recovering downward to prevent thrashing (default 16 MiB).
    hysteresis_bytes: u64 = 16 * 1024 * 1024,
    /// Minimum cooldown (ns) between automatic trim passes at the same pressure level (default 1s).
    trim_cooldown_ns: u64 = 1_000_000_000,
    fn evaluate(current: MemoryLevel, resident_bytes: u64): MemoryLevel {
        const crit = _.critical_bytes;
        const warn = if (_.warning_bytes < crit) _.warning_bytes else crit;
        const hyst = _.hysteresis_bytes;
        if (resident_bytes >= crit) return MemoryLevel.Critical;
        if (current == MemoryLevel.Critical) {
            const crit_exit = if (crit > hyst) (crit - hyst) else 0;
            if (resident_bytes >= crit_exit) return MemoryLevel.Critical;
        }
        if (resident_bytes >= warn) return MemoryLevel.Warning;
        if (current == MemoryLevel.Warning) {
            const warn_exit = if (warn > hyst) (warn - hyst) else 0;
            if (resident_bytes >= warn_exit) return MemoryLevel.Warning;
        }
        return MemoryLevel.Normal;
    }
}
/// Instantaneous process memory measurement fed into `MemoryPressureMonitor`.
pub struct MemorySample {
    resident_bytes: u64 = 0,
    cache_bytes: u64 = 0,
    timestamp_ns: u64 = 0,
}
/// Trim callback signature: `(context_tag, level) -> estimated_bytes_freed`.
pub type TrimCallbackFn = fn (u64, MemoryLevel) u64;
/// Registered cache/slab trim hook inside `MemoryPressureMonitor`.
pub struct TrimRegistration {
    id: u32 = 0,
    tag: u64 = 0,
    priority: u8 = 100,
    min_level: MemoryLevel = MemoryLevel.Warning,
    cb: TrimCallbackFn,
    active: bool = true,
    invocations: u64 = 0,
    total_freed_bytes: u64 = 0,
}
/// Outcome returned by one trim pass (`trimNow` or automatic escalation during `sample`/`signalLevel`).
pub struct TrimReport {
    level: MemoryLevel = MemoryLevel.Normal,
    callbacks_invoked: u32 = 0,
    bytes_freed: u64 = 0,
    level_changed: bool = false,
}
/// Desktop memory pressure monitor tracking `MemoryLevel`, hysteresis, OS pressure signals,
/// and priority-ordered cache trim callbacks (higher `priority` runs first).
pub struct MemoryPressureMonitor {
    config: MemoryBudgetConfig = MemoryBudgetConfig{},
    level: MemoryLevel = MemoryLevel.Normal,
    last_sample: MemorySample = MemorySample{},
    last_trim_ns: u64 = 0,
    total_trims: u64 = 0,
    total_bytes_freed: u64 = 0,
    warning_count: u64 = 0,
    critical_count: u64 = 0,
    next_id: u32 = 1,
    hooks: ManagedVec<TrimRegistration>,
    static fn init(alloc: std.mem.Allocator, config: MemoryBudgetConfig): MemoryPressureMonitor {
        return MemoryPressureMonitor{ config: config, hooks: ManagedVec<TrimRegistration>.init(alloc), };
    }
    fn currentLevel(): MemoryLevel { return _.level; }
    fn totalTrims(): u64 { return _.total_trims; }
    fn totalBytesFreed(): u64 { return _.total_bytes_freed; }
    fn hookCount(): usize {
        let count: usize = 0;
        const hs = _.hooks.asSlice();
        let i: usize = 0;
        while (i < hs.len) : (i += 1) { if (hs[i].active) count += 1; } return count;
    }
    /// Registers a trim callback; higher `priority` executes earlier during pressure trim passes.
    fn registerTrim(*_, tag: u64, priority: u8, min_level: MemoryLevel, cb: TrimCallbackFn): u32 ! RaiiColError {
        const id = _.next_id;
        _.next_id += 1;
        _.hooks.push(TrimRegistration{
            id: id,
            tag: tag,
            priority: priority,
            min_level: min_level,
            cb: cb,
            active: true,
        })?;
        // Maintain descending priority order via insertion step.
        let i: usize = _.hooks.len - 1;
        while (i > 0) : (i -= 1) {
            if (_.hooks.buf[i].priority > _.hooks.buf[i - 1].priority) {
                const tmp = _.hooks.buf[i - 1];
                _.hooks.buf[i - 1] = _.hooks.buf[i];
                _.hooks.buf[i] = tmp;
            } else { break; }
        }
        return id;
    }
    /// Unregisters a trim callback by registration ID.
    fn unregisterTrim(*_, id: u32): bool {
        let hs = _.hooks.asMutSlice();
        let i: usize = 0;
        while (i < hs.len) : (i += 1) {
            if (hs[i].id == id && hs[i].active) {
                hs[i].active = false;
                return true;
            }
        }
        return false;
    }
    /// Runs all active trim callbacks eligible for `level` in descending priority order.
    fn trimNow(*_, level: MemoryLevel, now_ns: u64): TrimReport {
        let rep = TrimReport{ level: level };
        if (level == MemoryLevel.Normal) return rep;
        let hs = _.hooks.asMutSlice();
        let i: usize = 0;
        while (i < hs.len) : (i += 1) {
            if (!hs[i].active) continue;
            if (level.severity() < hs[i].min_level.severity()) continue;
            const freed = hs[i].cb(hs[i].tag, level);
            hs[i].invocations += 1;
            hs[i].total_freed_bytes +|= freed;
            rep.callbacks_invoked += 1;
            rep.bytes_freed +|= freed;
        }
        _.last_trim_ns = now_ns;
        _.total_trims += 1;
        _.total_bytes_freed +|= rep.bytes_freed;
        return rep;
    }
    /// Feeds an explicit OS memory pressure notification (e.g. `DISPATCH_SOURCE_TYPE_MEMORYPRESSURE`
    /// or Linux `psi` / `memcg` event), immediately invoking trim callbacks on `Warning`/`Critical`.
    fn signalLevel(*_, next: MemoryLevel, now_ns: u64): TrimReport {
        const prev = _.level;
        const escalated = next.severity() > prev.severity();
        _.level = next;
        if (next == MemoryLevel.Warning && prev != MemoryLevel.Warning) _.warning_count += 1;
        if (next == MemoryLevel.Critical && prev != MemoryLevel.Critical) _.critical_count += 1;
        const cooldown_elapsed = _.last_trim_ns == 0 || now_ns < _.last_trim_ns
            || (now_ns - _.last_trim_ns) >= _.config.trim_cooldown_ns;
        if (next.isElevated() && (escalated || cooldown_elapsed)) {
            let rep = _.trimNow(next, now_ns);
            rep.level_changed = prev != next;
            return rep;
        }
        return TrimReport{ level: next, level_changed: prev != next };
    }
    /// Evaluates a measured process `MemorySample` against hysteresis thresholds and triggers
    /// trim callbacks when escalating into `Warning`/`Critical` or after cooldown expires.
    fn recordSample(*_, s: MemorySample): TrimReport {
        _.last_sample = s;
        const next = _.config.evaluate(_.level, s.resident_bytes);
        return _.signalLevel(next, s.timestamp_ns);
    }
    fn deinit(*_) { _.hooks.deinit(); }
    ~init() { _.deinit(); }
}

// Deterministic In-Memory Desktop Host (`Host.Memory` + `MemoryDesktopCtrl`)

struct OpenReplySlot {
    has_paths: bool = false,
    paths: OwnedStringList,
    fn deinit(*_) { _.paths.deinit(); }
}

struct SaveReplySlot {
    has_path: bool = false,
    path: OwnedBytes,
    fn deinit(*_) { _.path.deinit(); }
}

struct BadgeEntry {
    has_label: bool = false,
    label: OwnedBytes,
    fn deinit(*_) { _.label.deinit(); }
}
/// Pure, deterministic `Host` test double (`Host.Memory` + `MemoryDesktopCtrl` in `memory.blood`).
/// All operations run the exact same validation rules as `LiveDesktopHost`, never record invalid
/// inputs, support one-shot error injection, and free all buffers with 0 leaks on `~init()`.
pub struct MemoryDesktopHost {
    alloc: std.mem.Allocator,
    open_replies: ManagedVec<OpenReplySlot>,
    save_replies: ManagedVec<SaveReplySlot>,
    next_error: DesktopErrorKind = DesktopErrorKind.None,
    open_calls: ManagedVec<OpenFileOptions>,
    save_calls: ManagedVec<SaveFileOptions>,
    has_current_badge: bool = false,
    current_badge: OwnedBytes,
    badge_history: ManagedVec<BadgeEntry>,
    opened_urls: OwnedStringList,
    revealed_files: OwnedStringList,
    notifications: ManagedVec<Notification>,
    dismissed_notifications: OwnedStringList,
    notification_clicks: ManagedVec<OwnedBytes>,
    clipboard: ClipboardData,
    clipboard_files_history: ManagedVec<OwnedStringList>,
    clipboard_png_history: ManagedVec<OwnedBytes>,
    static fn init(alloc: std.mem.Allocator): MemoryDesktopHost {
        return MemoryDesktopHost{
            alloc: alloc,
            open_replies: ManagedVec<OpenReplySlot>.init(alloc),
            save_replies: ManagedVec<SaveReplySlot>.init(alloc),
            open_calls: ManagedVec<OpenFileOptions>.init(alloc),
            save_calls: ManagedVec<SaveFileOptions>.init(alloc),
            current_badge: OwnedBytes.init(alloc),
            badge_history: ManagedVec<BadgeEntry>.init(alloc),
            opened_urls: OwnedStringList.init(alloc),
            revealed_files: OwnedStringList.init(alloc),
            notifications: ManagedVec<Notification>.init(alloc),
            dismissed_notifications: OwnedStringList.init(alloc),
            notification_clicks: ManagedVec<OwnedBytes>.init(alloc),
            clipboard: ClipboardData.init(alloc),
            clipboard_files_history: ManagedVec<OwnedStringList>.init(alloc),
            clipboard_png_history: ManagedVec<OwnedBytes>.init(alloc),
        };
    }
    fn takeInjectedError(*_): DesktopErrorKind {
        const e = _.next_error;
        _.next_error = DesktopErrorKind.None;
        return e;
    }
    // --- Test Control API (`MemoryDesktopCtrl`) ---
    fn setNextError(*_, err_kind: DesktopErrorKind) { _.next_error = err_kind; }
    fn pushOpenReply(*_, paths: ([]const []const u8)?): void ! DesktopError {
        let list = OwnedStringList.init(_.alloc);
        let ok = false;
        defer if (!ok) list.~init();
        let has = false;
        if (ps := paths) {
            has = true;
            let i: usize = 0;
            while (i < ps.len) : (i += 1) { list.push(ps[i])?; }
        }
        _.open_replies.reserve(1) catch return DesktopError.OutOfMemory;
        _.open_replies.appendAssumeCapacity(OpenReplySlot{ has_paths: has, paths: move list });
        ok = true;
    }
    fn pushSaveReply(*_, path: ([]const u8)?): void ! DesktopError {
        let b = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) b.~init();
        let has = false;
        if (p := path) {
            has = true;
            b.appendSlice(p) catch return DesktopError.OutOfMemory;
        }
        _.save_replies.reserve(1) catch return DesktopError.OutOfMemory;
        _.save_replies.appendAssumeCapacity(SaveReplySlot{ has_path: has, path: move b });
        ok = true;
    }
    fn pushNotificationClick(*_, identifier: []const u8): void ! DesktopError {
        if (_.notification_clicks.len >= MAX_NOTIFICATION_CLICKS) {
            _.notification_clicks.buf[0].deinit();
            * = _.notification_clicks.orderedRemove(0);
        }
        let b = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) b.~init();
        b.appendSlice(identifier) catch return DesktopError.OutOfMemory;
        _.notification_clicks.reserve(1) catch return DesktopError.OutOfMemory;
        _.notification_clicks.appendAssumeCapacity(move b);
        ok = true;
    }
    fn setClipboardText(*_, s: []const u8): void ! DesktopError { _.clipboard.writeText(s)?; }
    fn setClipboardFiles(*_, paths: []const []const u8): void ! DesktopError { _.clipboard.writeFiles(paths)?; }
    fn setClipboardPng(*_, png: ([]const u8)?): void ! DesktopError {
        if (p := png) { _.clipboard.writePng(p)?; } else { _.clipboard.clear(); }
    }
    // --- Inspection Accessors ---
    fn openCallCount(): usize { return _.open_calls.len; }
    fn saveCallCount(): usize { return _.save_calls.len; }
    fn currentBadge(): ([]const u8)? { return if (_.has_current_badge) _.current_badge.asSlice() else null; }
    fn badgeHistoryLen(): usize { return _.badge_history.len; }
    fn openedUrlCount(): usize { return _.opened_urls.len(); }
    fn openedUrlAt(idx: usize): []const u8 { return _.opened_urls.at(idx); }
    fn revealedFileCount(): usize { return _.revealed_files.len(); }
    fn revealedFileAt(idx: usize): []const u8 { return _.revealed_files.at(idx); }
    fn notificationCount(): usize { return _.notifications.len; }
    fn dismissedNotificationCount(): usize { return _.dismissed_notifications.len(); }
    fn clipboardFilesHistoryLen(): usize { return _.clipboard_files_history.len; }
    fn clipboardPngHistoryLen(): usize { return _.clipboard_png_history.len; }
    // --- Desktop Host Operations (`Host`) ---
    fn openFiles(*_, opts: &OpenFileOptions): OwnedStringList?!DesktopError {
        validateOpenOptions(opts)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        let copy = opts.clone(_.alloc)?;
        let ok = false;
        defer if (!ok) copy.~init();
        _.open_calls.reserve(1) catch return DesktopError.OutOfMemory;
        _.open_calls.appendAssumeCapacity(move copy);
        ok = true;
        if (_.open_replies.len == 0) return null;
        let slot = _.open_replies.orderedRemove(0) ?? return null;
        if (!slot.has_paths) {
            slot.deinit();
            return null;
        }
        return move slot.paths;
    }
    fn saveFile(*_, opts: &SaveFileOptions): OwnedBytes?!DesktopError {
        validateSaveOptions(opts)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        let copy = opts.clone(_.alloc)?;
        let ok = false;
        defer if (!ok) copy.~init();
        _.save_calls.reserve(1) catch return DesktopError.OutOfMemory;
        _.save_calls.appendAssumeCapacity(move copy);
        ok = true;
        if (_.save_replies.len == 0) return null;
        let slot = _.save_replies.orderedRemove(0) ?? return null;
        if (!slot.has_path) {
            slot.deinit();
            return null;
        }
        return move slot.path;
    }
    fn setDockBadge(*_, label: ([]const u8)?): void ! DesktopError {
        validateDockBadge(label)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        _.current_badge.clearRetainingCapacity();
        let hist_buf = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) hist_buf.~init();
        let normalized_has = false;
        if (s := label) {
            if (s.len > 0) {
                normalized_has = true;
                _.current_badge.appendSlice(s) catch return DesktopError.OutOfMemory;
                hist_buf.appendSlice(s) catch return DesktopError.OutOfMemory;
            }
        }
        _.has_current_badge = normalized_has;
        _.badge_history.reserve(1) catch return DesktopError.OutOfMemory;
        _.badge_history.appendAssumeCapacity(BadgeEntry{ has_label: normalized_has, label: move hist_buf });
        ok = true;
    }
    fn openUrl(*_, url: []const u8): void ! DesktopError {
        validateOpenUrl(url)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        _.opened_urls.push(url)?;
    }
    fn revealFile(*_, path: []const u8): void ! DesktopError {
        validateRevealPath(path)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        _.revealed_files.push(path)?;
    }
    fn notify(*_, note: &Notification): void ! DesktopError {
        validateNotification(note)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        let copy = note.clone(_.alloc)?;
        let ok = false;
        defer if (!ok) copy.~init();
        _.notifications.reserve(1) catch return DesktopError.OutOfMemory;
        _.notifications.appendAssumeCapacity(move copy);
        ok = true;
    }
    fn dismissNotification(*_, identifier: []const u8): void ! DesktopError {
        validateNotificationIdentifier(identifier)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        let i: usize = _.notifications.len;
        while (i > 0) {
            i -= 1;
            if (_.notifications.buf[i].has_identifier && std.mem.eql(u8, _.notifications.buf[i].identifierSlice(), identifier))
            {
                _.notifications.buf[i].deinit();
                * = _.notifications.orderedRemove(i);
            }
        }
        _.dismissed_notifications.push(identifier)?;
    }
    fn pollNotificationClick(*_): OwnedBytes?!DesktopError {
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        if (_.notification_clicks.len == 0) return null;
        return _.notification_clicks.orderedRemove(0);
    }
    fn clipboardReadText(*_): OwnedBytes ! DesktopError {
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        let out = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) out.~init();
        const txt = _.clipboard.readText();
        if (txt.len > 0) out.appendSlice(txt) catch return DesktopError.OutOfMemory;
        ok = true;
        return out;
    }
    fn clipboardWriteText(*_, text: []const u8): void ! DesktopError {
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        _.clipboard.writeText(text)?;
    }
    fn clipboardReadFiles(*_): OwnedStringList ! DesktopError {
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        if (_.clipboard.kind != ClipboardKind.Files) return OwnedStringList.init(_.alloc);
        return _.clipboard.files.clone(_.alloc);
    }
    fn clipboardWriteFiles(*_, paths: []const []const u8): void ! DesktopError {
        * = validateClipboardFiles(paths)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        _.clipboard.writeFiles(paths)?;
        let hist = OwnedStringList.fromSlices(_.alloc, paths)?;
        let ok = false;
        defer if (!ok) hist.~init();
        _.clipboard_files_history.reserve(1) catch return DesktopError.OutOfMemory;
        _.clipboard_files_history.appendAssumeCapacity(move hist);
        ok = true;
    }
    fn clipboardReadPng(*_): OwnedBytes?!DesktopError {
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        const raw = _.clipboard.readPng() ?? return null;
        let out = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) out.~init();
        out.appendSlice(raw) catch return DesktopError.OutOfMemory;
        ok = true;
        return out;
    }
    fn clipboardWritePng(*_, png: []const u8): void ! DesktopError {
        validateClipboardPng(png)?;
        const inj = _.takeInjectedError();
        if (inj != DesktopErrorKind.None) return inj.toError();
        _.clipboard.writePng(png)?;
        let hist = OwnedBytes.init(_.alloc);
        let ok = false;
        defer if (!ok) hist.~init();
        hist.appendSlice(png) catch return DesktopError.OutOfMemory;
        _.clipboard_png_history.reserve(1) catch return DesktopError.OutOfMemory;
        _.clipboard_png_history.appendAssumeCapacity(move hist);
        ok = true;
    }
    fn clearOwnedLists(*_) {
        let i: usize = 0;
        while (i < _.open_replies.len) : (i += 1) { _.open_replies.buf[i].deinit(); } _.open_replies.clearRetainingCapacity();
        i = 0;
        while (i < _.save_replies.len) : (i += 1) { _.save_replies.buf[i].deinit(); } _.save_replies.clearRetainingCapacity();
        i = 0;
        while (i < _.open_calls.len) : (i += 1) { _.open_calls.buf[i].deinit(); } _.open_calls.clearRetainingCapacity();
        i = 0;
        while (i < _.save_calls.len) : (i += 1) { _.save_calls.buf[i].deinit(); } _.save_calls.clearRetainingCapacity();
        i = 0;
        while (i < _.badge_history.len) : (i += 1) { _.badge_history.buf[i].deinit(); } _.badge_history.clearRetainingCapacity();
        i = 0;
        while (i < _.notifications.len) : (i += 1) { _.notifications.buf[i].deinit(); } _.notifications.clearRetainingCapacity();
        i = 0;
        while (i < _.notification_clicks.len) : (i += 1) { _.notification_clicks.buf[i].deinit(); }
        _.notification_clicks.clearRetainingCapacity();
        i = 0;
        while (i < _.clipboard_files_history.len) : (i += 1) { _.clipboard_files_history.buf[i].deinit(); }
        _.clipboard_files_history.clearRetainingCapacity();
        i = 0;
        while (i < _.clipboard_png_history.len) : (i += 1) { _.clipboard_png_history.buf[i].deinit(); }
        _.clipboard_png_history.clearRetainingCapacity();
    }
    fn reset(*_) {
        _.clearOwnedLists();
        _.next_error = DesktopErrorKind.None;
        _.has_current_badge = false;
        _.current_badge.clearRetainingCapacity();
        _.opened_urls.clearRetainingCapacity();
        _.revealed_files.clearRetainingCapacity();
        _.dismissed_notifications.clearRetainingCapacity();
        _.clipboard.clear();
    }
    fn deinit(*_) {
        _.clearOwnedLists();
        _.open_replies.deinit();
        _.save_replies.deinit();
        _.open_calls.deinit();
        _.save_calls.deinit();
        _.current_badge.deinit();
        _.badge_history.deinit();
        _.opened_urls.deinit();
        _.revealed_files.deinit();
        _.notifications.deinit();
        _.dismissed_notifications.deinit();
        _.notification_clicks.deinit();
        _.clipboard.deinit();
        _.clipboard_files_history.deinit();
        _.clipboard_png_history.deinit();
    }
    ~init() { _.deinit(); }
}
