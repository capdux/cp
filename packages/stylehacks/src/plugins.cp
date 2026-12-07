// All 12 stylehacks browser hack detector plugins, ported from stylehacks (MIT).
const std = @import("std");
import { trim, isAlnum, eqIgnoreCase } from "cap:ascii";
import { scanSelectorHacks } from "./scanner.cp";

// Dictionary: target browsers
pub const FF_2: []const u8 = "firefox 2";
pub const IE_5_5: []const u8 = "ie 5.5";
pub const IE_6: []const u8 = "ie 6";
pub const IE_7: []const u8 = "ie 7";
pub const IE_8: []const u8 = "ie 8";
pub const OP_9: []const u8 = "opera 9";

// Dictionary: hack identifiers
pub const MEDIA_QUERY: []const u8 = "media query";
pub const PROPERTY: []const u8 = "property";
pub const SELECTOR: []const u8 = "selector";
pub const VALUE: []const u8 = "value";
pub const IMPORTANT_ID: []const u8 = "!important";

pub enum CssNodeKind {
    rule,
    decl,
    atrule,
}

pub struct CssNode {
    kind: CssNodeKind,
    // For rule: selector (+ optional raw_selector for comments)
    selector: []const u8,
    raw_selector: ([]const u8)?,
    // For decl: prop, value, raw_before
    prop: []const u8,
    value: []const u8,
    raw_before: ([]const u8)?,
    // For atrule: name, params
    name: []const u8,
    params: []const u8,
}

pub enum HackPluginId {
    body_empty,
    html_combinator_comment_body,
    html_first_child,
    important,
    leading_star,
    leading_underscore,
    media_slash0,
    media_slash0_slash9,
    media_slash9,
    slash9,
    star_html,
    trailing_slash_comma,
}

pub struct HackFinding {
    plugin: HackPluginId,
    identifier: []const u8,
    hack: []const u8,
    node_index: usize,
    owned_hack: bool,
}

pub fn isMixin(selector: []const u8): bool {
    if (selector.len == 0) return true;
    return selector[selector.len - 1] == ':';
}

const T_FF2: [1][]const u8 = [FF_2];
const T_IE55_6: [2][]const u8 = [IE_5_5, IE_6];
const T_IE55_6_7: [3][]const u8 = [IE_5_5, IE_6, IE_7];
const T_IE55_6_7_8: [4][]const u8 = [IE_5_5, IE_6, IE_7, IE_8];
const T_IE6: [1][]const u8 = [IE_6];
const T_IE6_7_8: [3][]const u8 = [IE_6, IE_7, IE_8];
const T_IE8: [1][]const u8 = [IE_8];
const T_OP9: [1][]const u8 = [OP_9];

pub fn pluginTargets(id: HackPluginId): []const []const u8 {
    return switch (id) {
        .body_empty => &T_FF2,
        .html_combinator_comment_body => &T_IE55_6_7,
        .html_first_child => &T_OP9,
        .important => &T_IE55_6_7,
        .leading_star => &T_IE55_6_7,
        .leading_underscore => &T_IE6,
        .media_slash0 => &T_IE8,
        .media_slash0_slash9 => &T_IE55_6_7_8,
        .media_slash9 => &T_IE55_6_7,
        .slash9 => &T_IE6_7_8,
        .star_html => &T_IE55_6,
        .trailing_slash_comma => &T_IE55_6_7,
    };
}

pub fn pluginAcceptsNode(id: HackPluginId, kind: CssNodeKind): bool {
    return switch (id) {
        .body_empty, .html_combinator_comment_body, .html_first_child, .star_html, .trailing_slash_comma => kind == .rule,
        .important, .leading_underscore, .slash9 => kind == .decl,
        .leading_star => kind == .decl || kind == .atrule,
        .media_slash0, .media_slash0_slash9, .media_slash9 => kind == .atrule,
    };
}

fn isWordChar(c: u8): bool {
    return isAlnum(c) || c == '_';
}

