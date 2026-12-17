// @cap/browser-use — Pure-CP Browser-Use Agent observation/action loop adapter.
// Bridges cap:harness (`initBrowserUse` + `LoopGuard`) with headless browsers (cap:cdp / CapSurf).
// Zero external C/FFI deps, deterministic `~init()` / `deinit()` RAII.

const std = @import("std");

pub const BROWSER_USE_VERSION: []const u8 = "1.0.0";
const MAX_JSON_DEPTH: usize = 64;
const TRACKER_RING_CAPACITY: usize = 64;
const FNV1A_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV1A_PRIME: u64 = 0x100000001b3;

pub err BrowserUseError {
    OutOfMemory,
    InvalidJson,
    MissingField,
    UnknownAction,
    InvalidFieldType,
    ElementNotFound,
    ElementDisabled,
}

// ============================================================================
// 1. Low-Level FNV-1a, String & RFC 8259 JSON Helpers
// ============================================================================

fn fnv1aBytes(hash: u64, data: []const u8): u64 {
    let h = hash;
    let i: usize = 0;
    while (i < data.len) {
        h ^= (data[i] as u64);
        h = h *% FNV1A_PRIME;
        i += 1;
    }
    return h;
}

fn fnv1aByte(hash: u64, b: u8): u64 {
    let h = hash ^ (b as u64);
    h = h *% FNV1A_PRIME;
    return h;
}

fn fnv1aU32(hash: u64, v: u32): u64 {
    let h = fnv1aByte(hash, (v & 0xFF) as u8);
    h = fnv1aByte(h, ((v >> 8) & 0xFF) as u8);
    h = fnv1aByte(h, ((v >> 16) & 0xFF) as u8);
    h = fnv1aByte(h, ((v >> 24) & 0xFF) as u8);
    return h;
}

fn fnv1aI32(hash: u64, v: i32): u64 {
    const bits: u32 = @bitCast(v);
    return fnv1aU32(hash, bits);
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

fn isJsonWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn appendU32(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): void! {
    let tmp: [16]u8 = [0; 16];
    const s = std.fmt.bufPrint(tmp[0..], "{d}", .{v}) catch return BrowserUseError.OutOfMemory;
    out.appendSlice(alloc, s) catch return BrowserUseError.OutOfMemory;
}

fn appendI32(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i32): void! {
    let tmp: [16]u8 = [0; 16];
    const s = std.fmt.bufPrint(tmp[0..], "{d}", .{v}) catch return BrowserUseError.OutOfMemory;
    out.appendSlice(alloc, s) catch return BrowserUseError.OutOfMemory;
}

fn appendHexU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): void! {
    let tmp: [16]u8 = [0; 16];
    const s = std.fmt.bufPrint(tmp[0..], "{x:0>16}", .{v}) catch return BrowserUseError.OutOfMemory;
    out.appendSlice(alloc, s) catch return BrowserUseError.OutOfMemory;
}

fn appendCompactText(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), raw: []const u8): void! {
    let i: usize = 0;
    let pending_space = false;
    let emitted = false;
    while (i < raw.len) {
        const c = raw[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (emitted) {
                pending_space = true;
            }
        } else {
            if (pending_space) {
                out.append(alloc, ' ') catch return BrowserUseError.OutOfMemory;
                pending_space = false;
            }
            out.append(alloc, c) catch return BrowserUseError.OutOfMemory;
            emitted = true;
        }
        i += 1;
    }
}

fn appendAttrQuoted(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    out.append(alloc, '"') catch return BrowserUseError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return BrowserUseError.OutOfMemory;
        } else if (c == '\r' || c == '\n' || c == '\t') {
            out.append(alloc, ' ') catch return BrowserUseError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return BrowserUseError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return BrowserUseError.OutOfMemory;
}

fn appendJsonString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): void! {
    const hex_chars = "0123456789abcdef";
    out.append(alloc, '"') catch return BrowserUseError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return BrowserUseError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return BrowserUseError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return BrowserUseError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return BrowserUseError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return BrowserUseError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return BrowserUseError.OutOfMemory;
        } else if (c == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return BrowserUseError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = ['\\', 'u', '0', '0', hex_chars[(c >> 4) & 0x0F], hex_chars[c & 0x0F]];
            out.appendSlice(alloc, esc[0..]) catch return BrowserUseError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return BrowserUseError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return BrowserUseError.OutOfMemory;
}

fn hexVal(c: u8): u16? {
    if (c >= '0' && c <= '9') return (c - '0') as u16;
    if (c >= 'a' && c <= 'f') return (c - 'a' + 10) as u16;
    if (c >= 'A' && c <= 'F') return (c - 'A' + 10) as u16;
    return null;
}

fn parseHex4(s: []const u8): u16? {
    if (s.len < 4) return null;
    const h0 = hexVal(s[0]) ?? return null;
    const h1 = hexVal(s[1]) ?? return null;
    const h2 = hexVal(s[2]) ?? return null;
    const h3 = hexVal(s[3]) ?? return null;
    return (h0 << 12) | (h1 << 8) | (h2 << 4) | h3;
}

fn appendUtf8Codepoint(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u21): void! {
    let buf: [4]u8 = [0; 4];
    const n = std.unicode.utf8Encode(cp, buf[0..]) catch return BrowserUseError.InvalidJson;
    out.appendSlice(alloc, buf[0..n]) catch return BrowserUseError.OutOfMemory;
}

fn freeOwnedStr(alloc: std.mem.Allocator, s: []const u8) {
    if (s.len > 0) {
        alloc.free(s);
    }
}

