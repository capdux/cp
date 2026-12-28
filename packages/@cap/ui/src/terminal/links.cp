// Origin: Ported from _ref/blood/pkg/ui/terminal/links.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Safe OSC-8 explicit hyperlink registry, regex-free URL & file:line:col/file(line,col)/Python
// traceback scanner across soft-wrapped logical lines, hover highlight span resolution,
// RFC 3986 scheme safety checks, userinfo@ credential redaction, and host-preserving preview fitting.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    decodeUtf8Lossy, encodeUtf8, isValidUtf8, isWhitespace,
} from "cap:unicode";
import {
    Cut, KITTY_PLACEHOLDER, WidthMethod, clusterEndBounded, fitIntoWith, isHiddenOrControl,
    scalarWidth, strWidthRangeWith,
} from "../tokens/index.cp";

// ============================================================================
// Public Link Types & OSC-8 Explicit Hyperlink Registry
// ============================================================================

fn optU64Eql(a: u64?, b: u64?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

pub enum LinkKind: u8 {
    Url = 0,
    File = 1,
}

/// A clickable target resolved from terminal text: either a URL or a file location.
/// Strings are stored inside an `OwnedBytes` buffer (or referenced via `LinkStore`) for zero-leak RAII.
pub struct LinkTarget {
    kind: LinkKind = LinkKind.Url,
    text: OwnedBytes,
    line: u64? = null,
    col: u64? = null,

    static fn url(alloc: std.mem.Allocator, uri: []const u8): LinkTarget ! RaiiColError {
        return LinkTarget{ kind: LinkKind.Url, text: OwnedBytes.fromSlice(alloc, uri)?, line: null, col: null };
    }

    static fn file(alloc: std.mem.Allocator, path: []const u8, line: u64?, col: u64?): LinkTarget ! RaiiColError {
        return LinkTarget{ kind: LinkKind.File, text: OwnedBytes.fromSlice(alloc, path)?, line: line, col: col };
    }

    fn clone(alloc: std.mem.Allocator): LinkTarget ! RaiiColError {
        return LinkTarget{ kind: _.kind, text: OwnedBytes.fromSlice(alloc, _.text.asSlice())?, line: _.line, col: _.col };
    }

    fn uriOrPath(): []const u8 {
        return _.text.asSlice();
    }

    fn isUrl(): bool { return _.kind == LinkKind.Url; }
    fn isFile(): bool { return _.kind == LinkKind.File; }

    fn eql(other: LinkTarget): bool {
        if (_.kind != other.kind) return false;
        if (!std.mem.eql(u8, _.text.asSlice(), other.text.asSlice())) return false;
        return optU64Eql(_.line, other.line) && optU64Eql(_.col, other.col);
    }

    ~init() {
        _.text.~init();
    }
}

/// One detected clickable span in a logical (soft-wrap-joined) line.
pub struct DetectedLink {
    start_byte: usize = 0,
    end_byte: usize = 0,
    target: LinkTarget,

    fn clone(alloc: std.mem.Allocator): DetectedLink ! RaiiColError {
        return DetectedLink{ start_byte: _.start_byte, end_byte: _.end_byte, target: _.target.clone(alloc)? };
    }

    ~init() {
        _.target.~init();
    }
}

/// Owning list of `DetectedLink`s with deterministic `~init()` cleanup of every element's target buffer.
pub struct DetectedLinkList {
    items: ManagedVec<DetectedLink>,

    static fn init(alloc: std.mem.Allocator): DetectedLinkList {
        return DetectedLinkList{ items: ManagedVec<DetectedLink>.init(alloc) };
    }

    fn length(): usize { return _.items.length(); }
    fn isEmpty(): bool { return _.items.isEmpty(); }
    fn asSlice(): []const DetectedLink { return _.items.asSlice(); }

    fn push(*_, move item: DetectedLink): void ! RaiiColError {
        _.items.push(move item)?;
    }

    fn clear(*_) {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            sl[i].~init();
        }
        _.items.clearRetainingCapacity();
    }

    ~init() {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            sl[i].~init();
        }
        _.items.~init();
    }
}

/// Clickable link currently hovered in the visible viewport.
pub struct HoverLink {
    row: u64 = 0,
    start_col: u64 = 0,
    end_col: u64 = 0,
    osc8_id: u32 = 0,
    target: LinkTarget,

    fn clone(alloc: std.mem.Allocator): HoverLink ! RaiiColError {
        return HoverLink{
            row: _.row,
            start_col: _.start_col,
            end_col: _.end_col,
            osc8_id: _.osc8_id,
            target: _.target.clone(alloc)?,
        };
    }

    fn eql(other: HoverLink): bool {
        return _.row == other.row && _.start_col == other.start_col
            && _.end_col == other.end_col && _.osc8_id == other.osc8_id
            && _.target.eql(other.target);
    }

    ~init() {
        _.target.~init();
    }
}

// ============================================================================
// OSC-8 Hyperlink Table (Explicit Terminal Hyperlinks, ID=0 = None)
// ============================================================================

/// Metadata for one interned OSC-8 hyperlink (`id` is 1-based; `0` means no link).
pub struct Osc8Entry {
    id: u32 = 0,
    uri_offset: usize = 0,
    uri_len: usize = 0,
    group_offset: usize = 0,
    group_len: usize = 0,
}

pub const MAX_OSC8_LINKS: usize = 4096;
pub const MAX_OSC8_URI_BYTES: usize = 16_384;

/// Flat-pool OSC-8 explicit hyperlink registry with bounded capacity and ID deduplication.
pub struct HyperlinkTable {
    entries: ManagedVec<Osc8Entry>,
    pool: OwnedBytes,
    next_id: u32 = 1,

    static fn init(alloc: std.mem.Allocator): HyperlinkTable {
        return HyperlinkTable{
            entries: ManagedVec<Osc8Entry>.init(alloc),
            pool: OwnedBytes.init(alloc),
            next_id: 1,
        };
    }

    ~init() {
        _.entries.~init();
        _.pool.~init();
    }

    fn clear(*_) {
        _.entries.clearRetainingCapacity();
        _.pool.clearRetainingCapacity();
        _.next_id = 1;
    }

    fn count(): usize {
        return _.entries.length();
    }

