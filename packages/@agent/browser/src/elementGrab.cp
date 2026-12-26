// Origin: _ref/orca/src/main/browser/element-grab/ (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/browser/elementGrab — Browser Design Mode Element Grabber, Minimal CSS Selector
// Builder, Secret-Redacting UTF-8-Safe HTML Sanitizer, and Agent Context Prompt/JSON Formatter.
// 100% Pure Safe Strict-RAII CP: 0 FFI, 0 `unsafe {}`, 0 `var`, 0 `zig{}`, 0 raw allocs.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

pub const ELEMENT_GRAB_VERSION: []const u8 = "0.1.0";
pub const DEFAULT_SANITIZED_HTML_MAX_BYTES: usize = 4096;
pub const MAX_STABLE_CLASS_LEN: usize = 24;
pub const MAX_SELECTOR_CLASSES: usize = 2;

pub err ElementGrabError {
    OutOfMemory,
}

/// Element bounding box geometry in viewport/page CSS pixels.
pub struct ElementBoxRect {
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub width: f64 = 0.0,
    pub height: f64 = 0.0,
}

/// Single computed CSS property-value pair with deterministic RAII ownership.
pub struct CssStylePair {
    pub prop: OwnedStr,
    pub val: OwnedStr,

    pub static fn init(
        alloc: std.mem.Allocator,
        prop: []const u8,
        val: []const u8,
    ): CssStylePair! {
        let owned_prop = OwnedStr.fromSlice(alloc, prop) catch return ElementGrabError.OutOfMemory;
        errdefer owned_prop.deinit();

        let owned_val = OwnedStr.fromSlice(alloc, val) catch return ElementGrabError.OutOfMemory;
        errdefer owned_val.deinit();

        return CssStylePair {
            prop: move owned_prop,
            val: move owned_val,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.prop.deinit();
        _.val.deinit();
    }
}

/// Full specification of a DOM element grabbed in Design Mode for CapCode WUI / CapSurf.
pub struct GrabbedElementSpec {
    pub alloc: std.mem.Allocator,
    pub page_url: OwnedStr,
    pub tag_name: OwnedStr,
    pub dom_id: OwnedStr,
    pub class_list: OwnedStr,
    pub role_attr: OwnedStr,
    pub aria_label: OwnedStr,
    pub test_id: OwnedStr,
    pub text_preview: OwnedStr,
    pub outer_html: OwnedStr,
    pub selector: OwnedStr,
    pub rect: ElementBoxRect = ElementBoxRect{},
    pub styles: ManagedVec<CssStylePair>,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator): GrabbedElementSpec {
        return GrabbedElementSpec {
            alloc: alloc,
            page_url: OwnedStr.init(alloc),
            tag_name: OwnedStr.init(alloc),
            dom_id: OwnedStr.init(alloc),
            class_list: OwnedStr.init(alloc),
            role_attr: OwnedStr.init(alloc),
            aria_label: OwnedStr.init(alloc),
            test_id: OwnedStr.init(alloc),
            text_preview: OwnedStr.init(alloc),
            outer_html: OwnedStr.init(alloc),
            selector: OwnedStr.init(alloc),
            rect: ElementBoxRect{},
            styles: ManagedVec<CssStylePair>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.page_url.deinit();
            _.tag_name.deinit();
            _.dom_id.deinit();
            _.class_list.deinit();
            _.role_attr.deinit();
            _.aria_label.deinit();
            _.test_id.deinit();
            _.text_preview.deinit();
            _.outer_html.deinit();
            _.selector.deinit();

            let i: usize = 0;
            while (i < _.styles.items.len) : (i += 1) {
                let pair = *_.styles.items[i];
                pair.deinit();
            }
            _.styles.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn setPageUrl(*_, s: []const u8): void! {
        replaceOwnedStr(*_.page_url, s)?;
    }

    pub fn setTagName(*_, s: []const u8): void! {
        replaceOwnedStr(*_.tag_name, s)?;
    }

    pub fn setDomId(*_, s: []const u8): void! {
        replaceOwnedStr(*_.dom_id, s)?;
    }

    pub fn setClassList(*_, s: []const u8): void! {
        replaceOwnedStr(*_.class_list, s)?;
    }

    pub fn setRoleAttr(*_, s: []const u8): void! {
        replaceOwnedStr(*_.role_attr, s)?;
    }

    pub fn setAriaLabel(*_, s: []const u8): void! {
        replaceOwnedStr(*_.aria_label, s)?;
    }

    pub fn setTestId(*_, s: []const u8): void! {
        replaceOwnedStr(*_.test_id, s)?;
    }

    pub fn setTextPreview(*_, s: []const u8): void! {
        replaceOwnedStr(*_.text_preview, s)?;
    }

    pub fn setOuterHtml(*_, s: []const u8): void! {
        replaceOwnedStr(*_.outer_html, s)?;
    }

    pub fn setSelector(*_, s: []const u8): void! {
        replaceOwnedStr(*_.selector, s)?;
    }

    pub fn setRect(*_, r: ElementBoxRect) {
        _.rect = r;
    }

    pub fn addStyle(*_, prop: []const u8, val: []const u8): void! {
        let pair = CssStylePair.init(_.alloc, prop, val)?;
        errdefer pair.deinit();
        _.styles.push(move pair) catch return ElementGrabError.OutOfMemory;
    }

    pub fn styleCount(): usize {
        return _.styles.items.len;
    }
}

// ============================================================================
// Internal ASCII, UTF-8, Selector, Secret-Redaction & JSON Helpers
// ============================================================================

fn replaceOwnedStr(target: *OwnedStr, src: []const u8): void! {
    target.clearRetainingCapacity();
    if (src.len > 0) {
        target.appendSlice(src) catch return ElementGrabError.OutOfMemory;
    }
}

fn appendRaw(out: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        out.appendSlice(src) catch return ElementGrabError.OutOfMemory;
    }
}

fn appendByteSafe(out: *OwnedBytes, b: u8): void! {
    out.appendByte(b) catch return ElementGrabError.OutOfMemory;
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isAsciiSpace(s[start])) {
        start += 1;
    }
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn hasPrefixIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
    }
    return false;
}