// ============================================================================
// 2. Interactive DOM Element Indexer (`DomRole`, `DomElement`, `PageObservation`)
// ============================================================================

pub enum DomRole {
    Button,
    Link,
    Input,
    Textarea,
    Select,
    Checkbox,
    Radio,
    Tab,
    MenuItem,
    Text,
    Image,
    Unknown,
}

pub fn domRoleName(role: DomRole): []const u8 {
    return switch (role) {
        DomRole.Button => "button",
        DomRole.Link => "link",
        DomRole.Input => "input",
        DomRole.Textarea => "textarea",
        DomRole.Select => "select",
        DomRole.Checkbox => "checkbox",
        DomRole.Radio => "radio",
        DomRole.Tab => "tab",
        DomRole.MenuItem => "menuitem",
        DomRole.Text => "text",
        DomRole.Image => "image",
        DomRole.Unknown => "unknown",
    };
}

pub fn isInteractiveRole(role: DomRole): bool {
    return switch (role) {
        DomRole.Button,
        DomRole.Link,
        DomRole.Input,
        DomRole.Textarea,
        DomRole.Select,
        DomRole.Checkbox,
        DomRole.Radio,
        DomRole.Tab,
        DomRole.MenuItem => true,
        DomRole.Text,
        DomRole.Image,
        DomRole.Unknown => false,
    };
}

/// Infers `DomRole` from HTML tag name, optional ARIA `role` attribute, and `<input type=...>`.
pub fn domRoleFromTagAndAttr(tag: []const u8, role_attr: []const u8, input_type: []const u8): DomRole {
    if (role_attr.len > 0) {
        if (asciiEqlIgnoreCase(role_attr, "button")) return DomRole.Button;
        if (asciiEqlIgnoreCase(role_attr, "link")) return DomRole.Link;
        if (asciiEqlIgnoreCase(role_attr, "textbox") || asciiEqlIgnoreCase(role_attr, "searchbox")) return DomRole.Input;
        if (asciiEqlIgnoreCase(role_attr, "combobox") || asciiEqlIgnoreCase(role_attr, "listbox")) return DomRole.Select;
        if (asciiEqlIgnoreCase(role_attr, "checkbox") || asciiEqlIgnoreCase(role_attr, "switch")) return DomRole.Checkbox;
        if (asciiEqlIgnoreCase(role_attr, "radio")) return DomRole.Radio;
        if (asciiEqlIgnoreCase(role_attr, "tab")) return DomRole.Tab;
        if (asciiEqlIgnoreCase(role_attr, "menuitem")) return DomRole.MenuItem;
        if (asciiEqlIgnoreCase(role_attr, "img")) return DomRole.Image;
    }
    if (asciiEqlIgnoreCase(tag, "button")) return DomRole.Button;
    if (asciiEqlIgnoreCase(tag, "a")) return DomRole.Link;
    if (asciiEqlIgnoreCase(tag, "textarea")) return DomRole.Textarea;
    if (asciiEqlIgnoreCase(tag, "select")) return DomRole.Select;
    if (asciiEqlIgnoreCase(tag, "img")) return DomRole.Image;
    if (asciiEqlIgnoreCase(tag, "input")) {
        if (asciiEqlIgnoreCase(input_type, "checkbox")) return DomRole.Checkbox;
        if (asciiEqlIgnoreCase(input_type, "radio")) return DomRole.Radio;
        if (asciiEqlIgnoreCase(input_type, "submit") || asciiEqlIgnoreCase(input_type, "button") || asciiEqlIgnoreCase(input_type, "reset")) {
            return DomRole.Button;
        }
        return DomRole.Input;
    }
    if (asciiEqlIgnoreCase(tag, "p") || asciiEqlIgnoreCase(tag, "span") || asciiEqlIgnoreCase(tag, "div") || asciiEqlIgnoreCase(tag, "h1") || asciiEqlIgnoreCase(tag, "h2") || asciiEqlIgnoreCase(tag, "h3") || asciiEqlIgnoreCase(tag, "label")) {
        return DomRole.Text;
    }
    return DomRole.Unknown;
}

pub struct DomElement {
    index: u32 = 0,
    role: DomRole = DomRole.Unknown,
    tag: []const u8 = "",
    text: []const u8 = "",
    aria_label: []const u8 = "",
    href: []const u8 = "",
    placeholder: []const u8 = "",
    selector: []const u8 = "",
    visible: bool = true,
    enabled: bool = true,
}

pub struct PageObservation {
    url: []const u8 = "",
    title: []const u8 = "",
    elements: []const DomElement,
    text_excerpt: []const u8 = "",
    scroll_y: i32 = 0,
    viewport_h: u32 = 0,
    doc_h: u32 = 0,
}

/// Filters invisible elements from `raw_elements` and assigns deterministic 1-based
/// indices (`[1]`, `[2]`, ...) to visible elements. Caller owns the returned slice.
pub fn buildElementMap(alloc: std.mem.Allocator, raw_elements: []const DomElement): ([]DomElement)! {
    let out: std.ArrayListUnmanaged(DomElement) = .empty;
    errdefer out.deinit(alloc);

    let next_idx: u32 = 1;
    let i: usize = 0;
    while (i < raw_elements.len) {
        const src = raw_elements[i];
        if (src.visible) {
            let indexed = src;
            indexed.index = next_idx;
            next_idx += 1;
            out.append(alloc, indexed) catch return BrowserUseError.OutOfMemory;
        }
        i += 1;
    }

    return out.toOwnedSlice(alloc) catch return BrowserUseError.OutOfMemory;
}