    /// Interns an OSC-8 hyperlink `(params, uri)` and returns its 1-based `link_id`,
    /// or `0` when `uri` is empty (closing the active OSC-8 hyperlink) or invalid.
    fn intern(*_, params: []const u8, uri: []const u8): u32 ! RaiiColError {
        if (uri.len == 0 || uri.len > MAX_OSC8_URI_BYTES) return 0;
        const group = extractOsc8IdParam(params);
        // Deduplicate matching `(group, uri)` entries when non-empty group id or recent tail matches.
        const sl = _.entries.asSlice();
        const pool_bytes = _.pool.asSlice();
        let i: usize = sl.len;
        let checked: usize = 0;
        while (i > 0 && checked < 64) {
            i -= 1;
            checked += 1;
            const e = sl[i];
            const e_uri = pool_bytes[e.uri_offset..e.uri_offset + e.uri_len];
            const e_grp = pool_bytes[e.group_offset..e.group_offset + e.group_len];
            if (std.mem.eql(u8, e_uri, uri) && std.mem.eql(u8, e_grp, group)) {
                return e.id;
            }
        }
        if (_.entries.length() >= MAX_OSC8_LINKS) {
            _.clear();
        }
        const uri_off = _.pool.length();
        _.pool.appendSlice(uri)?;
        const grp_off = _.pool.length();
        if (group.len > 0) {
            _.pool.appendSlice(group)?;
        }
        const assigned = _.next_id;
        _.next_id +%= 1;
        if (_.next_id == 0) _.next_id = 1;
        _.entries.push(Osc8Entry{
            id: assigned,
            uri_offset: uri_off,
            uri_len: uri.len,
            group_offset: grp_off,
            group_len: group.len,
        })?;
        return assigned;
    }

    /// Looks up the URI for a 1-based `link_id`, returning `null` if absent or `0`.
    fn uriFor(link_id: u32): ([]const u8)? {
        if (link_id == 0) return null;
        const sl = _.entries.asSlice();
        const pool_bytes = _.pool.asSlice();
        let i: usize = sl.len;
        while (i > 0) {
            i -= 1;
            if (sl[i].id == link_id) {
                return pool_bytes[sl[i].uri_offset..sl[i].uri_offset + sl[i].uri_len];
            }
        }
        return null;
    }

    /// Looks up the optional explicit `id=...` group string for a 1-based `link_id`.
    fn groupFor(link_id: u32): ([]const u8)? {
        if (link_id == 0) return null;
        const sl = _.entries.asSlice();
        const pool_bytes = _.pool.asSlice();
        let i: usize = sl.len;
        while (i > 0) {
            i -= 1;
            if (sl[i].id == link_id) {
                if (sl[i].group_len == 0) return null;
                return pool_bytes[sl[i].group_offset..sl[i].group_offset + sl[i].group_len];
            }
        }
        return null;
    }

    /// True if two link IDs belong to the same OSC-8 hyperlink (same ID or matching non-empty `id=` param).
    fn sameLink(a: u32, b: u32): bool {
        if (a == 0 || b == 0) return false;
        if (a == b) return true;
        if (ga := _.groupFor(a)) {
            if (gb := _.groupFor(b)) {
                return std.mem.eql(u8, ga, gb);
            }
        }
        return false;
    }
}

/// Extracts the `id=` value from OSC-8 `key=value:key2=value2` parameters.
pub fn extractOsc8IdParam(params: []const u8): []const u8 {
    let pos: usize = 0;
    while (pos < params.len) {
        let end = pos;
        while (end < params.len && params[end] != 58) : (end += 1) {}
        const seg = params[pos..end];
        if (seg.len >= 3 && seg[0] == 105 && seg[1] == 100 && seg[2] == 61) {
            return seg[3..];
        }
        if (end >= params.len) break;
        pos = end + 1;
    }
    return &.{};
}

// ============================================================================
// ASCII Helpers & RFC 3986 Scheme / Authority / Userinfo Sanitization
// ============================================================================

@inline fn isAsciiAlpha(b: u8): bool { return (b >= 65 && b <= 90) || (b >= 97 && b <= 122); }
@inline fn isAsciiDigit(b: u8): bool { return b >= 48 && b <= 57; }
@inline fn isAsciiAlnum(b: u8): bool { return isAsciiAlpha(b) || isAsciiDigit(b); }
@inline fn toAsciiLower(b: u8): u8 { return if (b >= 65 && b <= 90) (b + 32) else b; }
@inline fn isUrlSlash(b: u8): bool { return b == 47 || b == 92; }

fn hexNibble(b: u8): u8? {
    if (b >= 48 && b <= 57) return b - 48;
    if (b >= 65 && b <= 70) return (b - 65) + 10;
    if (b >= 97 && b <= 102) return (b - 97) + 10;
    return null;
}

fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) return false;
    }
    return true;
}

fn matchesAtCi(s: []const u8, at: usize, needle: []const u8): bool {
    if (at > s.len || needle.len > s.len - at) return false;
    let k: usize = 0;
    while (k < needle.len) : (k += 1) {
        if (toAsciiLower(s[at + k]) != toAsciiLower(needle[k])) return false;
    }
    return true;
}

fn matchesAtExact(s: []const u8, at: usize, needle: []const u8): bool {
    if (at > s.len || needle.len > s.len - at) return false;
    return std.mem.eql(u8, s[at..at + needle.len], needle);
}

fn trimAsciiSpace(s: []const u8): []const u8 {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi && (s[lo] == 32 || s[lo] == 9 || s[lo] == 10 || s[lo] == 13)) : (lo += 1) {}
    while (hi > lo && (s[hi - 1] == 32 || s[hi - 1] == 9 || s[hi - 1] == 10 || s[hi - 1] == 13)) : (hi -= 1) {}
    return s[lo..hi];
}

fn trimStartAsciiSpace(s: []const u8): []const u8 {
    let lo: usize = 0;
    while (lo < s.len && (s[lo] == 32 || s[lo] == 9 || s[lo] == 10 || s[lo] == 13)) : (lo += 1) {}
    return s[lo..];
}

/// Byte span `(start, end)`.
pub struct ByteSpan {
    start: usize = 0,
    end: usize = 0,
}