fn appendLowerAscii(out: *OwnedBytes, s: []const u8): void! {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        appendByteSafe(out, toLowerAscii(s[i]))?;
    }
}

fn appendU32Decimal(out: *OwnedBytes, num: u32): void! {
    let buf: [16]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{num}) catch return ElementGrabError.OutOfMemory;
    appendRaw(out, text)?;
}

fn appendF64Number(out: *OwnedBytes, num: f64): void! {
    if (std.math.isNan(num) || std.math.isInf(num)) {
        appendRaw(out, "0")?;
        return;
    }
    let buf: [64]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{num}) catch return ElementGrabError.OutOfMemory;
    appendRaw(out, text)?;
}

fn isValidCssIdent(ident: []const u8): bool {
    if (ident.len == 0 || ident.len > 64) return false;
    const first = ident[0];
    if (first == '-') {
        if (ident.len == 1) return false;
        const second = ident[1];
        if (!isAsciiAlpha(second) && second != '_' && second != '-') return false;
    } else if (!isAsciiAlpha(first) && first != '_') {
        return false;
    }

    let i: usize = 1;
    while (i < ident.len) : (i += 1) {
        const c = ident[i];
        if (!isAsciiAlpha(c) && !isAsciiDigit(c) && c != '-' && c != '_') {
            return false;
        }
    }
    return true;
}

fn looksHashyClass(cls: []const u8): bool {
    if (hasPrefixIgnoreCase(cls, "css-") || hasPrefixIgnoreCase(cls, "sc-") || hasPrefixIgnoreCase(cls, "jsx-")) {
        return true;
    }
    if (cls.len >= 12) {
        let has_upper = false;
        let has_lower = false;
        let has_digit = false;
        let has_dash_or_us = false;
        let i: usize = 0;
        while (i < cls.len) : (i += 1) {
            const c = cls[i];
            if (c >= 'A' && c <= 'Z') has_upper = true;
            else if (c >= 'a' && c <= 'z') has_lower = true;
            else if (c >= '0' && c <= '9') has_digit = true;
            else if (c == '-' || c == '_') has_dash_or_us = true;
        }
        if (has_upper && has_digit && (has_lower || !has_dash_or_us)) {
            return true;
        }
    }
    return false;
}