/// Renders a compact, token-budgeted interactive page map for LLM prompts:
/// ```
/// URL: https://example.com/login
/// Title: Sign In
/// [1] <button> Sign In
/// [2] <input placeholder="Email">
/// ```
/// Skips invisible elements and strictly enforces `result.len <= max_chars`.
pub fn formatObservationForLlm(
    alloc: std.mem.Allocator,
    obs: *const PageObservation,
    max_chars: usize,
): ([]u8)! {
    if (max_chars == 0) {
        return alloc.alloc(u8, 0) catch return BrowserUseError.OutOfMemory;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    // Header: URL & Title
    out.appendSlice(alloc, "URL: ") catch return BrowserUseError.OutOfMemory;
    out.appendSlice(alloc, obs.url) catch return BrowserUseError.OutOfMemory;
    out.append(alloc, '\n') catch return BrowserUseError.OutOfMemory;

    out.appendSlice(alloc, "Title: ") catch return BrowserUseError.OutOfMemory;
    appendCompactText(alloc, &out, obs.title)?;
    out.append(alloc, '\n') catch return BrowserUseError.OutOfMemory;

    if (obs.doc_h > 0 || obs.viewport_h > 0) {
        out.appendSlice(alloc, "Scroll: ") catch return BrowserUseError.OutOfMemory;
        appendI32(alloc, &out, obs.scroll_y)?;
        out.append(alloc, '/') catch return BrowserUseError.OutOfMemory;
        appendU32(alloc, &out, obs.doc_h)?;
        out.appendSlice(alloc, " (vh=") catch return BrowserUseError.OutOfMemory;
        appendU32(alloc, &out, obs.viewport_h)?;
        out.appendSlice(alloc, ")\n") catch return BrowserUseError.OutOfMemory;
    }

    // Visible interactive elements
    let fallback_idx: u32 = 1;
    let i: usize = 0;
    while (i < obs.elements.len) {
        const el = obs.elements[i];
        i += 1;
        if (!el.visible) {
            continue;
        }
        const display_idx = if (el.index > 0) el.index else fallback_idx;
        fallback_idx += 1;

        out.append(alloc, '[') catch return BrowserUseError.OutOfMemory;
        appendU32(alloc, &out, display_idx)?;
        out.appendSlice(alloc, "] <") catch return BrowserUseError.OutOfMemory;

        const tag_name = if (el.tag.len > 0) el.tag else domRoleName(el.role);
        out.appendSlice(alloc, tag_name) catch return BrowserUseError.OutOfMemory;

        if (el.placeholder.len > 0) {
            out.appendSlice(alloc, " placeholder=") catch return BrowserUseError.OutOfMemory;
            appendAttrQuoted(alloc, &out, el.placeholder)?;
        }
        if (el.aria_label.len > 0 && !std.mem.eql(u8, el.aria_label, el.text)) {
            out.appendSlice(alloc, " aria=") catch return BrowserUseError.OutOfMemory;
            appendAttrQuoted(alloc, &out, el.aria_label)?;
        }
        if (el.href.len > 0) {
            out.appendSlice(alloc, " href=") catch return BrowserUseError.OutOfMemory;
            appendAttrQuoted(alloc, &out, el.href)?;
        }
        if (!el.enabled) {
            out.appendSlice(alloc, " disabled") catch return BrowserUseError.OutOfMemory;
        }

        out.append(alloc, '>') catch return BrowserUseError.OutOfMemory;

        if (el.text.len > 0) {
            out.append(alloc, ' ') catch return BrowserUseError.OutOfMemory;
            appendCompactText(alloc, &out, el.text)?;
        }
        out.append(alloc, '\n') catch return BrowserUseError.OutOfMemory;

        // Early stop once we already exceeded max_chars so huge DOMs stay fast
        if (out.items.len > max_chars + 16) {
            break;
        }
    }

    if (obs.text_excerpt.len > 0 && out.items.len < max_chars) {
        out.appendSlice(alloc, "Excerpt: ") catch return BrowserUseError.OutOfMemory;
        appendCompactText(alloc, &out, obs.text_excerpt)?;
        out.append(alloc, '\n') catch return BrowserUseError.OutOfMemory;
    }

    // Trim trailing newline when not truncated
    if (out.items.len > 0 && out.items.len <= max_chars && out.items[out.items.len - 1] == '\n') {
        out.items.len -= 1;
    }

    // Strict max_chars truncation (preserving UTF-8 codepoint boundaries)
    if (out.items.len > max_chars) {
        if (max_chars >= 3) {
            let cut = max_chars - 3;
            while (cut > 0 && (out.items[cut] & 0xC0) == 0x80) {
                cut -= 1;
            }
            out.items.len = cut;
            out.appendSlice(alloc, "...") catch return BrowserUseError.OutOfMemory;
        } else {
            let cut = max_chars;
            while (cut > 0 && (out.items[cut] & 0xC0) == 0x80) {
                cut -= 1;
            }
            out.items.len = cut;
        }
    }

    return out.toOwnedSlice(alloc) catch return BrowserUseError.OutOfMemory;
}

// ============================================================================
// 3. Structured Browser Action Codec & Element Bounds Validation
// ============================================================================

pub enum BrowserActionKind {
    Navigate,
    Click,
    Type,
    Scroll,
    Wait,
    Back,
    Extract,
    Done,
}

pub fn browserActionKindName(kind: BrowserActionKind): []const u8 {
    return switch (kind) {
        BrowserActionKind.Navigate => "navigate",
        BrowserActionKind.Click => "click",
        BrowserActionKind.Type => "type",
        BrowserActionKind.Scroll => "scroll",
        BrowserActionKind.Wait => "wait",
        BrowserActionKind.Back => "back",
        BrowserActionKind.Extract => "extract",
        BrowserActionKind.Done => "done",
    };
}

/// Structured browser action with deterministic `~init()` / `deinit()` RAII.
/// When created by static constructors (`BrowserAction.click(...)`, etc.), string
/// fields are borrowed (`alive == false`) and `~init()` is a safe no-op.
/// When created by `parseBrowserActionJson(alloc, ...)`, string fields are owned
/// (`alive == true`) and freed automatically on scope exit or explicit `deinit()`.
pub struct BrowserAction {
    alloc: std.mem.Allocator? = null,
    kind: BrowserActionKind = BrowserActionKind.Back,
    element_index: u32 = 0,
    url: []const u8 = "",
    text: []const u8 = "",
    submit: bool = false,
    delta_y: i32 = 0,
    wait_ms: u32 = 0,
    query: []const u8 = "",
    answer: []const u8 = "",
    alive: bool = false,

    pub static fn navigate(url: []const u8): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Navigate,
            url: url,
        };
    }

    pub static fn click(element_index: u32): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Click,
            element_index: element_index,
        };
    }

    pub static fn typeText(element_index: u32, text: []const u8, submit: bool): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Type,
            element_index: element_index,
            text: text,
            submit: submit,
        };
    }

    pub static fn scroll(delta_y: i32): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Scroll,
            delta_y: delta_y,
        };
    }

    pub static fn wait(ms: u32): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Wait,
            wait_ms: ms,
        };
    }

    pub static fn back(): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Back,
        };
    }

    pub static fn extract(query: []const u8): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Extract,
            query: query,
        };
    }

    pub static fn done(answer: []const u8): BrowserAction {
        return BrowserAction {
            kind: BrowserActionKind.Done,
            answer: answer,
        };
    }

    ~init() {
        if (_.alive) {
            if (a := _.alloc) {
                freeOwnedStr(a, _.url);
                freeOwnedStr(a, _.text);
                freeOwnedStr(a, _.query);
                freeOwnedStr(a, _.answer);
            }
            _.url = "";
            _.text = "";
            _.query = "";
            _.answer = "";
            _.alloc = null;
            _.alive = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

/// Resolves 1-based `index` against `obs.elements`, enforcing visibility and enabled state.
/// Returns `BrowserUseError.ElementNotFound` if out-of-bounds or hidden, and
/// `BrowserUseError.ElementDisabled` if the target element is disabled.
pub fn resolveTargetElement(obs: *const PageObservation, index: u32): DomElement! {
    if (index == 0) {
        return BrowserUseError.ElementNotFound;
    }

    let fallback_idx: u32 = 1;
    let i: usize = 0;
    while (i < obs.elements.len) {
        const el = obs.elements[i];
        i += 1;

        if (!el.visible) {
            // If an explicit index matched a hidden element, treat as not found
            continue;
        }

        const effective_idx = if (el.index > 0) el.index else fallback_idx;
        fallback_idx += 1;

        if (effective_idx == index) {
            if (!el.enabled) {
                return BrowserUseError.ElementDisabled;
            }
            return el;
        }
    }

    return BrowserUseError.ElementNotFound;
}

/// Validates a `BrowserAction` against the current `PageObservation`.
pub fn validateActionAgainstObservation(obs: *const PageObservation, action: *const BrowserAction): void! {
    switch (action.kind) {
        BrowserActionKind.Click, BrowserActionKind.Type => {
            const _el = resolveTargetElement(obs, action.element_index)?;
        },
        BrowserActionKind.Navigate => {
            if (action.url.len == 0) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Extract => {
            if (action.query.len == 0) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Scroll,
        BrowserActionKind.Wait,
        BrowserActionKind.Back,
        BrowserActionKind.Done => {},
    }
}

/// Serializes `action` to strict RFC 8259 JSON. Caller owns the returned slice.
pub fn actionToJson(alloc: std.mem.Allocator, action: *const BrowserAction): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"action\":") catch return BrowserUseError.OutOfMemory;
    appendJsonString(alloc, &out, browserActionKindName(action.kind))?;

    switch (action.kind) {
        BrowserActionKind.Navigate => {
            out.appendSlice(alloc, ",\"url\":") catch return BrowserUseError.OutOfMemory;
            appendJsonString(alloc, &out, action.url)?;
        },
        BrowserActionKind.Click => {
            out.appendSlice(alloc, ",\"element_index\":") catch return BrowserUseError.OutOfMemory;
            appendU32(alloc, &out, action.element_index)?;
        },
        BrowserActionKind.Type => {
            out.appendSlice(alloc, ",\"element_index\":") catch return BrowserUseError.OutOfMemory;
            appendU32(alloc, &out, action.element_index)?;
            out.appendSlice(alloc, ",\"text\":") catch return BrowserUseError.OutOfMemory;
            appendJsonString(alloc, &out, action.text)?;
            out.appendSlice(alloc, ",\"submit\":") catch return BrowserUseError.OutOfMemory;
            if (action.submit) {
                out.appendSlice(alloc, "true") catch return BrowserUseError.OutOfMemory;
            } else {
                out.appendSlice(alloc, "false") catch return BrowserUseError.OutOfMemory;
            }
        },
        BrowserActionKind.Scroll => {
            out.appendSlice(alloc, ",\"delta_y\":") catch return BrowserUseError.OutOfMemory;
            appendI32(alloc, &out, action.delta_y)?;
        },
        BrowserActionKind.Wait => {
            out.appendSlice(alloc, ",\"ms\":") catch return BrowserUseError.OutOfMemory;
            appendU32(alloc, &out, action.wait_ms)?;
        },
        BrowserActionKind.Back => {},
        BrowserActionKind.Extract => {
            out.appendSlice(alloc, ",\"query\":") catch return BrowserUseError.OutOfMemory;
            appendJsonString(alloc, &out, action.query)?;
        },
        BrowserActionKind.Done => {
            out.appendSlice(alloc, ",\"answer\":") catch return BrowserUseError.OutOfMemory;
            appendJsonString(alloc, &out, action.answer)?;
        },
    }

    out.append(alloc, '}') catch return BrowserUseError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return BrowserUseError.OutOfMemory;
}

// --- Strict RFC 8259 JSON Cursor ---

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isJsonWhitespace(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn expectByte(*_, expected: u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != expected) {
            return BrowserUseError.InvalidJson;
        }
        _.pos += 1;
    }

    fn parseStringAlloc(*_, alloc: std.mem.Allocator): ([]u8)! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return BrowserUseError.InvalidFieldType;
        }
        _.pos += 1;

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                _.pos += 1;
                return out.toOwnedSlice(alloc) catch return BrowserUseError.OutOfMemory;
            }
            if (c < 0x20) {
                return BrowserUseError.InvalidJson;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) return BrowserUseError.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"') {
                    out.append(alloc, '"') catch return BrowserUseError.OutOfMemory;
                } else if (esc == '\\') {
                    out.append(alloc, '\\') catch return BrowserUseError.OutOfMemory;
                } else if (esc == '/') {
                    out.append(alloc, '/') catch return BrowserUseError.OutOfMemory;
                } else if (esc == 'b') {
                    out.append(alloc, 0x08) catch return BrowserUseError.OutOfMemory;
                } else if (esc == 'f') {
                    out.append(alloc, 0x0C) catch return BrowserUseError.OutOfMemory;
                } else if (esc == 'n') {
                    out.append(alloc, '\n') catch return BrowserUseError.OutOfMemory;
                } else if (esc == 'r') {
                    out.append(alloc, '\r') catch return BrowserUseError.OutOfMemory;
                } else if (esc == 't') {
                    out.append(alloc, '\t') catch return BrowserUseError.OutOfMemory;
                } else if (esc == 'u') {
                    if (_.pos + 4 > _.src.len) return BrowserUseError.InvalidJson;
                    const cu1 = parseHex4(_.src[_.pos .. _.pos + 4]) ?? return BrowserUseError.InvalidJson;
                    _.pos += 4;
                    if (cu1 >= 0xD800 && cu1 <= 0xDBFF) {
                        // High surrogate must be followed by \uXXXX low surrogate
                        if (_.pos + 6 > _.src.len || _.src[_.pos] != '\\' || _.src[_.pos + 1] != 'u') {
                            return BrowserUseError.InvalidJson;
                        }
                        _.pos += 2;
                        const cu2 = parseHex4(_.src[_.pos .. _.pos + 4]) ?? return BrowserUseError.InvalidJson;
                        _.pos += 4;
                        if (cu2 < 0xDC00 || cu2 > 0xDFFF) {
                            return BrowserUseError.InvalidJson;
                        }
                        const cp: u21 = 0x10000 + ((((cu1 - 0xD800) as u21) << 10) | ((cu2 - 0xDC00) as u21));
                        appendUtf8Codepoint(alloc, &out, cp)?;
                    } else if (cu1 >= 0xDC00 && cu1 <= 0xDFFF) {
                        // Unpaired low surrogate is invalid JSON
                        return BrowserUseError.InvalidJson;
                    } else {
                        appendUtf8Codepoint(alloc, &out, cu1 as u21)?;
                    }
                } else {
                    return BrowserUseError.InvalidJson;
                }
            } else {
                out.append(alloc, c) catch return BrowserUseError.OutOfMemory;
                _.pos += 1;
            }
        }
        return BrowserUseError.InvalidJson;
    }

    fn parseInt64(*_): i64! {
        _.skipWs();
        if (_.pos >= _.src.len) return BrowserUseError.InvalidJson;
        const start = _.pos;
        if (_.src[_.pos] == '-') {
            _.pos += 1;
            if (_.pos >= _.src.len) return BrowserUseError.InvalidJson;
        }
        const first = _.src[_.pos];
        if (first < '0' || first > '9') {
            return BrowserUseError.InvalidFieldType;
        }
        if (first == '0') {
            _.pos += 1;
            // RFC 8259 forbids leading zeros like 01
            if (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                return BrowserUseError.InvalidJson;
            }
        } else {
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        // Reject fractional/exponent numbers for integer fields
        if (_.pos < _.src.len && (_.src[_.pos] == '.' || _.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            return BrowserUseError.InvalidFieldType;
        }
        const slice = _.src[start.._.pos];
        return std.fmt.parseInt(i64, slice, 10) catch return BrowserUseError.InvalidFieldType;
    }

    fn parseBool(*_): bool! {
        _.skipWs();
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return true;
        }
        if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return false;
        }
        return BrowserUseError.InvalidFieldType;
    }

    fn skipString(*_): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return BrowserUseError.InvalidJson;
        _.pos += 1;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '"') {
                _.pos += 1;
                return;
            }
            if (c < 0x20) return BrowserUseError.InvalidJson;
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) return BrowserUseError.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == 'u') {
                    if (_.pos + 4 > _.src.len) return BrowserUseError.InvalidJson;
                    const _h = parseHex4(_.src[_.pos .. _.pos + 4]) ?? return BrowserUseError.InvalidJson;
                    _.pos += 4;
                } else if (esc != '"' && esc != '\\' && esc != '/' && esc != 'b' && esc != 'f' && esc != 'n' && esc != 'r' && esc != 't') {
                    return BrowserUseError.InvalidJson;
                }
            } else {
                _.pos += 1;
            }
        }
        return BrowserUseError.InvalidJson;
    }

    fn skipNumber(*_): void! {
        _.skipWs();
        if (_.pos >= _.src.len) return BrowserUseError.InvalidJson;
        if (_.src[_.pos] == '-') _.pos += 1;
        if (_.pos >= _.src.len) return BrowserUseError.InvalidJson;
        const first = _.src[_.pos];
        if (first < '0' || first > '9') return BrowserUseError.InvalidJson;
        if (first == '0') {
            _.pos += 1;
            if (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                return BrowserUseError.InvalidJson;
            }
        } else {
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        if (_.pos < _.src.len && _.src[_.pos] == '.') {
            _.pos += 1;
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return BrowserUseError.InvalidJson;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
        if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
            _.pos += 1;
            if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                _.pos += 1;
            }
            if (_.pos >= _.src.len || _.src[_.pos] < '0' || _.src[_.pos] > '9') {
                return BrowserUseError.InvalidJson;
            }
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
        }
    }

    fn skipValue(*_, depth: usize): void! {
        if (depth >= MAX_JSON_DEPTH) return BrowserUseError.InvalidJson;
        _.skipWs();
        const c = _.peek() ?? return BrowserUseError.InvalidJson;
        if (c == '"') {
            _.skipString()?;
        } else if (c == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipString()?;
                _.expectByte(':')?;
                _.skipValue(depth + 1)?;
                _.skipWs();
                const sep = _.peek() ?? return BrowserUseError.InvalidJson;
                if (sep == ',') {
                    _.pos += 1;
                } else if (sep == '}') {
                    _.pos += 1;
                    return;
                } else {
                    return BrowserUseError.InvalidJson;
                }
            }
        } else if (c == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                _.skipWs();
                const sep = _.peek() ?? return BrowserUseError.InvalidJson;
                if (sep == ',') {
                    _.pos += 1;
                } else if (sep == ']') {
                    _.pos += 1;
                    return;
                } else {
                    return BrowserUseError.InvalidJson;
                }
            }
        } else if (c == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
            } else {
                return BrowserUseError.InvalidJson;
            }
        } else if (c == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
            } else {
                return BrowserUseError.InvalidJson;
            }
        } else if (c == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
            } else {
                return BrowserUseError.InvalidJson;
            }
        } else if (c == '-' || (c >= '0' && c <= '9')) {
            _.skipNumber()?;
        } else {
            return BrowserUseError.InvalidJson;
        }
    }
}

