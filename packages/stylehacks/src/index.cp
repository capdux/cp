// Source: npm/stylehacks@9.0.8 (https://github.com/cssnano/cssnano, MIT) | Upstream LOC: 998 -> CP LOC: 818 (82.0%)
// CSS browser hack detector & remover for IE, Firefox, Opera selector, property, value, and media query hacks.

const std = @import("std");
import { trim, eqIgnoreCase, findByte } from "cap:ascii";
import { parseBrowserClause, matchBrowserVersion } from "browserslist";
import { SelectorHackKind, SelectorHackScan, scanSelectorHacks, findSelectorHacks } from "./scanner.cp";
import {
    FF_2, IE_5_5, IE_6, IE_7, IE_8, OP_9,
    MEDIA_QUERY, PROPERTY, SELECTOR, VALUE, IMPORTANT_ID,
    CssNodeKind, CssNode, HackPluginId, HackFinding,
    isMixin, pluginTargets, pluginAcceptsNode, runPlugin,
} from "./plugins.cp";

pub const HackSelectorKind = SelectorHackKind;
pub const HackScanResult = SelectorHackScan;
pub const scanHacksInSelector = scanSelectorHacks;
pub const findHacksInSelector = findSelectorHacks;
pub const NodeKind = CssNodeKind;
pub const Node = CssNode;
pub const CssNodeType = CssNode;
pub const PluginId = HackPluginId;
pub const Finding = HackFinding;
pub const checkMixin = isMixin;

pub const ALL_PLUGINS: [12]HackPluginId = [
    .body_empty,
    .html_combinator_comment_body,
    .html_first_child,
    .important,
    .leading_star,
    .leading_underscore,
    .media_slash0,
    .media_slash0_slash9,
    .media_slash9,
    .slash9,
    .star_html,
    .trailing_slash_comma,
];

pub fn makeRule(selector: []const u8, raw_selector: ([]const u8)?): CssNode {
    return CssNode{ kind: .rule, selector: selector, raw_selector: raw_selector, prop: "", value: "", raw_before: null, name: "", params: "" };
}

pub fn makeDecl(prop: []const u8, value: []const u8, raw_before: ([]const u8)?): CssNode {
    return CssNode{ kind: .decl, selector: "", raw_selector: null, prop: prop, value: value, raw_before: raw_before, name: "", params: "" };
}

pub fn makeAtRule(name: []const u8, params: []const u8): CssNode {
    return CssNode{ kind: .atrule, selector: "", raw_selector: null, prop: "", value: "", raw_before: null, name: name, params: params };
}

pub fn freeFindings(allocator: std.mem.Allocator, findings: []HackFinding) {
    for (f of findings) {
        if (f.owned_hack) unsafe { allocator.free(f.hack); }
    }
    unsafe { allocator.free(findings); }
}

fn parseTargetBrowser(target: []const u8): struct { name: []const u8, maj: u32, min: u32 } {
    const sp = findByte(target, ' ', 0) ?? target.len;
    const bname = trim(target[0..sp]);
    const ver = if (sp < target.len) trim(target[(sp + 1)..target.len]) else "";
    const dot = findByte(ver, '.', 0) ?? ver.len;
    const maj = std.fmt.parseInt(u32, ver[0..dot], 10) catch 0;
    const min: u32 = if (dot + 1 < ver.len) (std.fmt.parseInt(u32, ver[(dot + 1)..ver.len], 10) catch 0) else 0;
    return .{ .name = bname, .maj = maj, .min = min };
}

fn targetMatchesBrowserSpec(target: []const u8, browser_spec: []const u8): bool {
    const t = parseTargetBrowser(target);
    if (eqIgnoreCase(trim(browser_spec), target)) return true;
    const clause = parseBrowserClause(browser_spec);
    if (clause.op != .Unknown) {
        return matchBrowserVersion(clause, t.name, t.maj, t.min, 127);
    }
    return false;
}

fn isPluginDisjointFromBrowsers(id: HackPluginId, browsers: []const []const u8): bool {
    const targets = pluginTargets(id);
    for (target of targets) {
        for (b of browsers) {
            if (targetMatchesBrowserSpec(target, b)) return false;
        }
    }
    return true;
}

pub fn detect(allocator: std.mem.Allocator, node: CssNode): !bool {
    let findings = std.ArrayList(HackFinding).empty;
    defer {
        for (f of findings.items) {
            if (f.owned_hack) unsafe { allocator.free(f.hack); }
        }
        findings.deinit(allocator);
    }
    for (pid of ALL_PLUGINS) {
        if (!pluginAcceptsNode(pid, node.kind)) continue;
        try runPlugin(allocator, pid, node, 0, &findings);
        if (findings.items.len > 0) return true;
    }
    return false;
}

pub struct Stylehacks {
    allocator: std.mem.Allocator,
    browsers: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator, override_browsers: []const []const u8): !Stylehacks {
        let browsers = std.ArrayList([]const u8).empty;
        errdefer browsers.deinit(allocator);
        if (override_browsers.len == 0) {
            const defaults: [4][]const u8 = ["chrome >= 100", "firefox >= 100", "safari >= 15", "edge >= 100"];
            try browsers.appendSlice(allocator, &defaults);
        } else {
            try browsers.appendSlice(allocator, override_browsers);
        }
        return Stylehacks{ allocator: allocator, browsers: browsers };
    }

    pub fn deinit(*_) {
        _.browsers.deinit(_.allocator);
    }

    pub fn activePlugins(allocator: std.mem.Allocator): ![]HackPluginId {
        let out = std.ArrayList(HackPluginId).empty;
        errdefer out.deinit(allocator);
        for (pid of ALL_PLUGINS) {
            if (isPluginDisjointFromBrowsers(pid, _.browsers.items)) {
                try out.append(allocator, pid);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn analyze(allocator: std.mem.Allocator, nodes: []const CssNode): ![]HackFinding {
        const active = try _.activePlugins(allocator);
        defer { unsafe { allocator.free(active); } }

        let findings = std.ArrayList(HackFinding).empty;
        errdefer {
            for (f of findings.items) {
                if (f.owned_hack) unsafe { allocator.free(f.hack); }
            }
            findings.deinit(allocator);
        }

        for (i of 0..nodes.len) {
            const node = nodes[i];
            for (pid of active) {
                if (!pluginAcceptsNode(pid, node.kind)) continue;
                try runPlugin(allocator, pid, node, i, &findings);
            }
        }
        return findings.toOwnedSlice(allocator);
    }

    pub fn filterCleanNodes(allocator: std.mem.Allocator, nodes: []const CssNode): ![]CssNode {
        const findings = try _.analyze(allocator, nodes);
        defer freeFindings(allocator, findings);

        let out = std.ArrayList(CssNode).empty;
        errdefer out.deinit(allocator);

        for (i of 0..nodes.len) {
            let is_hack = false;
            for (f of findings) {
                if (f.node_index == i) {
                    is_hack = true;
                    break;
                }
            }
            if (!is_hack) try out.append(allocator, nodes[i]);
        }
        return out.toOwnedSlice(allocator);
    }
}