fn isStableCssClass(cls: []const u8): bool {
    if (cls.len == 0 || cls.len > MAX_STABLE_CLASS_LEN) return false;
    let i: usize = 0;
    while (i < cls.len) : (i += 1) {
        const c = cls[i];
        if (c == ':' || c == '[' || c == ']' || c == '/' || c == '!' || c == '(' || c == ')') {
            return false;
        }
    }
    if (!isValidCssIdent(cls)) return false;
    if (looksHashyClass(cls)) return false;
    return true;
}

fn appendAttrEscaped(out: *OwnedBytes, raw: []const u8): void! {
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        if (c == '"' || c == '\\') {
            appendByteSafe(out, '\\')?;
        }
        appendByteSafe(out, c)?;
    }
}

/// Builds a minimal, stable CSS selector following strict Orca priority:
/// 1. `[data-testid="..."]`
/// 2. `#valid-id`
/// 3. `tag.cls1.cls2` (skipping noisy Tailwind/hash utility classes > 24 chars or with `:`/`[`)
/// 4. `tag:nth-child(N)`
pub fn buildMinimalSelector(
    alloc: std.mem.Allocator,
    tag: []const u8,
    dom_id: []const u8,
    test_id: []const u8,
    class_list: []const u8,
    nth_child: u32,
): OwnedStr! {
    let out = OwnedStr.init(alloc);
    errdefer out.deinit();

    const clean_test_id = trimAscii(test_id);
    if (clean_test_id.len > 0) {
        appendRaw(*out, "[data-testid=\"")?;
        appendAttrEscaped(*out, clean_test_id)?;
        appendRaw(*out, "\"]")?;
        return out;
    }

    const clean_id = trimAscii(dom_id);
    if (isValidCssIdent(clean_id) && !looksHashyClass(clean_id)) {
        appendByteSafe(*out, '#')?;
        appendRaw(*out, clean_id)?;
        return out;
    }

    const clean_tag = trimAscii(tag);
    const effective_tag: []const u8 = if (clean_tag.len > 0) clean_tag else "div";

    // Try up to 2 stable classes from `class_list`.
    let cls_buf = OwnedStr.init(alloc);
    defer cls_buf.deinit();
    let cls_count: usize = 0;
    let pos: usize = 0;
    while (pos < class_list.len && cls_count < MAX_SELECTOR_CLASSES) {
        while (pos < class_list.len && isAsciiSpace(class_list[pos])) {
            pos += 1;
        }
        const tok_start = pos;
        while (pos < class_list.len && !isAsciiSpace(class_list[pos])) {
            pos += 1;
        }
        const tok = class_list[tok_start..pos];
        if (tok.len > 0 && isStableCssClass(tok)) {
            appendByteSafe(*cls_buf, '.')?;
            appendRaw(*cls_buf, tok)?;
            cls_count += 1;
        }
    }

    if (cls_count > 0) {
        appendLowerAscii(*out, effective_tag)?;
        appendRaw(*out, cls_buf.asSlice())?;
        return out;
    }

    const idx: u32 = if (nth_child == 0) 1 else nth_child;
    appendLowerAscii(*out, effective_tag)?;
    appendRaw(*out, ":nth-child(")?;
    appendU32Decimal(*out, idx)?;
    appendByteSafe(*out, ')')?;
    return out;
}

// ============================================================================
// HTML Attribute Secret Redaction & UTF-8-Safe Truncation
// ============================================================================