fn hasVendorPrefix(prop: []const u8): bool {
    if (prop.len < 3 || prop[0] != '-') return false;
    let i: usize = 1;
    let word_len: usize = 0;
    while (i < prop.len && isWordChar(prop[i])) : (i += 1) {
        word_len += 1;
    }
    return word_len > 0 && i < prop.len && prop[i] == '-';
}

const LEADING_STAR_CHARS: []const u8 = "!$&*)=%+,./`]#~?:|";

fn isLeadingStarChar(c: u8): bool {
    return std.mem.indexOfScalar(u8, LEADING_STAR_CHARS, c) != null;
}

pub fn detectBodyEmpty(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .rule || isMixin(node.selector)) return;
    let scan = try scanSelectorHacks(allocator, node.selector);
    defer scan.deinit();
    for (h of scan.body_empty.items) {
        try out.append(allocator, HackFinding{ plugin: .body_empty, identifier: SELECTOR, hack: h, node_index: node_index, owned_hack: false });
    }
}

pub fn detectHtmlCombinatorCommentBody(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .rule || isMixin(node.selector)) return;
    const raw = node.raw_selector orelse return;
    let scan = try scanSelectorHacks(allocator, raw);
    defer scan.deinit();
    for (h of scan.html_comment_body.items) {
        try out.append(allocator, HackFinding{ plugin: .html_combinator_comment_body, identifier: SELECTOR, hack: h, node_index: node_index, owned_hack: false });
    }
}

pub fn detectHtmlFirstChild(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .rule || isMixin(node.selector)) return;
    let scan = try scanSelectorHacks(allocator, node.selector);
    defer scan.deinit();
    for (h of scan.html_first_child.items) {
        try out.append(allocator, HackFinding{ plugin: .html_first_child, identifier: SELECTOR, hack: h, node_index: node_index, owned_hack: false });
    }
}

pub fn detectImportant(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .decl) return;
    const v = node.value;
    if (v.len < 3) return;
    // Match /!\w/ at index > 0
    for (i of 1..(v.len - 1)) {
        if (v[i] == '!' && isWordChar(v[i + 1])) {
            try out.append(allocator, HackFinding{ plugin: .important, identifier: IMPORTANT_ID, hack: v[i..v.len], node_index: node_index, owned_hack: false });
            return;
        }
    }
}

pub fn detectLeadingStar(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind == .decl) {
        if (node.prop.len > 0 && isLeadingStarChar(node.prop[0])) {
            try out.append(allocator, HackFinding{ plugin: .leading_star, identifier: PROPERTY, hack: node.prop, node_index: node_index, owned_hack: false });
        }
        if (before := node.raw_before) {
            for (c of before) {
                if (isLeadingStarChar(c)) {
                    const combined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ trim(before), node.prop });
                    try out.append(allocator, HackFinding{ plugin: .leading_star, identifier: PROPERTY, hack: combined, node_index: node_index, owned_hack: true });
                    break;
                }
            }
        }
    } else if (node.kind == .atrule) {
        if (node.name.len > 0 && node.name[node.name.len - 1] == ':') {
            const combined = try std.fmt.allocPrint(allocator, "@{s}", .{ node.name[0..(node.name.len - 1)] });
            try out.append(allocator, HackFinding{ plugin: .leading_star, identifier: PROPERTY, hack: combined, node_index: node_index, owned_hack: true });
        }
    }
}

pub fn detectLeadingUnderscore(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .decl) return;
    if (before := node.raw_before) {
        if (std.mem.indexOfScalar(u8, before, '_') != null) {
            const combined = try std.fmt.allocPrint(allocator, "{s}{s}", .{ trim(before), node.prop });
            try out.append(allocator, HackFinding{ plugin: .leading_underscore, identifier: PROPERTY, hack: combined, node_index: node_index, owned_hack: true });
        }
    }
    if (node.prop.len >= 2 && node.prop[0] == '_' ) {
        try out.append(allocator, HackFinding{ plugin: .leading_underscore, identifier: PROPERTY, hack: node.prop, node_index: node_index, owned_hack: false });
    } else if (node.prop.len >= 2 && node.prop[0] == '-' && node.prop[1] != '-' && !hasVendorPrefix(node.prop)) {
        try out.append(allocator, HackFinding{ plugin: .leading_underscore, identifier: PROPERTY, hack: node.prop, node_index: node_index, owned_hack: false });
    }
}

