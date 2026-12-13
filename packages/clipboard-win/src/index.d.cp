// Type definitions for CP

export class ErrorCode {
    raw_code: u32,
    fn init(code: u32): ErrorCode;
    fn success(): ErrorCode;
    fn isZero(): bool;
    fn describe(): &[]u8;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export fn standardFormatName(format_id: u32): (&[]u8)?;
export class ClipboardOptions {
    clear_before_set: bool,
    retry_attempts: u32,
    retry_delay_ms: u32,
    fn defaults(): ClipboardOptions;
    fn noClear(): ClipboardOptions;
    fn withRetries(attempts: u32, delay_ms: u32): ClipboardOptions;
}

import { ClipboardError } from "./types.cp";
export fn utf8ToUtf16LeBytes(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn utf16LeBytesToUtf8(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn encodeDropFiles(allocator: std.mem.Allocator, paths: &[]&[]u8): ![]u8;
export fn decodeDropFiles(allocator: std.mem.Allocator, payload: &[]u8): ![][]u8;
export fn dibToBmp(allocator: std.mem.Allocator, dib: &[]u8): ![]u8;
export fn bmpToDib(allocator: std.mem.Allocator, bmp: &[]u8): ![]u8;
export fn normalizeToCrlf(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
import { ClipboardError } from "./types.cp";
export class CfHtmlDocument {
    version: []u8,
    start_html: usize,
    end_html: usize,
    start_fragment: usize,
    end_fragment: usize,
    source_url: ([]u8)?,
    raw_payload: []u8,
    fn htmlSlice(): &[]u8;
    fn fragmentSlice(): &[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseHeaderOffset(line: &[]u8, prefix: &[]u8): usize?;
export fn parseCfHtml(allocator: std.mem.Allocator, payload: &[]u8): !CfHtmlDocument;
export fn encodeCfHtml(allocator: std.mem.Allocator, fragment: &[]u8, source_url: (&[]u8)?): ![]u8;
import { CF_BITMAP, CF_DIB, CF_HDROP, CF_TEXT, CF_UNICODETEXT, ClipboardError, REGISTERED_FORMAT_BASE, REGISTERED_FORMAT_MAX, standardFormatName } from "./types.cp";
export class RegisteredFormatEntry {
    id: u32,
    name: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FormatRegistry {
    entries: std.ArrayList(RegisteredFormatEntry),
    next_id: u32,
    fn init(): FormatRegistry;
    fn registerFormat(_: auto, allocator: std.mem.Allocator, name: &[]u8): !u32;
    fn formatName(format_id: u32): (&[]u8)?;
    fn isRegistered(format_id: u32): bool;
    fn registeredCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn registerHtmlFormat(allocator: std.mem.Allocator, reg: &mut FormatRegistry): !u32;
export fn registerRtfFormat(allocator: std.mem.Allocator, reg: &mut FormatRegistry): !u32;
export fn registerPngFormat(allocator: std.mem.Allocator, reg: &mut FormatRegistry): !u32;
export class FormatSlot {
    format_id: u32,
    data: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isStandardFormat(format_id: u32): bool;
export fn isCustomFormat(format_id: u32): bool;
import { FormatRegistry, FormatSlot, registerHtmlFormat } from "./formats.cp";
import { CfHtmlDocument, encodeCfHtml, parseCfHtml } from "./html.cp";
import { CF_DIB, CF_HDROP, CF_TEXT, CF_UNICODETEXT, ClipboardError, ClipboardOptions } from "./types.cp";
import { bmpToDib, decodeDropFiles, dibToBmp, encodeDropFiles, utf16LeBytesToUtf8, utf8ToUtf16LeBytes } from "./utils.cp";
export class RawClipboard {
    is_open: bool,
    owner_window: usize,
    seq_num: u32,
    slots: std.ArrayList(FormatSlot),
    formats: FormatRegistry,
    fn init(): RawClipboard;
    fn open(_: auto, owner_hwnd: usize): !void;
    fn openWithAttempts(_: auto, owner_hwnd: usize, attempts: u32): !void;
    fn close(_: auto): !void;
    fn empty(_: auto, allocator: std.mem.Allocator): !void;
    fn seqNum(): u32;
    fn countFormats(): usize;
    fn isFormatAvail(format_id: u32): bool;
    fn size(format_id: u32): usize?;
    fn enumFormats(allocator: std.mem.Allocator): ![]u32;
    fn registerFormat(_: auto, allocator: std.mem.Allocator, name: &[]u8): !u32;
    fn formatName(format_id: u32): (&[]u8)?;
    fn setBytes(_: auto, allocator: std.mem.Allocator, format_id: u32, data: &[]u8, opts: ClipboardOptions): !void;
    fn getBytes(allocator: std.mem.Allocator, format_id: u32): ![]u8;
    fn setString(_: auto, allocator: std.mem.Allocator, text: &[]u8, opts: ClipboardOptions): !void;
    fn getString(allocator: std.mem.Allocator): ![]u8;
    fn setFileList(_: auto, allocator: std.mem.Allocator, paths: &[]&[]u8, opts: ClipboardOptions): !void;
    fn getFileList(allocator: std.mem.Allocator): ![][]u8;
    fn setBitmap(_: auto, allocator: std.mem.Allocator, bmp: &[]u8, opts: ClipboardOptions): !void;
    fn getBitmap(allocator: std.mem.Allocator): ![]u8;
    fn setHtml(_: auto, allocator: std.mem.Allocator, fragment: &[]u8, source_url: (&[]u8)?, opts: ClipboardOptions): !u32;
    fn getHtml(_: auto, allocator: std.mem.Allocator): !CfHtmlDocument;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { FormatSlot } from "./formats.cp";
import { RawClipboard } from "./raw.cp";
import { CF_LOCALE, CF_OEMTEXT, CF_TEXT, CF_UNICODETEXT, ClipboardError, ClipboardOptions } from "./types.cp";
export fn getPriorityFormat(clip: &RawClipboard, priority_list: &[]u32): u32?;
export fn getBytesIntoBuffer(clip: &RawClipboard, format_id: u32, dst: []u8): !usize;
export fn setLocaleId(allocator: std.mem.Allocator, clip: &mut RawClipboard, lcid: u32, opts: ClipboardOptions): !void;
export fn getLocaleId(clip: &RawClipboard): !u32;
export fn setAnsiText(allocator: std.mem.Allocator, clip: &mut RawClipboard, text: &[]u8, opts: ClipboardOptions): !void;
export fn setOemText(allocator: std.mem.Allocator, clip: &mut RawClipboard, text: &[]u8, opts: ClipboardOptions): !void;
export fn getAnsiText(allocator: std.mem.Allocator, clip: &RawClipboard): ![]u8;
export fn enumFormatNames(allocator: std.mem.Allocator, clip: &RawClipboard): ![][]u8;
export class ClipboardSnapshot {
    seq_num: u32,
    slots: std.ArrayList(FormatSlot),
    fn capture(allocator: std.mem.Allocator, clip: &RawClipboard): !ClipboardSnapshot;
    fn restore(allocator: std.mem.Allocator, clip: &mut RawClipboard): !void;
    fn formatCount(): usize;
    fn totalBytes(): usize;
    fn hasFormat(format_id: u32): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ClipboardDiff {
    added_formats: usize,
    removed_formats: usize,
    modified_formats: usize,
    unchanged_formats: usize,
    fn hasChanges(): bool;
}

export fn diffSnapshots(before: &ClipboardSnapshot, after: &ClipboardSnapshot): ClipboardDiff;
export fn hasAnyTextFormat(clip: &RawClipboard): bool;
import { ClipboardError } from "./types.cp";
export class GlobalMemBlock {
    flags: u32,
    bytes: []u8,
    lock_count: u32,
    owned_by_system: bool,
    fn alloc(allocator: std.mem.Allocator, flags: u32, byte_len: usize): !GlobalMemBlock;
    fn fromSlice(allocator: std.mem.Allocator, data: &[]u8): !GlobalMemBlock;
    fn lock(_: auto): ![]u8;
    fn unlock(_: auto): !void;
    fn isLocked(): bool;
    fn size(): usize;
    fn transferToSystem(_: auto);
    fn free(_: auto, allocator: std.mem.Allocator);
}

export class WinMessage {
    hwnd: usize,
    message: u32,
    wparam: usize,
    lparam: isize,
    time_ms: u32,
    fn clipboardUpdate(hwnd: usize, time_ms: u32): WinMessage;
    fn quit(hwnd: usize): WinMessage;
    fn isClipboardUpdate(): bool;
    fn isQuit(): bool;
}

export class MessageOnlyWindow {
    hwnd: usize,
    class_name: []u8,
    listener_registered: bool,
    destroyed: bool,
    queue: std.ArrayList(WinMessage),
    fn create(allocator: std.mem.Allocator, hwnd: usize, class_name: &[]u8): !MessageOnlyWindow;
    fn addClipboardFormatListener(_: auto): !void;
    fn removeClipboardFormatListener(_: auto): !void;
    fn postMessage(_: auto, allocator: std.mem.Allocator, msg: WinMessage): !void;
    fn postClipboardUpdate(_: auto, allocator: std.mem.Allocator, time_ms: u32): !void;
    fn postQuit(_: auto, allocator: std.mem.Allocator): !void;
    fn peekMessage(_: auto): WinMessage?;
    fn pendingMessages(): usize;
    fn destroy(_: auto, allocator: std.mem.Allocator);
}

export class RetryPolicy {
    max_attempts: u32,
    base_delay_ms: u32,
    exponential: bool,
    fn fixed(max_attempts: u32, delay_ms: u32): RetryPolicy;
    fn backoff(max_attempts: u32, base_delay_ms: u32): RetryPolicy;
    fn delayForAttempt(attempt: u32): u32;
    fn totalMaxWaitMs(): u64;
}

import { ClipboardError } from "./types.cp";
import { BITMAP_FILE_HEADER_SIZE, BITMAP_INFO_HEADER_MIN_SIZE } from "./utils.cp";
export class BitmapInfoHeader {
    size: u32,
    width: i32,
    height: i32,
    planes: u16,
    bit_count: u16,
    compression: u32,
    size_image: u32,
    x_pels_per_meter: i32,
    y_pels_per_meter: i32,
    clr_used: u32,
    clr_important: u32,
    fn parse(dib: &[]u8): !BitmapInfoHeader;
    fn toBytes(): [BITMAP_INFO_HEADER_MIN_SIZE]u8;
    fn absWidth(): u32;
    fn absHeight(): u32;
    fn isTopDown(): bool;
    fn rowStrideBytes(): usize;
    fn paletteEntryCount(): usize;
    fn pixelDataOffset(): usize;
    fn expectedPixelBytes(): usize;
    fn formatSummary(allocator: std.mem.Allocator): ![]u8;
}

export fn buildBgra32DibFromRgba(allocator: std.mem.Allocator, width: u32, height: u32, rgba: &[]u8): ![]u8;
export fn buildBmpFromRgba(allocator: std.mem.Allocator, width: u32, height: u32, rgba: &[]u8): ![]u8;
export fn validateDibPayload(dib: &[]u8): !BitmapInfoHeader;
import { ClipboardError } from "./types.cp";
export class LocaleInfo {
    lcid: u32,
    tag: &[]u8,
    ansi_codepage: u32,
    fn fromLcid(lcid: u32): LocaleInfo;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export fn isValidRtf(data: &[]u8): bool;
export fn encodeRtfPlainText(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn extractRtfPlainText(allocator: std.mem.Allocator, rtf: &[]u8): ![]u8;
import { RawClipboard } from "./raw.cp";
import { ClipboardError, ClipboardOptions } from "./types.cp";
export class DelayedFormatSlot {
    format_id: u32,
    renderer: DelayedRenderFn?,
    user_ctx: (&mut anyopaque)?,
    rendered: bool,
    render_count: u32,
}

export class DelayedRenderManager {
    slots: std.ArrayList(DelayedFormatSlot),
    fn init(): DelayedRenderManager;
    fn registerDelayed(_: auto, allocator: std.mem.Allocator, format_id: u32, renderer: DelayedRenderFn?, ctx: (&mut anyopaque)?): !void;
    fn handleRenderFormat(_: auto, allocator: std.mem.Allocator, clip: &mut RawClipboard, format_id: u32): !bool;
    fn handleRenderAllFormats(_: auto, allocator: std.mem.Allocator, clip: &mut RawClipboard): !usize;
    fn onDestroyClipboard(_: auto);
    fn pendingCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ClipboardHistory {
    items: std.ArrayList([]u8),
    max_entries: usize,
    fn init(max_entries: usize): ClipboardHistory;
    fn record(_: auto, allocator: std.mem.Allocator, text: &[]u8): !bool;
    fn latest(): (&[]u8)?;
    fn get(index: usize): (&[]u8)?;
    fn len(): usize;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ClipboardAuditEntry {
    op: ClipboardOpKind,
    format_id: u32,
    byte_count: usize,
    seq_num: u32,
    succeeded: bool,
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class ClipboardAuditLog {
    entries: std.ArrayList(ClipboardAuditEntry),
    max_entries: usize,
    fn init(max_entries: usize): ClipboardAuditLog;
    fn append(_: auto, allocator: std.mem.Allocator, entry: ClipboardAuditEntry): !void;
    fn countByOp(op: ClipboardOpKind): usize;
    fn failureCount(): usize;
    fn totalBytesTransferred(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn lastEntry(): ClipboardAuditEntry?;
    fn clear(_: auto);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { RawClipboard } from "./raw.cp";
import { ClipboardError } from "./types.cp";
export class MonitorEvent {
    previous_seq: u32,
    current_seq: u32,
    format_count: usize,
    fn delta(): u32;
}

export class Monitor {
    last_seq: u32,
    active: bool,
    events_seen: u64,
    history: std.ArrayList(MonitorEvent),
    fn init(clip: &RawClipboard): Monitor;
    fn pollChange(_: auto, allocator: std.mem.Allocator, clip: &RawClipboard): !MonitorEvent?;
    fn shutdown(_: auto);
    fn isActive(): bool;
    fn totalEvents(): u64;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { CfHtmlDocument } from "./html.cp";
import { RawClipboard } from "./raw.cp";
import { ClipboardOptions } from "./types.cp";
export class Clipboard {
    raw: &mut RawClipboard,
    closed: bool,
    fn new(raw: &mut RawClipboard): !Clipboard;
    fn newAttempts(raw: &mut RawClipboard, attempts: u32): !Clipboard;
    fn empty(_: auto, allocator: std.mem.Allocator): !void;
    fn setString(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn getString(allocator: std.mem.Allocator): ![]u8;
    fn setBytes(_: auto, allocator: std.mem.Allocator, format_id: u32, data: &[]u8): !void;
    fn getBytes(allocator: std.mem.Allocator, format_id: u32): ![]u8;
    fn setFileList(_: auto, allocator: std.mem.Allocator, paths: &[]&[]u8): !void;
    fn getFileList(allocator: std.mem.Allocator): ![][]u8;
    fn setBitmap(_: auto, allocator: std.mem.Allocator, bmp: &[]u8): !void;
    fn getBitmap(allocator: std.mem.Allocator): ![]u8;
    fn setHtml(_: auto, allocator: std.mem.Allocator, fragment: &[]u8, source_url: (&[]u8)?): !u32;
    fn getHtml(allocator: std.mem.Allocator): !CfHtmlDocument;
    fn deinit(_: auto);
}

export fn setClipboardString(allocator: std.mem.Allocator, raw: &mut RawClipboard, text: &[]u8): !void;
export fn getClipboardString(allocator: std.mem.Allocator, raw: &mut RawClipboard): ![]u8;
export fn emptyClipboard(allocator: std.mem.Allocator, raw: &mut RawClipboard): !void;
export fn setMultipleFormats(allocator: std.mem.Allocator, raw: &mut RawClipboard, text: &[]u8, html_fragment: &[]u8, source_url: (&[]u8)?): !void;