fn isAlwaysSensitiveAttr(attr_name: []const u8): bool {
    if (eqlIgnoreCase(attr_name, "data-token")
        || eqlIgnoreCase(attr_name, "data-secret")
        || eqlIgnoreCase(attr_name, "authorization")
        || eqlIgnoreCase(attr_name, "x-api-key")
        || eqlIgnoreCase(attr_name, "x-auth-token")
        || eqlIgnoreCase(attr_name, "data-api-key")
        || eqlIgnoreCase(attr_name, "data-apikey")
        || eqlIgnoreCase(attr_name, "data-auth")
        || eqlIgnoreCase(attr_name, "data-password")
        || eqlIgnoreCase(attr_name, "data-credential"))
    {
        return true;
    }
    if (hasPrefixIgnoreCase(attr_name, "data-")) {
        if (containsIgnoreCase(attr_name, "token")
            || containsIgnoreCase(attr_name, "secret")
            || containsIgnoreCase(attr_name, "password")
            || containsIgnoreCase(attr_name, "apikey"))
        {
            return true;
        }
    }
    return false;
}

fn tagNeedsValueRedaction(tag_slice: []const u8): bool {
    return containsIgnoreCase(tag_slice, "password")
        || containsIgnoreCase(tag_slice, "passwd")
        || containsIgnoreCase(tag_slice, "token")
        || containsIgnoreCase(tag_slice, "secret")
        || containsIgnoreCase(tag_slice, "api-key")
        || containsIgnoreCase(tag_slice, "api_key")
        || containsIgnoreCase(tag_slice, "apikey")
        || containsIgnoreCase(tag_slice, "credential")
        || containsIgnoreCase(tag_slice, "authorization");
}

fn attrValueLooksSecret(raw_val: []const u8): bool {
    if (raw_val.len == 0) return false;
    if (containsIgnoreCase(raw_val, "bearer ")
        || hasPrefixIgnoreCase(raw_val, "sk-")
        || hasPrefixIgnoreCase(raw_val, "ghp_")
        || hasPrefixIgnoreCase(raw_val, "gho_")
        || hasPrefixIgnoreCase(raw_val, "glpat-")
        || hasPrefixIgnoreCase(raw_val, "xoxb-"))
    {
        return true;
    }
    // JWT token prefix heuristic: `eyJ... . ...`
    if (raw_val.len >= 20 && std.mem.eql(u8, raw_val[0..3], "eyJ")) {
        let i: usize = 3;
        while (i < raw_val.len) : (i += 1) {
            if (raw_val[i] == '.') return true;
        }
    }
    return false;
}

fn findOpeningTagEnd(html: []const u8, open_pos: usize): usize {
    let i: usize = open_pos + 1;
    let quote: u8 = 0;
    while (i < html.len) : (i += 1) {
        const c = html[i];
        if (quote != 0) {
            if (c == quote) quote = 0;
        } else {
            if (c == '"' || c == '\'') {
                quote = c;
            } else if (c == '>') {
                return i;
            }
        }
    }
    return html.len;
}