/// Returns the byte offset of the first `:` when `uri` begins with a valid RFC 3986 scheme.
pub fn uriSchemeEnd(uri: []const u8): usize? {
    if (uri.len == 0 || !isAsciiAlpha(uri[0])) return null;
    let i: usize = 1;
    while (i < uri.len) : (i += 1) {
        const b = uri[i];
        if (b == 58) return i;
        if (!(isAsciiAlnum(b) || b == 43 || b == 45 || b == 46)) return null;
    }
    return null;
}

/// Scalars replaced with `U+FFFD` in link previews: everything flagged by `isHiddenOrControl`
/// plus combining grapheme joiner `U+034F`.
fn isPreviewHidden(cp: u32): bool {
    return isHiddenOrControl(cp) || cp == 0x034F;
}

/// Scalars skipped when locating `scheme://userinfo@host` so hidden/control/zero-width marks
/// cannot break authority detection and leak embedded credentials.
fn isUserinfoScanIgnored(cp: u32): bool {
    return isPreviewHidden(cp) || scalarWidth(cp) == 0;
}

fn hasPreviewHidden(text: []const u8): bool {
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b >= 0x20 && b < 0x7F) {
            i += 1;
            continue;
        }
        const step = decodeUtf8Lossy(text, i);
        if (step.len == 0) break;
        if (isPreviewHidden(step.codepoint)) return true;
        i += step.len as usize;
    }
    return false;
}

fn hasUserinfoScanIgnored(text: []const u8): bool {
    let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b >= 0x20 && b < 0x7F) {
            i += 1;
            continue;
        }
        const step = decodeUtf8Lossy(text, i);
        if (step.len == 0) break;
        if (isUserinfoScanIgnored(step.codepoint)) return true;
        i += step.len as usize;
    }
    return false;
}

fn stripScanIgnoredInto(raw: []const u8, out: *OwnedBytes): void ! RaiiColError {
    out.clearRetainingCapacity();
    let i: usize = 0;
    while (i < raw.len) {
        const step = decodeUtf8Lossy(raw, i);
        if (step.len == 0) break;
        const slen: usize = step.len as usize;
        if (!isUserinfoScanIgnored(step.codepoint)) {
            out.appendSlice(raw[i..i + slen])?;
        }
        i += slen;
    }
}

fn replacePreviewHiddenInto(raw: []const u8, out: *OwnedBytes): void ! RaiiColError {
    out.clearRetainingCapacity();
    let i: usize = 0;
    while (i < raw.len) {
        const step = decodeUtf8Lossy(raw, i);
        if (step.len == 0) break;
        const slen: usize = step.len as usize;
        if (isPreviewHidden(step.codepoint)) {
            out.appendSlice("\xEF\xBF\xBD")?;
        } else {
            out.appendSlice(raw[i..i + slen])?;
        }
        i += slen;
    }
}

fn rawOffsetForStripped(raw: []const u8, stripped_offset: usize): usize {
    let i: usize = 0;
    let kept: usize = 0;
    while (i < raw.len) {
        const step = decodeUtf8Lossy(raw, i);
        if (step.len == 0) break;
        const slen: usize = step.len as usize;
        if (!isUserinfoScanIgnored(step.codepoint)) {
            if (kept == stripped_offset) return i;
            kept += slen;
        }
        i += slen;
    }
    return raw.len;
}

/// Returns the `(start, end)` byte span of the authority component of `url`.
pub fn authorityBounds(url: []const u8): ByteSpan? {
    const scheme_end = uriSchemeEnd(url) ?? return null;
    const scheme = url[0..scheme_end];
    let auth_start: usize = 0;
    if (eqIgnoreAsciiCase(scheme, "http") || eqIgnoreAsciiCase(scheme, "https")) {
        let start = scheme_end + 1;
        while (start < url.len && isUrlSlash(url[start])) : (start += 1) {}
        auth_start = start;
    } else if (eqIgnoreAsciiCase(scheme, "file")) {
        if (scheme_end + 3 > url.len || !isUrlSlash(url[scheme_end + 1]) || !isUrlSlash(url[scheme_end + 2])) {
            return null;
        }
        auth_start = scheme_end + 3;
    } else {
        if (scheme_end + 3 > url.len || url[scheme_end + 1] != 47 || url[scheme_end + 2] != 47) {
            return null;
        }
        auth_start = scheme_end + 3;
    }
    let auth_end = auth_start;
    while (auth_end < url.len) : (auth_end += 1) {
        const b = url[auth_end];
        if (isUrlSlash(b) || b == 63 || b == 35) break;
    }
    return ByteSpan{ start: auth_start, end: auth_end };
}

/// Returns the `(start, end)` byte span of `userinfo` (excluding `@`) inside `url`'s authority.
pub fn userinfoSpan(url: []const u8): ByteSpan? {
    const ab = authorityBounds(url) ?? return null;
    let last_at: usize? = null;
    let i: usize = ab.start;
    while (i < ab.end) : (i += 1) {
        if (url[i] == 64) last_at = i;
    }
    const at = last_at ?? return null;
    return ByteSpan{ start: ab.start, end: at };
}

/// Sanitizes a URL for preview and redacts any `userinfo@` segment with `***@`.
pub fn sanitizePreviewUrl(alloc: std.mem.Allocator, url: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    const trimmed = trimAsciiSpace(url);
    if (trimmed.len == 0) {
        ok = true;
        return out;
    }
    if (!hasUserinfoScanIgnored(trimmed)) {
        if (sp := userinfoSpan(trimmed)) {
            out.appendSlice(trimmed[0..sp.start])?;
            out.appendSlice("***")?;
            out.appendSlice(trimmed[sp.end..])?;
        } else {
            out.appendSlice(trimmed)?;
        }
        ok = true;
        return out;
    }

    let stripped = OwnedBytes.init(alloc);
    stripScanIgnoredInto(trimmed, *stripped)?;
    const s_slice = stripped.asSlice();
    if (trimAsciiSpace(s_slice).len == 0) {
        ok = true;
        return out;
    }
    const s_left = trimStartAsciiSpace(s_slice);
    const lead = s_slice.len - s_left.len;

    let redacted = OwnedBytes.init(alloc);
    if (sp := userinfoSpan(s_left)) {
        const raw_start = rawOffsetForStripped(trimmed, lead + sp.start);
        const raw_end = rawOffsetForStripped(trimmed, lead + sp.end);
        redacted.appendSlice(trimmed[0..raw_start])?;
        redacted.appendSlice("***")?;
        redacted.appendSlice(trimmed[raw_end..])?;
    } else {
        redacted.appendSlice(trimmed)?;
    }
    replacePreviewHiddenInto(redacted.asSlice(), *out)?;
    ok = true;
    return out;
}

