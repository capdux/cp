// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/ariaSnapshot.ts & _ref/puppeteer/packages/puppeteer-core/src/cdp/Accessibility.ts | Synced: 2026-12-02
// ============================================================================
// lib/cdp/aria.cp — AI Agent Accessibility Tree & AriaSnapshot YAML Engine
// Zero-copy CDP AXNode parsing and Playwright-compatible YAML snapshot rendering.
// ============================================================================

const std = @import("std");
import { CdpError } from "./protocol";
import { AccessibilityDomain, AXNodeSummary } from "./domains";

pub struct AriaRoleNode {
    pub role: []const u8 = "",
    pub name: []const u8 = "",
    pub value: []const u8 = "",
    pub url: []const u8 = "",
    pub placeholder: []const u8 = "",
    pub level: i32 = 0,
    pub checked: bool = false,
    pub checked_mixed: bool = false,
    pub disabled: bool = false,
    pub pressed: bool = false,
    pub pressed_mixed: bool = false,
    pub selected: bool = false,
    pub expanded: bool = false,
    pub has_expanded: bool = false,
    pub heading_level: i32 = 0,
    pub backend_dom_node_id: i64 = 0,
    pub has_box: bool = false,
    pub box_x: i32 = 0,
    pub box_y: i32 = 0,
    pub box_w: i32 = 0,
    pub box_h: i32 = 0,
}

fn hexDigitVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Normalize ARIA text: decode JSON escapes (\u00ad/\u200b/\u00a0/\"/\\/\n/\t),
/// strip invisible chars (U+00AD soft hyphen, U+200B..U+200D ZW*, U+FEFF BOM),
/// convert NBSP (U+00A0) to space, collapse whitespace runs, and trim.
pub fn normalizeAriaText(alloc: std.mem.Allocator, raw: []const u8): ([]u8)!CdpError {
    if (raw.len == 0) return alloc.dupe(u8, "") catch return CdpError.OutOfMemory;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let prev_space = true; // trims leading whitespace
    let i: usize = 0;
    while (i < raw.len) {
        const b = raw[i];
        // JSON escape sequences
        if (b == '\\' && i + 1 < raw.len) {
            const nxt = raw[i + 1];
            if (nxt == 'n' || nxt == 'r' || nxt == 't') {
                if (!prev_space) {
                    out.append(alloc, ' ') catch return CdpError.OutOfMemory;
                    prev_space = true;
                }
                i += 2;
                continue;
            }
            if (nxt == '"' || nxt == '\\' || nxt == '/') {
                out.append(alloc, nxt) catch return CdpError.OutOfMemory;
                prev_space = false;
                i += 2;
                continue;
            }
            if (nxt == 'u' && i + 5 < raw.len) {
                if (d0 := hexDigitVal(raw[i + 2])) {
                    if (d1 := hexDigitVal(raw[i + 3])) {
                        if (d2 := hexDigitVal(raw[i + 4])) {
                            if (d3 := hexDigitVal(raw[i + 5])) {
                                const cp: u21 = ((d0 as u21) << 12) | ((d1 as u21) << 8) | ((d2 as u21) << 4) | (d3 as u21);
                                i += 6;
                                // Invisible chars: soft hyphen, ZWSP/ZWNJ/ZWJ, BOM
                                if (cp == 0x00AD || cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0xFEFF) {
                                    continue;
                                }
                                // NBSP or ASCII whitespace
                                if (cp == 0x00A0 || cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r') {
                                    if (!prev_space) {
                                        out.append(alloc, ' ') catch return CdpError.OutOfMemory;
                                        prev_space = true;
                                    }
                                    continue;
                                }
                                let ubuf: [4]u8 = undefined;
                                const ulen = std.unicode.utf8Encode(cp, &ubuf) catch 0;
                                if (ulen > 0) {
                                    out.appendSlice(alloc, ubuf[0..ulen]) catch return CdpError.OutOfMemory;
                                    prev_space = false;
                                }
                                continue;
                            }
                        }
                    }
                }
            }
        }
        // Raw UTF-8 2-byte sequences: U+00A0 (C2 A0) NBSP, U+00AD (C2 AD) soft hyphen
        if (b == 0xC2 && i + 1 < raw.len) {
            if (raw[i + 1] == 0xAD) {
                i += 2;
                continue;
            }
            if (raw[i + 1] == 0xA0) {
                if (!prev_space) {
                    out.append(alloc, ' ') catch return CdpError.OutOfMemory;
                    prev_space = true;
                }
                i += 2;
                continue;
            }
        }
        // Raw UTF-8 3-byte invisible sequences: U+200B..U+200D (E2 80 8B..8D), U+FEFF (EF BB BF)
        if (b == 0xE2 && i + 2 < raw.len && raw[i + 1] == 0x80 && (raw[i + 2] == 0x8B || raw[i + 2] == 0x8C || raw[i + 2] == 0x8D)) {
            i += 3;
            continue;
        }
        if (b == 0xEF && i + 2 < raw.len && raw[i + 1] == 0xBB && raw[i + 2] == 0xBF) {
            i += 3;
            continue;
        }
        // ASCII whitespace
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r') {
            if (!prev_space) {
                out.append(alloc, ' ') catch return CdpError.OutOfMemory;
                prev_space = true;
            }
            i += 1;
            continue;
        }
        out.append(alloc, b) catch return CdpError.OutOfMemory;
        prev_space = false;
        i += 1;
    }

    // Trim trailing space
    while (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
        * = out.pop();
    }
    return out.toOwnedSlice(alloc) catch return CdpError.OutOfMemory;
}