fn sanitizeOpeningTag(out: *OwnedBytes, tag_slice: []const u8): void! {
    const redact_val_attr = tagNeedsValueRedaction(tag_slice);
    // Emit '<' and tag name
    let pos: usize = 0;
    if (pos < tag_slice.len && tag_slice[pos] == '<') {
        appendByteSafe(out, '<')?;
        pos += 1;
    }
    while (pos < tag_slice.len && !isAsciiSpace(tag_slice[pos]) && tag_slice[pos] != '>' && tag_slice[pos] != '/') {
        appendByteSafe(out, tag_slice[pos])?;
        pos += 1;
    }

    while (pos < tag_slice.len) {
        // Copy whitespace or closing punctuation
        while (pos < tag_slice.len && (isAsciiSpace(tag_slice[pos]) || tag_slice[pos] == '/' || tag_slice[pos] == '>')) {
            appendByteSafe(out, tag_slice[pos])?;
            pos += 1;
        }
        if (pos >= tag_slice.len) break;

        // Parse attribute name
        const name_start = pos;
        while (pos < tag_slice.len
            && !isAsciiSpace(tag_slice[pos])
            && tag_slice[pos] != '='
            && tag_slice[pos] != '>'
            && tag_slice[pos] != '/')
        {
            pos += 1;
        }
        const attr_name = tag_slice[name_start..pos];
        appendRaw(out, attr_name)?;

        // Check for optional whitespace + '='
        let eq_scan = pos;
        while (eq_scan < tag_slice.len && isAsciiSpace(tag_slice[eq_scan])) {
            eq_scan += 1;
        }
        if (eq_scan >= tag_slice.len || tag_slice[eq_scan] != '=') {
            continue;
        }

        // Copy up to and including '=' and any whitespace after '='
        appendRaw(out, tag_slice[pos .. eq_scan + 1])?;
        pos = eq_scan + 1;
        while (pos < tag_slice.len && isAsciiSpace(tag_slice[pos])) {
            appendByteSafe(out, tag_slice[pos])?;
            pos += 1;
        }
        if (pos >= tag_slice.len) break;

        let quote: u8 = 0;
        let val_start = pos;
        let val_end = pos;
        if (tag_slice[pos] == '"' || tag_slice[pos] == '\'') {
            quote = tag_slice[pos];
            pos += 1;
            val_start = pos;
            while (pos < tag_slice.len && tag_slice[pos] != quote) {
                pos += 1;
            }
            val_end = pos;
            if (pos < tag_slice.len && tag_slice[pos] == quote) {
                pos += 1;
            }
        } else {
            val_start = pos;
            while (pos < tag_slice.len
                && !isAsciiSpace(tag_slice[pos])
                && tag_slice[pos] != '>'
                && tag_slice[pos] != '/')
            {
                pos += 1;
            }
            val_end = pos;
        }

        const raw_val = tag_slice[val_start..val_end];
        const should_redact = isAlwaysSensitiveAttr(attr_name)
            || (eqlIgnoreCase(attr_name, "value") && (redact_val_attr || attrValueLooksSecret(raw_val)));

        if (should_redact) {
            const emit_quote: u8 = if (quote != 0) quote else '"';
            appendByteSafe(out, emit_quote)?;
            appendRaw(out, "[REDACTED]")?;
            appendByteSafe(out, emit_quote)?;
        } else {
            if (quote != 0) appendByteSafe(out, quote)?;
            appendRaw(out, raw_val)?;
            if (quote != 0) appendByteSafe(out, quote)?;
        }
    }
}

fn utf8SequenceLen(first_byte: u8): usize {
    if (first_byte < 0x80) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    if ((first_byte & 0xF8) == 0xF0) return 4;
    return 1;
}

fn utf8SafeCutIndex(data: []const u8, max_len: usize): usize {
    if (max_len >= data.len) return data.len;
    if (max_len == 0) return 0;

    let cut = max_len;
    while (cut > 0 && (data[cut] & 0xC0) == 0x80) {
        cut -= 1;
    }
    if (cut > 0 && cut == max_len) {
        let lead = cut - 1;
        let back: usize = 0;
        while (lead > 0 && back < 3 && (data[lead] & 0xC0) == 0x80) {
            lead -= 1;
            back += 1;
        }
        const seq_len = utf8SequenceLen(data[lead]);
        if (lead + seq_len > cut) {
            return lead;
        }
    }
    return cut;
}

/// Redacts sensitive attributes (`value="..."` on password/token inputs, `data-token="..."`,
/// `data-secret="..."`, `authorization="..."`, etc.) and safely truncates on UTF-8 boundaries.
/// `max_bytes == 0` disables truncation.
pub fn sanitizeGrabbedHtml(
    alloc: std.mem.Allocator,
    raw_html: []const u8,
    max_bytes: usize,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let pos: usize = 0;
    while (pos < raw_html.len) {
        if (raw_html[pos] == '<' && (pos + 1) < raw_html.len && isAsciiAlpha(raw_html[pos + 1])) {
            const close_idx = findOpeningTagEnd(raw_html, pos);
            const slice_end = if (close_idx < raw_html.len) (close_idx + 1) else raw_html.len;
            sanitizeOpeningTag(*out, raw_html[pos..slice_end])?;
            pos = slice_end;
        } else {
            appendByteSafe(*out, raw_html[pos])?;
            pos += 1;
        }
    }

    if (max_bytes > 0 && out.len > max_bytes) {
        const safe_cut = utf8SafeCutIndex(out.asSlice(), max_bytes);
        out.truncate(safe_cut);
    }

    return out;
}