/// Sanitizes arbitrary preview text, replacing hidden/bidi controls with `U+FFFD`.
pub fn sanitizePreviewText(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    const trimmed = trimAsciiSpace(raw);
    if (trimmed.len == 0) {
        ok = true;
        return out;
    }
    if (!hasPreviewHidden(trimmed)) {
        out.appendSlice(trimmed)?;
        ok = true;
        return out;
    }
    let stripped = OwnedBytes.init(alloc);
    stripScanIgnoredInto(trimmed, *stripped)?;
    if (trimAsciiSpace(stripped.asSlice()).len == 0) {
        ok = true;
        return out;
    }
    replacePreviewHiddenInto(trimmed, *out)?;
    ok = true;
    return out;
}

fn authorityHostEnd(url: []const u8, auth_start: usize, auth_end: usize): usize {
    let host_start = auth_start;
    let i: usize = auth_start;
    while (i < auth_end) : (i += 1) {
        if (url[i] == 64) host_start = i + 1;
    }
    if (host_start < auth_end && url[host_start] == 91) {
        let j: usize = host_start + 1;
        while (j < auth_end) : (j += 1) {
            if (url[j] == 93) {
                return if (j + 1 < auth_end && url[j + 1] == 58) (j + 1) else auth_end;
            }
        }
        return auth_end;
    }
    let k: usize = host_start;
    while (k < auth_end) : (k += 1) {
        if (url[k] == 58) return k;
    }
    return auth_end;
}

/// Fits a sanitized URL into `max_cells` while keeping scheme + authority/host intact whenever possible.
pub fn fitPreviewUrl(alloc: std.mem.Allocator, clean: []const u8, max_cells: u64, method: WidthMethod): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    if (strWidthRangeWith(clean, 0, clean.len, method, 0) <= max_cells) {
        out.appendSlice(clean)?;
        ok = true;
        return out;
    }
    const ab_opt = authorityBounds(clean);
    if (ab_opt == null) {
        fitIntoWith(clean, max_cells, Cut.Middle, method, *out)?;
        ok = true;
        return out;
    }
    const ab = ab_opt.?;
    const origin_w = strWidthRangeWith(clean, 0, ab.end, method, 0);
    if (origin_w < max_cells) {
        let rest_buf = OwnedBytes.init(alloc);
        fitIntoWith(clean[ab.end..], max_cells - origin_w, Cut.Middle, method, *rest_buf)?;
        out.appendSlice(clean[0..ab.end])?;
        out.appendSlice(rest_buf.asSlice())?;
        ok = true;
        return out;
    }
    if (origin_w == max_cells) {
        out.appendSlice(clean[0..ab.end])?;
        ok = true;
        return out;
    }
    const host_end = authorityHostEnd(clean, ab.start, ab.end);
    const host_w = strWidthRangeWith(clean, 0, host_end, method, 0);
    if (host_w < max_cells) {
        let tail_buf = OwnedBytes.init(alloc);
        fitIntoWith(clean[host_end..], max_cells - host_w, Cut.Middle, method, *tail_buf)?;
        out.appendSlice(clean[0..host_end])?;
        out.appendSlice(tail_buf.asSlice())?;
        ok = true;
        return out;
    }
    if (host_w == max_cells) {
        out.appendSlice(clean[0..host_end])?;
        ok = true;
        return out;
    }
    if (host_end == clean.len || max_cells <= 1) {
        fitIntoWith(clean[0..host_end], max_cells, Cut.Middle, method, *out)?;
        ok = true;
        return out;
    }
    fitIntoWith(clean[0..host_end], max_cells - 1, Cut.Middle, method, *out)?;
    out.appendSlice("…")?;
    ok = true;
    return out;
}

/// Formats a hovered `LinkTarget` for a single-line corner preview pill.
pub fn formatLinkPreview(alloc: std.mem.Allocator, target: LinkTarget, max_cells: u64, method: WidthMethod): OwnedBytes ! RaiiColError {
    if (max_cells == 0) return OwnedBytes.init(alloc);
    if (target.kind == LinkKind.Url) {
        let clean = sanitizePreviewUrl(alloc, target.uriOrPath())?;
        if (clean.isEmpty()) return clean;
        return fitPreviewUrl(alloc, clean.asSlice(), max_cells, method);
    }
    let raw = OwnedBytes.init(alloc);
    raw.appendSlice(target.uriOrPath())?;
    if (ln := target.line) {
        raw.appendFmt(":{d}", .{ln})?;
        if (co := target.col) {
            raw.appendFmt(":{d}", .{co})?;
        }
    }
    let clean = sanitizePreviewText(alloc, raw.asSlice())?;
    if (clean.isEmpty()) return clean;
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    fitIntoWith(clean.asSlice(), max_cells, Cut.Middle, method, *out)?;
    ok = true;
    return out;
}

/// Whether a URI scheme is safe to hand to the desktop opener (`http`, `https`, `file`, `mailto`).
pub fn isSafeUriScheme(uri: []const u8): bool {
    if (uri.len == 0) return false;
    let i: usize = 0;
    while (i < uri.len) : (i += 1) {
        if (uri[i] < 32 || uri[i] == 127) return false;
    }
    const colon = uriSchemeEnd(uri) ?? return false;
    const scheme = uri[0..colon];
    return eqIgnoreAsciiCase(scheme, "http")
        || eqIgnoreAsciiCase(scheme, "https")
        || eqIgnoreAsciiCase(scheme, "file")
        || eqIgnoreAsciiCase(scheme, "mailto");
}