pub fn detectMediaSlash0(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .atrule) return;
    const p = trim(node.params);
    if (eqIgnoreCase(p, "\\0screen")) {
        try out.append(allocator, HackFinding{ plugin: .media_slash0, identifier: MEDIA_QUERY, hack: p, node_index: node_index, owned_hack: false });
    }
}

pub fn detectMediaSlash0Slash9(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .atrule) return;
    const p = trim(node.params);
    if (eqIgnoreCase(p, "\\0screen\\,screen\\9")) {
        try out.append(allocator, HackFinding{ plugin: .media_slash0_slash9, identifier: MEDIA_QUERY, hack: p, node_index: node_index, owned_hack: false });
    }
}

pub fn detectMediaSlash9(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .atrule) return;
    const p = trim(node.params);
    if (eqIgnoreCase(p, "screen\\9")) {
        try out.append(allocator, HackFinding{ plugin: .media_slash9, identifier: MEDIA_QUERY, hack: p, node_index: node_index, owned_hack: false });
    }
}

pub fn detectSlash9(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .decl) return;
    const v = node.value;
    if (v.len > 2 && std.mem.eql(u8, v[(v.len - 2)..v.len], "\\9")) {
        try out.append(allocator, HackFinding{ plugin: .slash9, identifier: VALUE, hack: v, node_index: node_index, owned_hack: false });
    }
}

pub fn detectStarHtml(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .rule || isMixin(node.selector)) return;
    let scan = try scanSelectorHacks(allocator, node.selector);
    defer scan.deinit();
    for (h of scan.star_html.items) {
        try out.append(allocator, HackFinding{ plugin: .star_html, identifier: SELECTOR, hack: h, node_index: node_index, owned_hack: false });
    }
}

pub fn detectTrailingSlashComma(allocator: std.mem.Allocator, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    if (node.kind != .rule || isMixin(node.selector)) return;
    const t = trim(node.selector);
    if (t.len == 0) return;
    const last = t[t.len - 1];
    if (last == ',' || last == '\\') {
        try out.append(allocator, HackFinding{ plugin: .trailing_slash_comma, identifier: SELECTOR, hack: node.selector, node_index: node_index, owned_hack: false });
    }
}

pub fn runPlugin(allocator: std.mem.Allocator, id: HackPluginId, node: CssNode, node_index: usize, out: *std.ArrayList(HackFinding)): !void {
    switch (id) {
        .body_empty => try detectBodyEmpty(allocator, node, node_index, out),
        .html_combinator_comment_body => try detectHtmlCombinatorCommentBody(allocator, node, node_index, out),
        .html_first_child => try detectHtmlFirstChild(allocator, node, node_index, out),
        .important => try detectImportant(allocator, node, node_index, out),
        .leading_star => try detectLeadingStar(allocator, node, node_index, out),
        .leading_underscore => try detectLeadingUnderscore(allocator, node, node_index, out),
        .media_slash0 => try detectMediaSlash0(allocator, node, node_index, out),
        .media_slash0_slash9 => try detectMediaSlash0Slash9(allocator, node, node_index, out),
        .media_slash9 => try detectMediaSlash9(allocator, node, node_index, out),
        .slash9 => try detectSlash9(allocator, node, node_index, out),
        .star_html => try detectStarHtml(allocator, node, node_index, out),
        .trailing_slash_comma => try detectTrailingSlashComma(allocator, node, node_index, out),
    }
}