fn isYamlNumber(s: []const u8): bool {
    if (s.len == 0) return false;
    if (std.ascii.eqlIgnoreCase(s, ".inf") || std.ascii.eqlIgnoreCase(s, "+.inf") || std.ascii.eqlIgnoreCase(s, "-.inf") || std.ascii.eqlIgnoreCase(s, ".nan")) {
        return true;
    }
    let i: usize = 0;
    if (s[i] == '+' || s[i] == '-') i += 1;
    if (i >= s.len) return false;
    if (i + 2 <= s.len && s[i] == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X' || s[i + 1] == 'o' || s[i + 1] == 'O')) {
        return i + 2 < s.len;
    }
    let saw_digit = false;
    let saw_dot = false;
    let saw_exp = false;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c >= '0' && c <= '9') {
            saw_digit = true;
        } else if (c == '.' && !saw_dot && !saw_exp) {
            saw_dot = true;
        } else if ((c == 'e' || c == 'E') && saw_digit && !saw_exp) {
            saw_exp = true;
            saw_digit = false;
            if (i + 1 < s.len && (s[i + 1] == '+' || s[i + 1] == '-')) i += 1;
        } else {
            return false;
        }
    }
    return saw_digit;
}

pub fn yamlNeedsQuotes(s: []const u8): bool {
    if (s.len == 0) return true;
    const first = s[0];
    const last = s[s.len - 1];
    if (first == ' ' || last == ' ' || last == ':') return true;
    if (first == '-' || first == '?' || first == ':' || first == ',' ||
        first == '[' || first == ']' || first == '{' || first == '}' ||
        first == '#' || first == '&' || first == '*' || first == '!' ||
        first == '|' || first == '>' || first == '\'' || first == '"' ||
        first == '%' || first == '@' || first == '`')
    {
        return true;
    }
    // YAML boolean/null literals (case-insensitive)
    if (std.ascii.eqlIgnoreCase(s, "true") || std.ascii.eqlIgnoreCase(s, "false") ||
        std.ascii.eqlIgnoreCase(s, "null") || std.mem.eql(u8, s, "~") ||
        std.ascii.eqlIgnoreCase(s, "y") || std.ascii.eqlIgnoreCase(s, "n") ||
        std.ascii.eqlIgnoreCase(s, "yes") || std.ascii.eqlIgnoreCase(s, "no") ||
        std.ascii.eqlIgnoreCase(s, "on") || std.ascii.eqlIgnoreCase(s, "off"))
    {
        return true;
    }
    if (isYamlNumber(s)) return true;

    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\n' || c == '\r' || c == '\t' || c == '\\' || c == '"') return true;
        if (c == '{' || c == '}' || c == '[' || c == ']') return true;
        if (c == ':' && i + 1 < s.len && (s[i + 1] == ' ' || s[i + 1] == '\t')) return true;
        if (c == '#' && i > 0 && (s[i - 1] == ' ' || s[i - 1] == '\t')) return true;
    }
    return false;
}