/// Converts an OSC-7 `file://host/path` URI into a plain path with `%XX` UTF-8 decoding.
pub fn stripFileUriCwd(alloc: std.mem.Allocator, cwd: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    if (!matchesAtCi(cwd, 0, "file://")) {
        let k: usize = 0;
        while (k < cwd.len) : (k += 1) {
            if (cwd[k] < 32 || cwd[k] == 127) {
                ok = true;
                return out;
            }
        }
        out.appendSlice(cwd)?;
        ok = true;
        return out;
    }

    let slash: usize = cwd.len;
    let i: usize = 7;
    while (i < cwd.len) : (i += 1) {
        if (cwd[i] == 47) {
            slash = i;
            break;
        }
    }
    if (slash >= cwd.len) {
        out.appendByte(47)?;
        ok = true;
        return out;
    }

    let j: usize = slash;
    while (j < cwd.len) {
        const b = cwd[j];
        if (b < 32 || b == 127) {
            out.clearRetainingCapacity();
            ok = true;
            return out;
        }
        if (b == 37 && j + 2 < cwd.len) {
            if (hi := hexNibble(cwd[j + 1])) {
                if (lo := hexNibble(cwd[j + 2])) {
                    const dec_b: u8 = (hi << 4) | lo;
                    if (dec_b < 32 || dec_b == 127) {
                        out.clearRetainingCapacity();
                        ok = true;
                        return out;
                    }
                    out.appendByte(dec_b)?;
                    j += 3;
                    continue;
                }
            }
        }
        out.appendByte(b)?;
        j += 1;
    }
    if (!isValidUtf8(out.asSlice())) {
        out.clearRetainingCapacity();
    }
    ok = true;
    return out;
}

// ============================================================================
// Regex-Free URL & File:Line:Col / File(Line,Col) / Python Traceback Scanner
// ============================================================================

const KNOWN_EXTS: [86]string = [
    "blood", "cp", "rs", "ts", "tsx", "js", "jsx", "mjs", "cjs", "py", "pyi",
    "go", "zig", "c", "h", "cc", "hh", "cpp", "hpp", "cxx", "hxx",
    "m", "mm", "swift", "java", "kt", "kts", "scala", "cs", "fs", "rb",
    "php", "lua", "pl", "sh", "bash", "zsh", "fish", "sql", "html", "htm",
    "css", "scss", "less", "xml", "svg", "json", "jsonc", "yaml", "yml", "toml",
    "ini", "cfg", "conf", "env", "md", "markdown", "txt", "rst", "adoc", "tex",
    "csv", "tsv", "log", "lock", "diff", "patch", "nix", "ex", "exs", "erl",
    "hs", "ml", "mli", "clj", "el", "vim", "proto", "graphql", "wgsl", "glsl",
    "metal", "cmake", "vue", "svelte", "mod",
];

fn hasSepOrKnownExt(raw: []const u8): bool {
    let last_dot: usize = raw.len;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const b = raw[i];
        if (b == 47 || b == 92) return true;
        if (b == 46) last_dot = i;
    }
    if (last_dot == 0 || last_dot + 1 >= raw.len) return false;
    const ext = raw[last_dot + 1..];
    let k: usize = 0;
    while (k < KNOWN_EXTS.len) : (k += 1) {
        if (eqIgnoreAsciiCase(ext, KNOWN_EXTS[k])) return true;
    }
    return false;
}

fn asciiPathChar(b: u8): bool {
    return isAsciiAlnum(b)
        || b == 95 || b == 45 || b == 46 || b == 47 || b == 92
        || b == 126 || b == 64 || b == 43 || b == 37;
}

enum PathClusterKind: u8 {
    Path = 0,
    Break = 1,
    Block = 2,
}

struct PathCluster {
    end: usize = 0,
    kind: PathClusterKind = PathClusterKind.Break,
}

fn isZeroWidthJoiner(cp: u32): bool {
    return cp == 0x200C || cp == 0x200D;
}

/// Box-drawing, block elements, Braille, Powerline glyphs treated as non-path delimiters.
fn isTerminalCellArt(cp: u32): bool {
    return (cp >= 0x2500 && cp <= 0x259F)
        || (cp >= 0x2800 && cp <= 0x28FF)
        || (cp >= 0xE0B0 && cp <= 0xE0D7);
}

fn isNonBaseScalar(cp: u32): bool {
    if (scalarWidth(cp) == 0) return true;
    let probe: [5]u8 = [97, 0, 0, 0, 0];
    const width = encodeUtf8(cp, probe[1..5]) catch return false;
    return clusterEndBounded(probe[0..1 + width], 0, 1 + width) > 1;
}

fn isGraphemePrepend(cp: u32): bool {
    let probe: [5]u8 = [0; 5];
    const width = encodeUtf8(cp, probe[0..4]) catch return false;
    probe[width] = 97;
    return clusterEndBounded(probe[0..width + 1], 0, width + 1) > width;
}

fn isNonAsciiPathScalar(cp: u32): bool {
    if (isPreviewHidden(cp) || isWhitespace(cp) || isTerminalCellArt(cp) || cp == KITTY_PLACEHOLDER) {
        return false;
    }
    const cjk_punct = cp >= 0x3000 && cp <= 0x303F && !(cp >= 0x3005 && cp <= 0x3007);
    const delim = cp == 0x00AB || cp == 0x00BB
        || (cp >= 0x2000 && cp <= 0x206F)
        || (cp >= 0x2190 && cp <= 0x2BFF)
        || cjk_punct
        || (cp >= 0xFF01 && cp <= 0xFF0F)
        || (cp >= 0xFF1A && cp <= 0xFF20)
        || (cp >= 0xFF3B && cp <= 0xFF40)
        || (cp >= 0xFF5B && cp <= 0xFF65);
    return !delim;
}

fn prevClusterStart(bytes: []const u8, at: usize): usize {
    if (at == 0) return 0;
    let p: usize = 0;
    let last: usize = 0;
    while (p < at) {
        last = p;
        const nxt = clusterEndBounded(bytes, p, bytes.len);
        if (nxt <= p) break;
        p = nxt;
    }
    return last;
}