// ============================================================================
// Design Mode Context Prompt & RFC 8259 JSON Formatters
// ============================================================================

fn hexLower(nibble: u8): u8 {
    if (nibble < 10) return '0' + nibble;
    return 'a' + (nibble - 10);
}

fn appendJsonQuoted(out: *OwnedBytes, raw: []const u8): void! {
    appendByteSafe(out, '"')?;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        switch (c) {
            '"' => appendRaw(out, "\\\"")?,
            '\\' => appendRaw(out, "\\\\")?,
            0x08 => appendRaw(out, "\\b")?,
            0x0C => appendRaw(out, "\\f")?,
            '\n' => appendRaw(out, "\\n")?,
            '\r' => appendRaw(out, "\\r")?,
            '\t' => appendRaw(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = ['\\', 'u', '0', '0', hexLower(c >> 4), hexLower(c & 0x0F)];
                    appendRaw(out, esc[0..])?;
                } else {
                    appendByteSafe(out, c)?;
                }
            },
        }
    }
    appendByteSafe(out, '"')?;
}

fn resolveEffectiveSelector(alloc: std.mem.Allocator, elem: GrabbedElementSpec): OwnedStr! {
    const existing = trimAscii(elem.selector.asSlice());
    if (existing.len > 0) {
        return OwnedStr.fromSlice(alloc, existing) catch return ElementGrabError.OutOfMemory;
    }
    return buildMinimalSelector(
        alloc,
        elem.tag_name.asSlice(),
        elem.dom_id.asSlice(),
        elem.test_id.asSlice(),
        elem.class_list.asSlice(),
        1,
    );
}

/// Formats a ready-to-paste Design Mode context block (Selector, Rect, Computed Styles,
/// Sanitized HTML) for CapCode WUI / CapSurf agent prompts.
pub fn formatElementGrabPrompt(
    alloc: std.mem.Allocator,
    elem: GrabbedElementSpec,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let sel = resolveEffectiveSelector(alloc, elem)?;
    defer sel.deinit();

    let safe_html = sanitizeGrabbedHtml(alloc, elem.outer_html.asSlice(), DEFAULT_SANITIZED_HTML_MAX_BYTES)?;
    defer safe_html.deinit();

    appendRaw(*out, "### Selected Browser Element\n")?;
    if (elem.page_url.len > 0) {
        appendRaw(*out, "- **Page URL**: `")?;
        appendRaw(*out, elem.page_url.asSlice())?;
        appendRaw(*out, "`\n")?;
    }
    appendRaw(*out, "- **Selector**: `")?;
    appendRaw(*out, sel.asSlice())?;
    appendRaw(*out, "`\n")?;

    if (elem.tag_name.len > 0) {
        appendRaw(*out, "- **Tag**: `<")?;
        appendLowerAscii(*out, elem.tag_name.asSlice())?;
        appendRaw(*out, ">`\n")?;
    }
    if (elem.role_attr.len > 0) {
        appendRaw(*out, "- **Role**: `")?;
        appendRaw(*out, elem.role_attr.asSlice())?;
        appendRaw(*out, "`\n")?;
    }
    if (elem.aria_label.len > 0) {
        appendRaw(*out, "- **ARIA Label**: ")?;
        appendRaw(*out, elem.aria_label.asSlice())?;
        appendByteSafe(*out, '\n')?;
    }
    if (elem.test_id.len > 0) {
        appendRaw(*out, "- **Test ID**: `")?;
        appendRaw(*out, elem.test_id.asSlice())?;
        appendRaw(*out, "`\n")?;
    }

    appendRaw(*out, "- **Rect**: x=")?;
    appendF64Number(*out, elem.rect.x)?;
    appendRaw(*out, ", y=")?;
    appendF64Number(*out, elem.rect.y)?;
    appendRaw(*out, ", width=")?;
    appendF64Number(*out, elem.rect.width)?;
    appendRaw(*out, ", height=")?;
    appendF64Number(*out, elem.rect.height)?;
    appendByteSafe(*out, '\n')?;

    if (elem.text_preview.len > 0) {
        appendRaw(*out, "- **Text**: ")?;
        appendRaw(*out, elem.text_preview.asSlice())?;
        appendByteSafe(*out, '\n')?;
    }

    if (elem.styles.items.len > 0) {
        appendRaw(*out, "\n#### Computed Styles\n")?;
        let i: usize = 0;
        while (i < elem.styles.items.len) : (i += 1) {
            appendRaw(*out, "- `")?;
            appendRaw(*out, elem.styles.items[i].prop.asSlice())?;
            appendRaw(*out, "`: ")?;
            appendRaw(*out, elem.styles.items[i].val.asSlice())?;
            appendByteSafe(*out, '\n')?;
        }
    }

    if (safe_html.len > 0) {
        appendRaw(*out, "\n#### Sanitized HTML\n```html\n")?;
        appendRaw(*out, safe_html.asSlice())?;
        if (safe_html.asSlice()[safe_html.len - 1] != '\n') {
            appendByteSafe(*out, '\n')?;
        }
        appendRaw(*out, "```\n")?;
    }

    return out;
}

