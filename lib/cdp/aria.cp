// Source: Absorbed from _ref/playwright/packages/playwright-core/src/server/ariaSnapshot.ts & _ref/puppeteer/packages/puppeteer-core/src/cdp/Accessibility.ts | Synced: 2026-11-28
// ============================================================================
// lib/cdp/aria.cp — AI Agent Accessibility Tree & AriaSnapshot YAML Engine
// Zero-copy CDP AXNode parsing and compact YAML snapshot rendering for LLMs.
// ============================================================================

const std = @import("std");
import { CdpError } from "./protocol";
import { AccessibilityDomain, AXNodeSummary } from "./domains";

pub struct AriaRoleNode {
    pub role: []const u8 = "",
    pub name: []const u8 = "",
    pub value: []const u8 = "",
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
        _.nodes.append(_.allocator, AriaRoleNode{
            role: r,
            name: n,
            value: v,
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

    /// Render Playwright-compatible YAML-like aria snapshot string, e.g.:
    /// - heading "Welcome" [level=1]
    /// - button "Submit" [pressed]
    pub fn toYamlString(alloc: std.mem.Allocator): ([]u8)!CdpError {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);

        let idx: usize = 0;
        while (idx < _.nodes.items.len) : (idx += 1) {
            const node = _.nodes.items[idx];
            let indent: i32 = 0;
            while (indent < node.level) {
                buf.appendSlice(alloc, "  ") catch return CdpError.OutOfMemory;
                indent += 1;
            }
            buf.appendSlice(alloc, "- ") catch return CdpError.OutOfMemory;
            buf.appendSlice(alloc, node.role) catch return CdpError.OutOfMemory;
            if (node.name.len > 0) {
                buf.appendSlice(alloc, " \"") catch return CdpError.OutOfMemory;
                buf.appendSlice(alloc, node.name) catch return CdpError.OutOfMemory;
                buf.append(alloc, '"') catch return CdpError.OutOfMemory;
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
            if (node.heading_level > 0) {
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
            const has_children = (idx + 1 < _.nodes.items.len)
                && (_.nodes.items[idx + 1].level > node.level)
                && !std.mem.eql(u8, _.nodes.items[idx + 1].role, "StaticText")
                && !std.mem.eql(u8, _.nodes.items[idx + 1].role, "InlineTextBox");
            if (node.value.len > 0) {
                buf.appendSlice(alloc, ": ") catch return CdpError.OutOfMemory;
                buf.appendSlice(alloc, node.value) catch return CdpError.OutOfMemory;
            } else if (has_children) {
                buf.append(alloc, ':') catch return CdpError.OutOfMemory;
            }
            buf.append(alloc, '\n') catch return CdpError.OutOfMemory;
        }

        return buf.toOwnedSlice(alloc) catch return CdpError.OutOfMemory;
    }
}