fn classifyPathCluster(bytes: []const u8, at: usize): PathCluster {
    const n = bytes.len;
    const b0 = bytes[at];
    if (b0 < 0x80 && (at + 1 >= n || bytes[at + 1] < 0x80)) {
        const end = if (b0 == 13 && at + 1 < n && bytes[at + 1] == 10) (at + 2) else (at + 1);
        const kind = if (asciiPathChar(b0)) PathClusterKind.Path else if (b0 == 58) PathClusterKind.Block else PathClusterKind.Break;
        return PathCluster{ end: end, kind: kind };
    }
    const first_step = decodeUtf8Lossy(bytes, at);
    if (first_step.len == 0 || (first_step.codepoint == 0xFFFD && b0 != 0xEF)) {
        return PathCluster{ end: at + 1, kind: PathClusterKind.Block };
    }
    const end = clusterEndBounded(bytes, at, n);
    let p = at;
    let need_base = true;
    while (p < end) {
        const step = decodeUtf8Lossy(bytes, p);
        if (step.len == 0) return PathCluster{ end: end, kind: PathClusterKind.Block };
        const cp = step.codepoint;
        if (need_base) {
            if (cp < 0x80) {
                if (cp == 58) return PathCluster{ end: end, kind: PathClusterKind.Block };
                if (!asciiPathChar(cp as u8)) return PathCluster{ end: end, kind: PathClusterKind.Break };
                need_base = false;
            } else if (!isNonAsciiPathScalar(cp) || isNonBaseScalar(cp)) {
                return PathCluster{ end: end, kind: PathClusterKind.Break };
            } else if (!isGraphemePrepend(cp)) {
                need_base = false;
            }
        } else if (!isZeroWidthJoiner(cp) && isPreviewHidden(cp)) {
            return PathCluster{ end: end, kind: PathClusterKind.Break };
        }
        p += step.len as usize;
    }
    return PathCluster{ end: end, kind: if (need_base) PathClusterKind.Break else PathClusterKind.Path };
}

fn urlPrefixLen(line: []const u8, at: usize): usize {
    if (matchesAtCi(line, at, "https://")) return 8;
    if (matchesAtCi(line, at, "http://")) return 7;
    if (matchesAtCi(line, at, "file://")) return 7;
    return 0;
}

fn urlStartOk(line: []const u8, at: usize): bool {
    if (at == 0) return true;
    const p = line[at - 1];
    return !(isAsciiAlnum(p) || p == 95 || p == 43);
}

fn scanUrlEnd(line: []const u8, start: usize, prefix_len: usize): usize {
    const n = line.len;
    const scan_start = start + prefix_len;
    if (scan_start >= n) return 0;
    let end = n;
    let paren: usize = 0;
    let brack: usize = 0;
    let i = scan_start;
    while (i < n) : (i += 1) {
        const b = line[i];
        if (b <= 32 || b == 127 || b == 34 || b == 39 || b == 60 || b == 62 || b == 96 || b == 124) {
            end = i;
            break;
        }
        if (b == 40) {
            paren += 1;
        } else if (b == 41) {
            if (paren == 0) { end = i; break; }
            paren -= 1;
        } else if (b == 91) {
            brack += 1;
        } else if (b == 93) {
            if (brack == 0) { end = i; break; }
            brack -= 1;
        }
    }
    const trim_floor = start + prefix_len;
    while (end > trim_floor) {
        const b = line[end - 1];
        if (b == 46 || b == 44 || b == 59 || b == 58 || b == 33 || b == 63 || b == 39 || b == 34 || b == 62) {
            end -= 1;
        } else {
            break;
        }
    }
    if (end <= trim_floor) return 0;
    return end;
}

struct ParsedNum {
    val: u64 = 0,
    next: usize = 0,
}

fn readNumber(s: []const u8, at: usize): ParsedNum? {
    if (at >= s.len || !isAsciiDigit(s[at])) return null;
    let v: u64 = 0;
    let count: usize = 0;
    let i = at;
    while (i < s.len && isAsciiDigit(s[i])) : (i += 1) {
        count += 1;
        if (count > 18) return null;
        v = v * 10 + ((s[i] - 48) as u64);
    }
    return ParsedNum{ val: v, next: i };
}

fn skipSpaces(line: []const u8, at: usize): usize {
    let i = at;
    while (i < line.len && line[i] == 32) : (i += 1) {}
    return i;
}

fn pathEnd(line: []const u8, start: usize): usize {
    let i = start;
    while (i < line.len) {
        if (line[i] == 58 && i == start + 1 && isAsciiAlpha(line[start])
            && i + 1 < line.len && (line[i + 1] == 92 || line[i + 1] == 47)) {
            i += 1;
            continue;
        }
        const cl = classifyPathCluster(line, i);
        if (cl.kind != PathClusterKind.Path) break;
        i = cl.end;
    }
    return i;
}

fn pathOk(raw: []const u8): bool {
    if (raw.len == 0) return false;
    const last = raw[raw.len - 1];
    if (last == 47 || last == 92) return false;
    let all_digits = true;
    let has_anchor = false;
    let i: usize = 0;
    while (i < raw.len) {
        const b = raw[i];
        if (b < 32 || b == 127) return false;
        if (!isAsciiDigit(b)) all_digits = false;
        if (b < 0x80) {
            if (isAsciiAlpha(b) || b == 47 || b == 92 || b == 95 || b == 126 || b == 46) {
                has_anchor = true;
            }
            i += 1;
        } else {
            const step = decodeUtf8Lossy(raw, i);
            if (step.len == 0) return false;
            if (isNonAsciiPathScalar(step.codepoint) && !isNonBaseScalar(step.codepoint) && !isGraphemePrepend(step.codepoint)) {
                has_anchor = true;
            }
            i += step.len as usize;
        }
    }
    if (all_digits || !has_anchor) return false;
    if (raw.len == 1 && raw[0] == 46) return false;
    if (raw.len == 2 && raw[0] == 46 && raw[1] == 46) return false;
    return true;
}

fn dotSlashPrefix(raw: []const u8): usize {
    let i: usize = 0;
    while (raw.len - i > 2 && raw[i] == 46 && raw[i + 1] == 47) {
        let j = i + 2;
        while (j < raw.len && raw[j] == 47) : (j += 1) {}
        if (j >= raw.len) break;
        i = j;
    }
    return i;
}

fn isDrivePrefix(s: []const u8): bool {
    return s.len >= 2 && isAsciiAlpha(s[0]) && s[1] == 58;
}