fn parseActionKind(name: []const u8): BrowserActionKind! {
    if (std.mem.eql(u8, name, "navigate")) return BrowserActionKind.Navigate;
    if (std.mem.eql(u8, name, "click")) return BrowserActionKind.Click;
    if (std.mem.eql(u8, name, "type")) return BrowserActionKind.Type;
    if (std.mem.eql(u8, name, "scroll")) return BrowserActionKind.Scroll;
    if (std.mem.eql(u8, name, "wait")) return BrowserActionKind.Wait;
    if (std.mem.eql(u8, name, "back")) return BrowserActionKind.Back;
    if (std.mem.eql(u8, name, "extract")) return BrowserActionKind.Extract;
    if (std.mem.eql(u8, name, "done")) return BrowserActionKind.Done;
    return BrowserUseError.UnknownAction;
}

/// Parses a strict RFC 8259 JSON object into an owned `BrowserAction`.
/// The returned `BrowserAction` uses deterministic `~init()` / `deinit()` RAII.
pub fn parseBrowserActionJson(alloc: std.mem.Allocator, input: []const u8): BrowserAction! {
    let cur = JsonCursor { src: input, pos: 0 };
    cur.expectByte('{')?;
    cur.skipWs();

    let out = BrowserAction {
        alloc: alloc,
        alive: true,
    };
    errdefer out.deinit();

    let has_action = false;
    let has_url = false;
    let has_element_index = false;
    let has_text = false;
    let has_delta_y = false;
    let has_ms = false;
    let has_query = false;
    let has_answer = false;

    if (first := cur.peek()) {
        if (first == '}') {
            cur.pos += 1;
            cur.skipWs();
            if (cur.pos != cur.src.len) return BrowserUseError.InvalidJson;
            return BrowserUseError.MissingField;
        }
    } else {
        return BrowserUseError.InvalidJson;
    }

    while (true) {
        const key = cur.parseStringAlloc(alloc)?;
        defer freeOwnedStr(alloc, key);

        cur.expectByte(':')?;

        if (std.mem.eql(u8, key, "action")) {
            const val = cur.parseStringAlloc(alloc)?;
            defer freeOwnedStr(alloc, val);
            out.kind = parseActionKind(val)?;
            has_action = true;
        } else if (std.mem.eql(u8, key, "url")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedStr(alloc, out.url);
            out.url = val;
            has_url = true;
        } else if (std.mem.eql(u8, key, "element_index")) {
            const v = cur.parseInt64()?;
            if (v < 0 || v > 0xFFFFFFFF) return BrowserUseError.InvalidFieldType;
            out.element_index = v as u32;
            has_element_index = true;
        } else if (std.mem.eql(u8, key, "text")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedStr(alloc, out.text);
            out.text = val;
            has_text = true;
        } else if (std.mem.eql(u8, key, "submit")) {
            out.submit = cur.parseBool()?;
        } else if (std.mem.eql(u8, key, "delta_y")) {
            const v = cur.parseInt64()?;
            if (v < -2147483648 || v > 2147483647) return BrowserUseError.InvalidFieldType;
            out.delta_y = v as i32;
            has_delta_y = true;
        } else if (std.mem.eql(u8, key, "ms")) {
            const v = cur.parseInt64()?;
            if (v < 0 || v > 0xFFFFFFFF) return BrowserUseError.InvalidFieldType;
            out.wait_ms = v as u32;
            has_ms = true;
        } else if (std.mem.eql(u8, key, "query")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedStr(alloc, out.query);
            out.query = val;
            has_query = true;
        } else if (std.mem.eql(u8, key, "answer")) {
            const val = cur.parseStringAlloc(alloc)?;
            freeOwnedStr(alloc, out.answer);
            out.answer = val;
            has_answer = true;
        } else {
            cur.skipValue(0)?;
        }

        cur.skipWs();
        const sep = cur.peek() ?? return BrowserUseError.InvalidJson;
        if (sep == ',') {
            cur.pos += 1;
        } else if (sep == '}') {
            cur.pos += 1;
            break;
        } else {
            return BrowserUseError.InvalidJson;
        }
    }

    cur.skipWs();
    if (cur.pos != cur.src.len) {
        return BrowserUseError.InvalidJson;
    }

    if (!has_action) {
        return BrowserUseError.MissingField;
    }

    switch (out.kind) {
        BrowserActionKind.Navigate => {
            if (!has_url || out.url.len == 0) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Click => {
            if (!has_element_index) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Type => {
            if (!has_element_index || !has_text) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Scroll => {
            if (!has_delta_y) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Wait => {
            if (!has_ms) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Back => {},
        BrowserActionKind.Extract => {
            if (!has_query) return BrowserUseError.MissingField;
        },
        BrowserActionKind.Done => {
            if (!has_answer) return BrowserUseError.MissingField;
        },
    }

    return out;
}

// ============================================================================
// 4. Anti-Loop State Fingerprint & Step Guard (`BrowserLoopTracker`)
// ============================================================================

/// Computes a deterministic 64-bit FNV-1a page-state fingerprint from
/// `(url, title, visible elements, scroll_y)`. Invisible elements are ignored.
pub fn fingerprintObservation(obs: *const PageObservation): u64 {
    let h = FNV1A_OFFSET_BASIS;
    h = fnv1aBytes(h, obs.url);
    h = fnv1aByte(h, 0x1F);
    h = fnv1aBytes(h, obs.title);
    h = fnv1aByte(h, 0x1F);
    h = fnv1aI32(h, obs.scroll_y);
    h = fnv1aByte(h, 0x1E);

    let fallback_idx: u32 = 1;
    let i: usize = 0;
    while (i < obs.elements.len) {
        const el = obs.elements[i];
        i += 1;
        if (!el.visible) {
            continue;
        }
        const effective_idx = if (el.index > 0) el.index else fallback_idx;
        fallback_idx += 1;

        h = fnv1aU32(h, effective_idx);
        h = fnv1aByte(h, 0x1D);
        h = fnv1aBytes(h, domRoleName(el.role));
        h = fnv1aByte(h, 0x1D);
        h = fnv1aBytes(h, el.tag);
        h = fnv1aByte(h, 0x1D);
        h = fnv1aBytes(h, el.text);
        h = fnv1aByte(h, 0x1D);
        h = fnv1aBytes(h, el.aria_label);
        h = fnv1aByte(h, 0x1D);
        h = fnv1aBytes(h, el.href);
        h = fnv1aByte(h, 0x1D);
        h = fnv1aBytes(h, el.placeholder);
        h = fnv1aByte(h, if (el.enabled) 1 as u8 else 0 as u8);
        h = fnv1aByte(h, 0x1E);
    }

    return h;
}

/// Computes a deterministic 64-bit FNV-1a fingerprint of a `BrowserAction`.
pub fn fingerprintAction(action: *const BrowserAction): u64 {
    let h = FNV1A_OFFSET_BASIS;
    h = fnv1aBytes(h, browserActionKindName(action.kind));
    h = fnv1aByte(h, 0x1F);
    switch (action.kind) {
        BrowserActionKind.Navigate => {
            h = fnv1aBytes(h, action.url);
        },
        BrowserActionKind.Click => {
            h = fnv1aU32(h, action.element_index);
        },
        BrowserActionKind.Type => {
            h = fnv1aU32(h, action.element_index);
            h = fnv1aByte(h, 0x1F);
            h = fnv1aBytes(h, action.text);
            h = fnv1aByte(h, if (action.submit) 1 as u8 else 0 as u8);
        },
        BrowserActionKind.Scroll => {
            h = fnv1aI32(h, action.delta_y);
        },
        BrowserActionKind.Wait => {
            h = fnv1aU32(h, action.wait_ms);
        },
        BrowserActionKind.Back => {},
        BrowserActionKind.Extract => {
            h = fnv1aBytes(h, action.query);
        },
        BrowserActionKind.Done => {
            h = fnv1aBytes(h, action.answer);
        },
    }
    return h;
}

/// Formats a compact deterministic key combining `fingerprintObservation(obs)` and
/// `actionToJson(action)` for bridging directly into `cap:harness` `recordToolCall`.
pub fn formatHarnessActionKey(
    alloc: std.mem.Allocator,
    obs: *const PageObservation,
    action: *const BrowserAction,
): ([]u8)! {
    const state_fp = fingerprintObservation(obs);
    const json = actionToJson(alloc, action)?;
    defer alloc.free(json);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "fp=") catch return BrowserUseError.OutOfMemory;
    appendHexU64(alloc, &out, state_fp)?;
    out.append(alloc, '|') catch return BrowserUseError.OutOfMemory;
    out.appendSlice(alloc, json) catch return BrowserUseError.OutOfMemory;

    return out.toOwnedSlice(alloc) catch return BrowserUseError.OutOfMemory;
}

pub enum LoopCheckResult {
    Ok,
    StuckOnSameState,
    Oscillating,
}

pub struct BrowserTransition {
    state_fp: u64 = 0,
    action_fp: u64 = 0,

    pub fn eql(other: BrowserTransition): bool {
        return _.state_fp == other.state_fp && _.action_fp == other.action_fp;
    }
}

/// Fixed ring-buffer browser loop tracker detecting stuck pages (identical
/// `(state_fp, action_fp)` repeated `>= max_stuck_steps`) and A-B-A-B oscillation.
/// Zero heap allocations with deterministic `~init()` / `deinit()` RAII.
pub struct BrowserLoopTracker {
    ring: [64]BrowserTransition = [BrowserTransition {}; 64],
    write_pos: usize = 0,
    count: usize = 0,
    total_steps: u64 = 0,
    max_stuck_steps: u32 = 2,
    max_oscillation_cycles: u32 = 2,
    alive: bool = true,

    pub static fn init(max_stuck_steps: u32): BrowserLoopTracker {
        const clamped = if (max_stuck_steps < 2) 2 as u32 else max_stuck_steps;
        return BrowserLoopTracker {
            ring: [BrowserTransition {}; 64],
            write_pos: 0,
            count: 0,
            total_steps: 0,
            max_stuck_steps: clamped,
            max_oscillation_cycles: 2,
            alive: true,
        };
    }

    pub static fn initWithOscillation(max_stuck_steps: u32, max_oscillation_cycles: u32): BrowserLoopTracker {
        const clamped_stuck = if (max_stuck_steps < 2) 2 as u32 else max_stuck_steps;
        const clamped_osc = if (max_oscillation_cycles < 2) 2 as u32 else max_oscillation_cycles;
        return BrowserLoopTracker {
            ring: [BrowserTransition {}; 64],
            write_pos: 0,
            count: 0,
            total_steps: 0,
            max_stuck_steps: clamped_stuck,
            max_oscillation_cycles: clamped_osc,
            alive: true,
        };
    }

    ~init() {
        if (_.alive) {
            _.write_pos = 0;
            _.count = 0;
            _.total_steps = 0;
            _.alive = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn reset(*_) {
        _.write_pos = 0;
        _.count = 0;
        _.total_steps = 0;
    }

    pub fn stepCount(): u64 {
        return _.total_steps;
    }

    pub fn historyLen(): usize {
        return _.count;
    }

    fn recentAt(back: usize): BrowserTransition {
        const idx = (_.write_pos + TRACKER_RING_CAPACITY - 1 - back) % TRACKER_RING_CAPACITY;
        return _.ring[idx];
    }

    pub fn recordTransition(*_, state_fp: u64, action_fp: u64): LoopCheckResult {
        const entry = BrowserTransition {
            state_fp: state_fp,
            action_fp: action_fp,
        };

        _.ring[_.write_pos] = entry;
        _.write_pos = (_.write_pos + 1) % TRACKER_RING_CAPACITY;
        if (_.count < TRACKER_RING_CAPACITY) {
            _.count += 1;
        }
        _.total_steps += 1;

        // 1. Check consecutive identical (state_fp, action_fp) repeats -> StuckOnSameState
        let consecutive: u32 = 1;
        let back: usize = 1;
        while (back < _.count && consecutive < _.max_stuck_steps) {
            if (_.recentAt(back).eql(entry)) {
                consecutive += 1;
                back += 1;
            } else {
                break;
            }
        }
        if (consecutive >= _.max_stuck_steps) {
            return LoopCheckResult.StuckOnSameState;
        }

        // 2. Check A-B-A-B oscillation cycles -> Oscillating
        const needed: usize = (_.max_oscillation_cycles as usize) * 2;
        if (_.count >= needed && needed >= 4) {
            const b = _.recentAt(0);
            const a = _.recentAt(1);
            if (!a.eql(b)) {
                let is_osc = true;
                let k: usize = 2;
                while (k < needed) {
                    const expected = if ((k % 2) == 0) b else a;
                    if (!_.recentAt(k).eql(expected)) {
                        is_osc = false;
                        break;
                    }
                    k += 1;
                }
                if (is_osc) {
                    return LoopCheckResult.Oscillating;
                }
            }
        }

        return LoopCheckResult.Ok;
    }

    pub fn recordStep(*_, obs: *const PageObservation, action: *const BrowserAction): LoopCheckResult {
        return _.recordTransition(fingerprintObservation(obs), fingerprintAction(action));
    }
}
