// Type definitions for CP

export fn describeArboardError(e: ArboardError): &[]u8;
export class ImageData {
    width: usize,
    height: usize,
    bytes: []u8,
    fn fromRgba(allocator: std.mem.Allocator, width: usize, height: usize, rgba: &[]u8): !ImageData;
    fn solid(allocator: std.mem.Allocator, width: usize, height: usize, r: u8, g: u8, b: u8, a: u8): !ImageData;
    fn pixelCount(): usize;
    fn byteLen(): usize;
    fn pixelAt(x: usize, y: usize): [4]u8?;
    fn setPixelAt(_: auto, x: usize, y: usize, r: u8, g: u8, b: u8, a: u8): bool;
    fn toBgra(allocator: std.mem.Allocator): ![]u8;
    fn fromBgra(allocator: std.mem.Allocator, width: usize, height: usize, bgra: &[]u8): !ImageData;
    fn clone(allocator: std.mem.Allocator): !ImageData;
    fn eql(other: ImageData): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PrivacyFlags {
    exclude_from_history: bool,
    exclude_from_cloud: bool,
    exclude_from_monitoring: bool,
    fn none(): PrivacyFlags;
    fn sensitive(): PrivacyFlags;
    fn isSensitive(): bool;
}

import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags } from "./common.cp";
export class X11TargetEntry {
    mime: []u8,
    payload: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class X11IncrTransfer {
    total_bytes: usize,
    chunk_size: usize,
    offset: usize,
    completed: bool,
    fn init(total_bytes: usize, chunk_size: usize): X11IncrTransfer;
    fn nextChunkSlice(full_data: &[]u8): (&[]u8)?;
    fn advance(_: auto, sent_bytes: usize);
    fn remainingBytes(): usize;
}

export class X11SelectionSlot {
    kind: LinuxClipboardKind,
    entries: std.ArrayList(X11TargetEntry),
    image: ImageData?,
    privacy: PrivacyFlags,
    timestamp: u64,
    fn init(kind: LinuxClipboardKind): X11SelectionSlot;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn putTarget(_: auto, allocator: std.mem.Allocator, mime: &[]u8, payload: &[]u8): !void;
    fn getTarget(mime: &[]u8): (&[]u8)?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class X11Clipboard {
    clipboard_slot: X11SelectionSlot,
    primary_slot: X11SelectionSlot,
    secondary_slot: X11SelectionSlot,
    server_clock: u64,
    display_name: []u8,
    fn init(allocator: std.mem.Allocator, display_name: &[]u8): !X11Clipboard;
    fn slotMut(_: auto, kind: LinuxClipboardKind): &mut X11SelectionSlot;
    fn setText(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, text: &[]u8, privacy: PrivacyFlags): !void;
    fn getText(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8;
    fn setHtml(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, html: &[]u8, alt_text: (&[]u8)?, privacy: PrivacyFlags): !void;
    fn getHtml(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8;
    fn setImage(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, img: ImageData, privacy: PrivacyFlags): !void;
    fn getImage(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !ImageData;
    fn setFileList(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, paths: &[]&[]u8): !void;
    fn getFileList(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![][]u8;
    fn clear(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind);
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn encodeFileUriList(allocator: std.mem.Allocator, paths: &[]&[]u8): ![]u8;
export fn decodeFileUriList(allocator: std.mem.Allocator, uri_list: &[]u8): ![][]u8;
import { ArboardError, LinuxClipboardKind } from "./common.cp";
import { X11Atoms } from "./linux_x11.cp";
export class InternedAtom {
    id: X11Atom,
    name: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class AtomTable {
    atoms: std.ArrayList(InternedAtom),
    next_id: X11Atom,
    fn init(allocator: std.mem.Allocator): !AtomTable;
    fn intern(_: auto, allocator: std.mem.Allocator, name: &[]u8): !X11Atom;
    fn getName(id: X11Atom): (&[]u8)?;
    fn lookup(name: &[]u8): X11Atom?;
    fn count(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SelectionRequestEvent {
    time: u32,
    owner_window: u32,
    requestor_window: u32,
    selection: X11Atom,
    target: X11Atom,
    property: X11Atom,
}

export class SelectionNotifyEvent {
    time: u32,
    requestor_window: u32,
    selection: X11Atom,
    target: X11Atom,
    property: X11Atom,
    fn succeeded(): bool;
}

export fn negotiateX11TextTarget(available_targets: &[]&[]u8): (&[]u8)?;
export fn negotiateX11ImageTarget(available_targets: &[]&[]u8): (&[]u8)?;
export class X11OwnerState {
    window_id: u32,
    kind: LinuxClipboardKind,
    owns_selection: bool,
    acquired_timestamp: u32,
    requests_served: u64,
    requests_refused: u64,
    fn init(window_id: u32, kind: LinuxClipboardKind): X11OwnerState;
    fn acquire(_: auto, timestamp: u32);
    fn onSelectionClear(_: auto);
    fn handleRequest(_: auto, req: SelectionRequestEvent, target_supported: bool): SelectionNotifyEvent;
}

export class ParsedX11Display {
    display_num: u32,
    screen_num: u32,
}

export fn parseX11DisplayString(display: &[]u8): !ParsedX11Display;
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags } from "./common.cp";
import { decodeFileUriList, encodeFileUriList } from "./linux_x11.cp";
export class WaylandMimeOffer {
    mime_type: []u8,
    data: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WaylandSelection {
    offers: std.ArrayList(WaylandMimeOffer),
    image: ImageData?,
    privacy: PrivacyFlags,
    serial: u32,
    fn init(): WaylandSelection;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn addOffer(_: auto, allocator: std.mem.Allocator, mime: &[]u8, data: &[]u8): !void;
    fn findOffer(mime: &[]u8): (&[]u8)?;
    fn offerCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WaylandClipboard {
    wayland_display: []u8,
    clipboard_sel: WaylandSelection,
    primary_sel: WaylandSelection,
    next_serial: u32,
    fn init(allocator: std.mem.Allocator, wayland_display: &[]u8): !WaylandClipboard;
    fn selMut(_: auto, kind: LinuxClipboardKind): !&mut WaylandSelection;
    fn setText(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, text: &[]u8, privacy: PrivacyFlags): !void;
    fn getText(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8;
    fn setHtml(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, html: &[]u8, alt_text: (&[]u8)?, privacy: PrivacyFlags): !void;
    fn getHtml(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8;
    fn setImage(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, img: ImageData, privacy: PrivacyFlags): !void;
    fn getImage(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !ImageData;
    fn setFileList(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind, paths: &[]&[]u8): !void;
    fn getFileList(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![][]u8;
    fn clear(_: auto, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class WaylandSeatInfo {
    seat_id: u32,
    name: []u8,
    protocol: WaylandProtocolVariant,
    protocol_version: u32,
    has_primary_selection: bool,
    fn init(allocator: std.mem.Allocator, seat_id: u32, name: &[]u8, proto: WaylandProtocolVariant, ver: u32): !WaylandSeatInfo;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isWaylandTextMime(mime: &[]u8): bool;
export fn isWaylandImageMime(mime: &[]u8): bool;
export fn isWaylandHtmlMime(mime: &[]u8): bool;
export fn pickBestWaylandTextMime(offered: &[]&[]u8): (&[]u8)?;
export fn pickBestWaylandImageMime(offered: &[]&[]u8): (&[]u8)?;
export fn negotiateWaylandProtocol(globals: &[]&[]u8): WaylandProtocolVariant;
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags, WaitConfig } from "./common.cp";
import { WaylandClipboard } from "./linux_wayland.cp";
import { X11Clipboard } from "./linux_x11.cp";
export fn detectLinuxBackend(wayland_display: (&[]u8)?, x11_display: (&[]u8)?): !LinuxBackendKind;
export class LinuxSetOptions {
    kind: LinuxClipboardKind,
    wait: WaitConfig,
    wait_timeout_ms: u64,
    privacy: PrivacyFlags,
    fn defaults(): LinuxSetOptions;
    fn withKind(k: LinuxClipboardKind): LinuxSetOptions;
    fn withWait(): LinuxSetOptions;
    fn withExcludeFromHistory(): LinuxSetOptions;
}

import { ArboardError, ImageData, PrivacyFlags } from "./common.cp";
export class OsxPasteboardEntry {
    uti: []u8,
    data: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class OsxClipboard {
    entries: std.ArrayList(OsxPasteboardEntry),
    image: ImageData?,
    file_urls: std.ArrayList([]u8),
    change_count: i64,
    privacy: PrivacyFlags,
    fn init(): OsxClipboard;
    fn clearContents(_: auto, allocator: std.mem.Allocator): i64;
    fn putUti(_: auto, allocator: std.mem.Allocator, uti: &[]u8, data: &[]u8): !void;
    fn getUti(uti: &[]u8): (&[]u8)?;
    fn applyPrivacyMarkers(_: auto, allocator: std.mem.Allocator, privacy: PrivacyFlags): !void;
    fn setText(_: auto, allocator: std.mem.Allocator, text: &[]u8, privacy: PrivacyFlags): !void;
    fn getText(allocator: std.mem.Allocator): ![]u8;
    fn setHtml(_: auto, allocator: std.mem.Allocator, html: &[]u8, alt_text: (&[]u8)?, privacy: PrivacyFlags): !void;
    fn getHtml(allocator: std.mem.Allocator): ![]u8;
    fn setImage(_: auto, allocator: std.mem.Allocator, img: ImageData, privacy: PrivacyFlags): !void;
    fn getImage(allocator: std.mem.Allocator): !ImageData;
    fn setFileList(_: auto, allocator: std.mem.Allocator, paths: &[]&[]u8): !void;
    fn getFileList(allocator: std.mem.Allocator): ![][]u8;
    fn hasConcealedMarker(): bool;
    fn changeCount(): i64;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { ArboardError, ImageData } from "./common.cp";
import { OsxClipboard } from "./osx.cp";
export fn encodeMacFileUrl(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn decodeMacFileUrl(allocator: std.mem.Allocator, url: &[]u8): ![]u8;
export class TiffHeaderInfo {
    little_endian: bool,
    magic: u16,
    first_ifd_offset: u32,
    fn parse(data: &[]u8): !TiffHeaderInfo;
}

export fn encodeMinimalTiffRgba(allocator: std.mem.Allocator, img: ImageData): ![]u8;
export class OsxChangeWatcher {
    last_change_count: i64,
    updates_detected: u64,
    fn init(clip: &OsxClipboard): OsxChangeWatcher;
    fn hasChanged(_: auto, clip: &OsxClipboard): bool;
}

export fn isPrivacyMarkerUti(uti: &[]u8): bool;
import { ClipboardOptions, RawClipboard } from "../../clipboard-win/src/index.cp";
import { ArboardError, ImageData, PrivacyFlags } from "./common.cp";
export class WindowsSetOptions {
    privacy: PrivacyFlags,
    fn defaults(): WindowsSetOptions;
    fn withExcludeFromHistory(): WindowsSetOptions;
    fn withExcludeFromCloud(): WindowsSetOptions;
    fn withExcludeFromMonitoring(): WindowsSetOptions;
}

export class WindowsClipboard {
    raw: RawClipboard,
    image_cache: ImageData?,
    fn init(): WindowsClipboard;
    fn applyWindowsPrivacy(_: auto, allocator: std.mem.Allocator, privacy: PrivacyFlags): !void;
    fn setText(_: auto, allocator: std.mem.Allocator, text: &[]u8, opts: WindowsSetOptions): !void;
    fn getText(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn setHtml(_: auto, allocator: std.mem.Allocator, html: &[]u8, alt_text: (&[]u8)?, opts: WindowsSetOptions): !void;
    fn getHtml(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn setImage(_: auto, allocator: std.mem.Allocator, img: ImageData, opts: WindowsSetOptions): !void;
    fn getImage(allocator: std.mem.Allocator): !ImageData;
    fn setFileList(_: auto, allocator: std.mem.Allocator, paths: &[]&[]u8): !void;
    fn getFileList(_: auto, allocator: std.mem.Allocator): ![][]u8;
    fn clear(_: auto, allocator: std.mem.Allocator): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { ArboardError, ImageData } from "./common.cp";
export class BitmapV5Header {
    size: u32,
    width: i32,
    height: i32,
    planes: u16,
    bit_count: u16,
    compression: u32,
    size_image: u32,
    red_mask: u32,
    green_mask: u32,
    blue_mask: u32,
    alpha_mask: u32,
    cs_type: u32,
    intent: u32,
    fn forImage(width: usize, height: usize): BitmapV5Header;
    fn toBytes(): [BITMAPV5HEADER_SIZE]u8;
    fn parse(data: &[]u8): !BitmapV5Header;
    fn absWidth(): usize;
    fn absHeight(): usize;
    fn isTopDown(): bool;
}

export fn encodeImageToDibV5(allocator: std.mem.Allocator, img: ImageData): ![]u8;
export fn decodeImageFromDibV5(allocator: std.mem.Allocator, dibv5: &[]u8): !ImageData;
export fn isStandardBgraV5(hdr: BitmapV5Header): bool;
import { ArboardError, ImageData } from "./common.cp";
export class PngHeader {
    width: u32,
    height: u32,
    bit_depth: u8,
    color_type: u8,
    compression: u8,
    filter_method: u8,
    interlace: u8,
    fn isRgba8(): bool;
}

export fn crc32(data: &[]u8): u32;
export fn adler32(data: &[]u8): u32;
export fn appendPngChunk(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), chunk_type: &[]u8, payload: &[]u8): !void;
export fn encodePngUncompressed(allocator: std.mem.Allocator, img: ImageData): ![]u8;
export fn parsePngHeader(png_bytes: &[]u8): !PngHeader;
export fn flipVertical(allocator: std.mem.Allocator, img: ImageData): !ImageData;
export fn premultiplyAlpha(img: &mut ImageData);
import { ArboardError, ImageData } from "./common.cp";
export class ImageRect {
    x: usize,
    y: usize,
    width: usize,
    height: usize,
    fn fitsIn(img_w: usize, img_h: usize): bool;
}

export fn cropImage(allocator: std.mem.Allocator, img: ImageData, rect: ImageRect): !ImageData;
export fn resizeNearest(allocator: std.mem.Allocator, img: ImageData, new_w: usize, new_h: usize): !ImageData;
export fn imageFromRgb24(allocator: std.mem.Allocator, width: usize, height: usize, rgb: &[]u8): !ImageData;
export fn imageToRgb24(allocator: std.mem.Allocator, img: ImageData): ![]u8;
export fn imageToGrayscale(allocator: std.mem.Allocator, img: ImageData): ![]u8;
export fn flattenOverBackground(allocator: std.mem.Allocator, img: ImageData, bg_r: u8, bg_g: u8, bg_b: u8): !ImageData;
export fn computeImageFingerprint(img: ImageData): u64;
export class FormatMapping {
    mime: &[]u8,
    osx_uti: &[]u8,
    win_name: &[]u8,
    x11_atom: &[]u8,
    is_binary: bool,
}

export fn mimeToOsxUti(mime: &[]u8): (&[]u8)?;
export fn osxUtiToMime(uti: &[]u8): (&[]u8)?;
export fn mimeToWinFormatName(mime: &[]u8): (&[]u8)?;
export fn winFormatNameToMime(win_name: &[]u8): (&[]u8)?;
export fn mimeToX11Atom(mime: &[]u8): (&[]u8)?;
export fn isBinaryClipboardMime(mime: &[]u8): bool;
export class ParsedMime {
    main_type: &[]u8,
    sub_type: &[]u8,
    params: (&[]u8)?,
    fn parse(raw: &[]u8): ParsedMime?;
    fn isText(): bool;
    fn isImage(): bool;
}

export fn negotiateCommonMime(offered: &[]&[]u8, preferred: &[]&[]u8): (&[]u8)?;
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags, WaitConfig } from "./common.cp";
export class HostedSelection {
    kind: LinuxClipboardKind,
    text: ([]u8)?,
    html: ([]u8)?,
    image: ImageData?,
    privacy: PrivacyFlags,
    requests_served: u64,
    max_requests: u64,
    fn empty(kind: LinuxClipboardKind): HostedSelection;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn hasContent(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SelectionDaemon {
    state: DaemonState,
    policy: ServeRequests,
    wait_config: WaitConfig,
    hosted: HostedSelection,
    total_generations: u64,
    total_requests_served: u64,
    takeover_count: u64,
    fn init(kind: LinuxClipboardKind): SelectionDaemon;
    fn publishText(_: auto, allocator: std.mem.Allocator, text: &[]u8, privacy: PrivacyFlags, policy: ServeRequests, max_reqs: u64): !void;
    fn publishImage(_: auto, allocator: std.mem.Allocator, img: ImageData, privacy: PrivacyFlags, policy: ServeRequests, max_reqs: u64): !void;
    fn serveTextRequest(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn serveImageRequest(_: auto, allocator: std.mem.Allocator): !ImageData;
    fn onExternalTakeover(_: auto, allocator: std.mem.Allocator);
    fn shutdown(_: auto, allocator: std.mem.Allocator);
    fn isServing(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn htmlToPlainText(allocator: std.mem.Allocator, html: &[]u8): ![]u8;
export fn normalizeLineEndingsToLf(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export class ClipboardTelemetry {
    text_reads: u64,
    text_writes: u64,
    html_reads: u64,
    html_writes: u64,
    image_reads: u64,
    image_writes: u64,
    clears: u64,
    total_bytes_written: u64,
    fn zero(): ClipboardTelemetry;
    fn recordTextWrite(_: auto, len: usize);
    fn recordImageWrite(_: auto, len: usize);
    fn totalOps(): u64;
    fn formatSummary(allocator: std.mem.Allocator): ![]u8;
}

import { ImageData } from "./common.cp";
import { computeImageFingerprint } from "./image_transforms.cp";
export class RingEntry {
    id: u64,
    kind: RingEntryKind,
    fingerprint: u64,
    pinned: bool,
    text_payload: ([]u8)?,
    image_payload: ImageData?,
    byte_size: usize,
    fn preview(max_chars: usize): &[]u8;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn fnv64Bytes(data: &[]u8): u64;
export class ClipboardRing {
    entries: std.ArrayList(RingEntry),
    max_entries: usize,
    next_id: u64,
    fn init(max_entries: usize): ClipboardRing;
    fn evictIfFull(_: auto, allocator: std.mem.Allocator);
    fn isDuplicateLatest(kind: RingEntryKind, fp: u64): bool;
    fn pushText(_: auto, allocator: std.mem.Allocator, text: &[]u8): !u64;
    fn pushHtml(_: auto, allocator: std.mem.Allocator, html: &[]u8): !u64;
    fn pushImage(_: auto, allocator: std.mem.Allocator, img: ImageData): !u64;
    fn setPinned(_: auto, id: u64, pinned: bool): bool;
    fn clearUnpinned(_: auto, allocator: std.mem.Allocator): usize;
    fn searchText(allocator: std.mem.Allocator, needle: &[]u8): ![]u64;
    fn totalBytes(): usize;
    fn len(): usize;
    fn pinnedCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

import { Clipboard, ClipboardPlatform } from "./clipboard.cp";
import { ImageData } from "./common.cp";
export class PlatformCapabilities {
    platform: ClipboardPlatform,
    supports_text: bool,
    supports_html: bool,
    supports_image: bool,
    supports_file_list: bool,
    supports_primary_selection: bool,
    supports_secondary_selection: bool,
    supports_history_exclusion: bool,
    supports_cloud_exclusion: bool,
    requires_owner_daemon: bool,
    fn forPlatform(platform: ClipboardPlatform): PlatformCapabilities;
    fn formatSummary(allocator: std.mem.Allocator): ![]u8;
}

export class EnvProbe {
    os_name: &[]u8,
    wayland_display: (&[]u8)?,
    x11_display: (&[]u8)?,
    fn recommendPlatform(): ClipboardPlatform?;
}

export class DiagnosticResult {
    platform: ClipboardPlatform,
    text_ok: bool,
    html_ok: bool,
    image_ok: bool,
    clear_ok: bool,
    fn allPassed(): bool;
}

export fn runBackendDiagnostic(allocator: std.mem.Allocator, platform: ClipboardPlatform): !DiagnosticResult;
export fn escapeHtmlEntities(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn plainTextToHtmlFragment(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn wrapHtmlDocument(allocator: std.mem.Allocator, fragment: &[]u8): ![]u8;
export fn extractHtmlFragment(html: &[]u8): &[]u8;
export fn stripScriptAndStyleBlocks(allocator: std.mem.Allocator, html: &[]u8): ![]u8;
export fn findTagEndIgnoreCase(haystack: &[]u8, start: usize, needle: &[]u8): usize?;
export fn looksLikeHtml(s: &[]u8): bool;
export fn buildHtmlLinkSnippet(allocator: std.mem.Allocator, href: &[]u8, label: &[]u8): ![]u8;
export fn countUtf8Codepoints(text: &[]u8): usize?;
export fn truncateUtf8Bytes(text: &[]u8, max_bytes: usize): &[]u8;
export fn wrapAsMarkdownCodeBlock(allocator: std.mem.Allocator, lang: &[]u8, code: &[]u8): ![]u8;
export fn stripUtf8Bom(text: &[]u8): &[]u8;
export class TextSummary {
    byte_len: usize,
    line_count: usize,
    has_bom: bool,
    has_crlf: bool,
    fn analyze(raw: &[]u8): TextSummary;
}

export fn isPrintableAsciiText(text: &[]u8): bool;
export fn countNonEmptyLines(text: &[]u8): usize;
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags } from "./common.cp";
import { LinuxClipboard, LinuxSetOptions } from "./linux_mod.cp";
import { OsxClipboard } from "./osx.cp";
import { WindowsClipboard, WindowsSetOptions } from "./windows.cp";
export class Clipboard {
    platform: ClipboardPlatform,
    backend: PlatformBackend,
    fn new(allocator: std.mem.Allocator): !Clipboard;
    fn withPlatform(allocator: std.mem.Allocator, platform: ClipboardPlatform): !Clipboard;
    fn getText(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn setText(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setHtml(_: auto, allocator: std.mem.Allocator, html: &[]u8, alt_text: (&[]u8)?): !void;
    fn getHtml(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn getImage(_: auto, allocator: std.mem.Allocator): !ImageData;
    fn setImage(_: auto, allocator: std.mem.Allocator, img: ImageData): !void;
    fn clear(_: auto, allocator: std.mem.Allocator): !void;
    fn get(_: auto): GetBuilder;
    fn set(_: auto): SetBuilder;
    fn clearWith(_: auto): ClearBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class GetBuilder {
    clip: &mut Clipboard,
    linux_kind: LinuxClipboardKind,
    fn init(clip: &mut Clipboard): GetBuilder;
    fn clipboard(kind: LinuxClipboardKind): GetBuilder;
    fn text(allocator: std.mem.Allocator): ![]u8;
    fn html(allocator: std.mem.Allocator): ![]u8;
    fn image(allocator: std.mem.Allocator): !ImageData;
    fn fileList(allocator: std.mem.Allocator): ![][]u8;
}

export class SetBuilder {
    clip: &mut Clipboard,
    linux_opts: LinuxSetOptions,
    win_opts: WindowsSetOptions,
    privacy: PrivacyFlags,
    fn init(clip: &mut Clipboard): SetBuilder;
    fn clipboard(kind: LinuxClipboardKind): SetBuilder;
    fn excludeFromHistory(): SetBuilder;
    fn text(allocator: std.mem.Allocator, value: &[]u8): !void;
    fn html(allocator: std.mem.Allocator, html_str: &[]u8, alt_text: (&[]u8)?): !void;
    fn image(allocator: std.mem.Allocator, img: ImageData): !void;
    fn fileList(allocator: std.mem.Allocator, paths: &[]&[]u8): !void;
}

export class ClearBuilder {
    clip: &mut Clipboard,
    linux_kind: LinuxClipboardKind,
    fn init(clip: &mut Clipboard): ClearBuilder;
    fn clipboard(kind: LinuxClipboardKind): ClearBuilder;
    fn execute(allocator: std.mem.Allocator): !void;
}