fn isRootedOrHome(s: []const u8): bool {
    if (s.len == 0) return false;
    const b0 = s[0];
    if (b0 == 47 || b0 == 92 || b0 == 126) return true;
    return isDrivePrefix(s) && s.len >= 3 && (s[2] == 92 || s[2] == 47);
}

fn needsDotSlash(s: []const u8): bool {
    return isRootedOrHome(s) || isDrivePrefix(s);
}

struct CwdCache {
    buf: OwnedBytes,
    ready: bool = false,

    static fn init(alloc: std.mem.Allocator): CwdCache {
        return CwdCache{ buf: OwnedBytes.init(alloc), ready: false };
    }

    ~init() {
        _.buf.~init();
    }

    fn ensureNormalized(*_, raw_cwd: []const u8): []const u8 ! RaiiColError {
        if (!_.ready) {
            let stripped = stripFileUriCwd(_.buf.alloc, raw_cwd)?;
            const s = stripped.asSlice();
            const start = dotSlashPrefix(s);
            let end = s.len;
            while (end > start + 1 && s[end - 1] == 47) : (end -= 1) {}
            const norm = s[start..end];
            _.buf.clearRetainingCapacity();
            if (start > 0 && needsDotSlash(norm)) {
                _.buf.appendSlice("./")?;
            }
            _.buf.appendSlice(norm)?;
            _.ready = true;
        }
        return _.buf.asSlice();
    }
}

fn resolveFilePath(alloc: std.mem.Allocator, raw_cwd: []const u8, cache: *CwdCache, raw: []const u8): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();

    const start = dotSlashPrefix(raw);
    const clean = raw[start..];
    if (clean.len == 0 || (start == 0 && isRootedOrHome(clean))) {
        out.appendSlice(raw)?;
        ok = true;
        return out;
    }
    const cwd_norm = cache.ensureNormalized(raw_cwd)?;
    if (cwd_norm.len == 0) {
        if (start > 0 && needsDotSlash(clean)) {
            out.appendSlice("./")?;
        }
        out.appendSlice(clean)?;
        ok = true;
        return out;
    }
    if (cwd_norm.len == 1 && cwd_norm[0] == 47) {
        out.appendByte(47)?;
        out.appendSlice(clean)?;
        ok = true;
        return out;
    }
    out.appendSlice(cwd_norm)?;
    out.appendByte(47)?;
    out.appendSlice(clean)?;
    ok = true;
    return out;
}

fn parseTraceback(alloc: std.mem.Allocator, line: []const u8, start: usize, raw_cwd: []const u8, cache: *CwdCache): (DetectedLink?) ! RaiiColError {
    const q_start = start + 6;
    let q_end = q_start;
    while (q_end < line.len && line[q_end] != 34) : (q_end += 1) {
        const b = line[q_end];
        if (b < 32 || b == 127) return null;
    }
    if (q_end >= line.len || q_end <= q_start) return null;
    const raw = line[q_start..q_end];
    if (!pathOk(raw)) return null;
    const after_quote = q_end + 1;
    if (!matchesAtExact(line, after_quote, ", line ")) return null;
    const num = readNumber(line, after_quote + 7) ?? return null;
    return DetectedLink{
        start_byte: start,
        end_byte: num.next,
        target: LinkTarget{ kind: LinkKind.File, text: resolveFilePath(alloc, raw_cwd, cache, raw)?, line: num.val, col: null },
    };
}

fn parseColonSuffix(alloc: std.mem.Allocator, line: []const u8, start: usize, j: usize, raw: []const u8, raw_cwd: []const u8, cache: *CwdCache): (DetectedLink?) ! RaiiColError {
    if (j >= line.len || line[j] != 58) return null;
    if (eqIgnoreAsciiCase(raw, "http") || eqIgnoreAsciiCase(raw, "https") || eqIgnoreAsciiCase(raw, "file")) {
        return null;
    }
    if (!hasSepOrKnownExt(raw)) return null;
    const line_num = readNumber(line, j + 1) ?? return null;
    let end = line_num.next;
    let col_opt: u64? = null;
    if (end < line.len && line[end] == 58) {
        if (col_num := readNumber(line, end + 1)) {
            col_opt = col_num.val;
            end = col_num.next;
        } else {
            if (end + 1 < line.len && line[end + 1] > 32) return null;
        }
    }
    if (end < line.len) {
        const b = line[end];
        if (asciiPathChar(b)) return null;
        if (b == 58 && end + 1 < line.len && line[end + 1] > 32) return null;
    }
    return DetectedLink{
        start_byte: start,
        end_byte: end,
        target: LinkTarget{ kind: LinkKind.File, text: resolveFilePath(alloc, raw_cwd, cache, raw)?, line: line_num.val, col: col_opt },
    };
}

fn parseParenSuffix(alloc: std.mem.Allocator, line: []const u8, start: usize, j: usize, raw: []const u8, raw_cwd: []const u8, cache: *CwdCache): (DetectedLink?) ! RaiiColError {
    if (!hasSepOrKnownExt(raw)) return null;
    const line_num = readNumber(line, j + 1) ?? return null;
    let end = skipSpaces(line, line_num.next);
    let col_opt: u64? = null;
    if (end < line.len && line[end] == 44) {
        const col_num = readNumber(line, skipSpaces(line, end + 1)) ?? return null;
        col_opt = col_num.val;
        end = skipSpaces(line, col_num.next);
    }
    if (end >= line.len || line[end] != 41) return null;
    end += 1;
    if (end < line.len && isAsciiAlnum(line[end])) return null;
    return DetectedLink{
        start_byte: start,
        end_byte: end,
        target: LinkTarget{ kind: LinkKind.File, text: resolveFilePath(alloc, raw_cwd, cache, raw)?, line: line_num.val, col: col_opt },
    };
}

fn tryFileLink(alloc: std.mem.Allocator, line: []const u8, start: usize, raw_cwd: []const u8, cache: *CwdCache): (DetectedLink?) ! RaiiColError {
    if (matchesAtExact(line, start, "File \"")) {
        let tb = parseTraceback(alloc, line, start, raw_cwd, cache)?;
        if (tb != null) return tb;
    }
    const j = pathEnd(line, start);
    if (j <= start || j >= line.len) return null;
    const sep = line[j];
    if (sep != 40 && sep != 58) return null;
    const raw = line[start..j];
    if (!pathOk(raw)) return null;
    if (sep == 40) return parseParenSuffix(alloc, line, start, j, raw, raw_cwd, cache);
    return parseColonSuffix(alloc, line, start, j, raw, raw_cwd, cache);
}