pub fn appendYamlEscapedQuoted(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void!CdpError {
    out.append(alloc, '"') catch return CdpError.OutOfMemory;
    for (c of s) {
        if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return CdpError.OutOfMemory;
        } else if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return CdpError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return CdpError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return CdpError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return CdpError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return CdpError.OutOfMemory;
        }
    }
    out.append(alloc, '"') catch return CdpError.OutOfMemory;
}

pub fn appendYamlValue(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void!CdpError {
    if (yamlNeedsQuotes(s)) {
        appendYamlEscapedQuoted(alloc, out, s)?;
    } else {
        out.appendSlice(alloc, s) catch return CdpError.OutOfMemory;
    }
}

pub struct AriaSnapshot {
    allocator: std.mem.Allocator = undefined,
    pub nodes: std.ArrayList(AriaRoleNode) = .empty,
    owned_strings: std.ArrayList([]u8) = .empty,

    pub static fn init(alloc: std.mem.Allocator): AriaSnapshot {
        return AriaSnapshot{
            allocator: alloc,
            nodes: .empty,
            owned_strings: .empty,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.nodes = .empty;
        for (s of _.owned_strings.items) {
            _.allocator.free(s);
        }
        _.owned_strings.deinit(_.allocator);
        _.owned_strings = .empty;
    }

    ~init() {
        _.deinit();
    }

    fn intern(*_, s: []const u8): ([]const u8)!CdpError {
        if (s.len == 0) return "";
        const duped = _.allocator.dupe(u8, s) catch return CdpError.OutOfMemory;
        _.owned_strings.append(_.allocator, duped) catch {
            _.allocator.free(duped);
            return CdpError.OutOfMemory;
        };
        return duped;
    }

    /// Parse a single CDP AXNode JSON object via AccessibilityDomain and append if non-ignored.
    pub fn addFromCdpAxNodeJson(*_, node_json: []const u8): void!CdpError {
        const summary: AXNodeSummary = AccessibilityDomain.parseAXNodeSummary(node_json);
        if (summary.ignored) return;
        if (summary.role.len == 0) return;

        const r = _.intern(summary.role)?;
        const n = _.intern(summary.name)?;
        const v = _.intern(summary.value)?;

        _.nodes.append(_.allocator, AriaRoleNode{
            role: r,
            name: n,
            value: v,
            level: 0,
            checked: false,
            disabled: false,
            backend_dom_node_id: summary.backend_dom_node_id,
        }) catch return CdpError.OutOfMemory;
    }

    pub fn addNode(*_, node: AriaRoleNode): void!CdpError {
        const r = _.intern(node.role)?;
        const n = _.intern(node.name)?;
        const v = _.intern(node.value)?;
        const u = _.intern(node.url)?;
        const ph = _.intern(node.placeholder)?;
        _.nodes.append(_.allocator, AriaRoleNode{
            role: r,
            name: n,
            value: v,
            url: u,
            placeholder: ph,
            level: node.level,
            checked: node.checked,
            checked_mixed: node.checked_mixed,
            disabled: node.disabled,
            pressed: node.pressed,
            pressed_mixed: node.pressed_mixed,
            selected: node.selected,
            expanded: node.expanded,
            has_expanded: node.has_expanded,
            heading_level: node.heading_level,
            backend_dom_node_id: node.backend_dom_node_id,
            has_box: node.has_box,
            box_x: node.box_x,
            box_y: node.box_y,
            box_w: node.box_w,
            box_h: node.box_h,
        }) catch return CdpError.OutOfMemory;
    }

    pub fn count(): usize {
        return _.nodes.items.len;
    }

    pub fn findByRoleAndName(role: []const u8, name: []const u8): AriaRoleNode? {
        for (node of _.nodes.items) {
            if (!std.mem.eql(u8, node.role, role)) continue;
            if (name.len == 0 || std.mem.eql(u8, node.name, name)) {
                return node;
            }
        }
        return null;
    }

    /// Render Playwright-compatible YAML aria snapshot string, e.g.:
    /// - heading "Welcome" [level=1]
    /// - link "Docs":
    ///   - /url: about:blank
    pub fn toYamlString(alloc: std.mem.Allocator): ([]u8)!CdpError {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);

        let idx: usize = 0;
        while (idx < _.nodes.items.len) : (idx += 1) {
            const node = _.nodes.items[idx];
            let indent: i32 = 0;
            while (indent < node.level) : (indent += 1) {
                buf.appendSlice(alloc, "  ") catch return CdpError.OutOfMemory;
            }
            buf.appendSlice(alloc, "- ") catch return CdpError.OutOfMemory;
            buf.appendSlice(alloc, node.role) catch return CdpError.OutOfMemory;
            if (node.name.len > 0) {
                buf.append(alloc, ' ') catch return CdpError.OutOfMemory;
                appendYamlEscapedQuoted(alloc, &buf, node.name)?;
            }
            if (node.checked_mixed) {
                buf.appendSlice(alloc, " [checked=mixed]") catch return CdpError.OutOfMemory;
            } else if (node.checked) {
                buf.appendSlice(alloc, " [checked]") catch return CdpError.OutOfMemory;
            }
            if (node.disabled) {
                buf.appendSlice(alloc, " [disabled]") catch return CdpError.OutOfMemory;
            }
            if (node.expanded) {
                buf.appendSlice(alloc, " [expanded]") catch return CdpError.OutOfMemory;
            }
            if (node.heading_level > 0 && (std.mem.eql(u8, node.role, "heading") || std.mem.eql(u8, node.role, "treeitem"))) {
                let lbuf: [32]u8 = undefined;
                const lstr = std.fmt.bufPrint(&lbuf, " [level={d}]", .{node.heading_level}) catch "";
                buf.appendSlice(alloc, lstr) catch return CdpError.OutOfMemory;
            }
            if (node.pressed_mixed) {
                buf.appendSlice(alloc, " [pressed=mixed]") catch return CdpError.OutOfMemory;
            } else if (node.pressed) {
                buf.appendSlice(alloc, " [pressed]") catch return CdpError.OutOfMemory;
            }
            if (node.selected) {
                buf.appendSlice(alloc, " [selected]") catch return CdpError.OutOfMemory;
            }
            const has_url_prop = node.url.len > 0 && std.mem.eql(u8, node.role, "link");
            const has_ph_prop = node.placeholder.len > 0 && !std.mem.eql(u8, node.placeholder, node.name);
            const has_children = has_url_prop || has_ph_prop || ((idx + 1 < _.nodes.items.len)
                && (_.nodes.items[idx + 1].level > node.level)
                && !std.mem.eql(u8, _.nodes.items[idx + 1].role, "StaticText")
                && !std.mem.eql(u8, _.nodes.items[idx + 1].role, "InlineTextBox"));
            if (node.value.len > 0 && !has_url_prop && !has_ph_prop) {
                buf.appendSlice(alloc, ": ") catch return CdpError.OutOfMemory;
                appendYamlValue(alloc, &buf, node.value)?;
            } else if (has_children) {
                buf.append(alloc, ':') catch return CdpError.OutOfMemory;
            }
            buf.append(alloc, '\n') catch return CdpError.OutOfMemory;

            if (has_url_prop) {
                let pi: i32 = 0;
                while (pi < node.level + 1) : (pi += 1) {
                    buf.appendSlice(alloc, "  ") catch return CdpError.OutOfMemory;
                }
                buf.appendSlice(alloc, "- /url: ") catch return CdpError.OutOfMemory;
                appendYamlValue(alloc, &buf, node.url)?;
                buf.append(alloc, '\n') catch return CdpError.OutOfMemory;
            }
            if (has_ph_prop) {
                let pi: i32 = 0;
                while (pi < node.level + 1) : (pi += 1) {
                    buf.appendSlice(alloc, "  ") catch return CdpError.OutOfMemory;
                }
                buf.appendSlice(alloc, "- /placeholder: ") catch return CdpError.OutOfMemory;
                appendYamlValue(alloc, &buf, node.placeholder)?;
                buf.append(alloc, '\n') catch return CdpError.OutOfMemory;
            }
        }

        return buf.toOwnedSlice(alloc) catch return CdpError.OutOfMemory;
    }
}