/// Serializes a grabbed browser element specification to RFC 8259 JSON (with HTML sanitized).
pub fn serializeElementGrabJson(
    alloc: std.mem.Allocator,
    elem: GrabbedElementSpec,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let sel = resolveEffectiveSelector(alloc, elem)?;
    defer sel.deinit();

    let safe_html = sanitizeGrabbedHtml(alloc, elem.outer_html.asSlice(), DEFAULT_SANITIZED_HTML_MAX_BYTES)?;
    defer safe_html.deinit();

    appendRaw(*out, "{\"page_url\":")?;
    appendJsonQuoted(*out, elem.page_url.asSlice())?;
    appendRaw(*out, ",\"tag_name\":")?;
    appendJsonQuoted(*out, elem.tag_name.asSlice())?;
    appendRaw(*out, ",\"dom_id\":")?;
    appendJsonQuoted(*out, elem.dom_id.asSlice())?;
    appendRaw(*out, ",\"class_list\":")?;
    appendJsonQuoted(*out, elem.class_list.asSlice())?;
    appendRaw(*out, ",\"role_attr\":")?;
    appendJsonQuoted(*out, elem.role_attr.asSlice())?;
    appendRaw(*out, ",\"aria_label\":")?;
    appendJsonQuoted(*out, elem.aria_label.asSlice())?;
    appendRaw(*out, ",\"test_id\":")?;
    appendJsonQuoted(*out, elem.test_id.asSlice())?;
    appendRaw(*out, ",\"text_preview\":")?;
    appendJsonQuoted(*out, elem.text_preview.asSlice())?;
    appendRaw(*out, ",\"selector\":")?;
    appendJsonQuoted(*out, sel.asSlice())?;
    appendRaw(*out, ",\"outer_html\":")?;
    appendJsonQuoted(*out, safe_html.asSlice())?;
    appendRaw(*out, ",\"rect\":{\"x\":")?;
    appendF64Number(*out, elem.rect.x)?;
    appendRaw(*out, ",\"y\":")?;
    appendF64Number(*out, elem.rect.y)?;
    appendRaw(*out, ",\"width\":")?;
    appendF64Number(*out, elem.rect.width)?;
    appendRaw(*out, ",\"height\":")?;
    appendF64Number(*out, elem.rect.height)?;
    appendRaw(*out, "},\"styles\":[")?;

    let i: usize = 0;
    while (i < elem.styles.items.len) : (i += 1) {
        if (i > 0) {
            appendByteSafe(*out, ',')?;
        }
        appendRaw(*out, "{\"prop\":")?;
        appendJsonQuoted(*out, elem.styles.items[i].prop.asSlice())?;
        appendRaw(*out, ",\"val\":")?;
        appendJsonQuoted(*out, elem.styles.items[i].val.asSlice())?;
        appendByteSafe(*out, '}')?;
    }

    appendRaw(*out, "]}")?;
    return out;
}