fn nextLinkInLine(alloc: std.mem.Allocator, line: []const u8, start_at: usize, start_limit: usize, raw_cwd: []const u8, cache: *CwdCache): (DetectedLink?) ! RaiiColError {
    const lim = if (start_limit < line.len) start_limit else line.len;
    let i = start_at;
    let at_token_start = true;
    if (start_at > 0 && start_at < lim) {
        const prev_start = prevClusterStart(line, start_at);
        const prev = classifyPathCluster(line, prev_start);
        at_token_start = prev.kind == PathClusterKind.Break;
        if (prev.end > i) i = prev.end;
    }
    while (i < lim) {
        const plen = urlPrefixLen(line, i);
        if (plen > 0 && urlStartOk(line, i)) {
            const end = scanUrlEnd(line, i, plen);
            if (end > i) {
                return DetectedLink{ start_byte: i, end_byte: end, target: LinkTarget.url(alloc, line[i..end])? };
            }
            at_token_start = false;
            i += 1;
        } else {
            const cl = classifyPathCluster(line, i);
            if (at_token_start && cl.kind == PathClusterKind.Path) {
                let fl = tryFileLink(alloc, line, i, raw_cwd, cache)?;
                if (fl != null) return fl;
            }
            at_token_start = cl.kind == PathClusterKind.Break;
            i = cl.end;
        }
    }
    return null;
}

/// Detects every clickable URL or file location on one logical line in ascending byte order.
pub fn detectLinks(alloc: std.mem.Allocator, line: []const u8, cwd: []const u8, out: *DetectedLinkList): void ! RaiiColError {
    let cache = CwdCache.init(alloc);
    let i: usize = 0;
    while (i < line.len) {
        let maybe = nextLinkInLine(alloc, line, i, line.len, cwd, *cache)?;
        if (maybe != null) {
            let link = move maybe.?;
            maybe = null;
            const next_i = link.end_byte;
            out.push(move link)?;
            i = next_i;
        } else {
            break;
        }
    }
}

/// Returns the link covering `byte_offset` on this logical line, or `null`.
pub fn detectLinkAt(alloc: std.mem.Allocator, line: []const u8, cwd: []const u8, byte_offset: usize): (DetectedLink?) ! RaiiColError {
    if (byte_offset >= line.len) return null;
    let cache = CwdCache.init(alloc);
    const start_limit = byte_offset + 1;
    let i: usize = 0;
    while (i < start_limit) {
        let maybe = nextLinkInLine(alloc, line, i, start_limit, cwd, *cache)?;
        if (maybe != null) {
            if (byte_offset < maybe.?.end_byte) {
                return maybe;
            }
            i = maybe.?.end_byte;
        } else {
            return null;
        }
    }
    return null;
}

// ============================================================================
// Soft-Wrap Logical Line Mapping & Hover Span Resolution
// ============================================================================

/// Maps one cell `(row, col)` to its UTF-8 byte range inside a joined soft-wrapped logical line.
pub struct CellByteMapping {
    row: u64 = 0,
    col: u64 = 0,
    width: u8 = 1,
    byte_start: usize = 0,
    byte_end: usize = 0,
}

/// Joined logical line buffer plus per-cell byte mapping for accurate URL/file link hover spans
/// across soft wraps.
pub struct LogicalLineMap {
    text: OwnedBytes,
    cells: ManagedVec<CellByteMapping>,

    static fn init(alloc: std.mem.Allocator): LogicalLineMap {
        return LogicalLineMap{
            text: OwnedBytes.init(alloc),
            cells: ManagedVec<CellByteMapping>.init(alloc),
        };
    }

    ~init() {
        _.text.~init();
        _.cells.~init();
    }

    fn clear(*_) {
        _.text.clearRetainingCapacity();
        _.cells.clearRetainingCapacity();
    }

    fn appendCell(*_, row: u64, col: u64, width: u8, utf8_bytes: []const u8): void ! RaiiColError {
        const start = _.text.length();
        _.text.appendSlice(utf8_bytes)?;
        const end = _.text.length();
        _.cells.push(CellByteMapping{
            row: row,
            col: col,
            width: width,
            byte_start: start,
            byte_end: end,
        })?;
    }

    fn byteOffsetForCell(row: u64, col: u64): usize? {
        const sl = _.cells.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            const c = sl[i];
            if (c.row == row && col >= c.col && col < c.col + (c.width as u64)) {
                return c.byte_start;
            }
        }
        return null;
    }

    /// Resolves a hovered link at `(row, col)` on this logical line, returning the visible
    /// column span `[start_col, end_col)` on `row`.
    fn resolveHoverAtCell(alloc: std.mem.Allocator, row: u64, col: u64, cwd: []const u8): (HoverLink?) ! RaiiColError {
        const boff = _.byteOffsetForCell(row, col) ?? return null;
        let found = detectLinkAt(alloc, _.text.asSlice(), cwd, boff)?;
        if (found != null) {
            const link_start = found.?.start_byte;
            const link_end = found.?.end_byte;
            let start_col: u64 = col;
            let end_col: u64 = col + 1;
            let have_span = false;
            const sl = _.cells.asSlice();
            let i: usize = 0;
            while (i < sl.len) : (i += 1) {
                const c = sl[i];
                if (c.row != row) continue;
                if (c.byte_end > link_start && c.byte_start < link_end) {
                    const c_end = c.col + (c.width as u64);
                    if (!have_span) {
                        start_col = c.col;
                        end_col = c_end;
                        have_span = true;
                    } else {
                        if (c.col < start_col) start_col = c.col;
                        if (c_end > end_col) end_col = c_end;
                    }
                }
            }
            return HoverLink{
                row: row,
                start_col: start_col,
                end_col: end_col,
                osc8_id: 0,
                target: found.?.target.clone(alloc)?,
            };
        }
        return null;
    }
}
