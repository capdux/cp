// Type definitions for CP

import { trim, eqIgnoreCase, findByte } from "cap:ascii";
import { parseBrowserClause, matchBrowserVersion } from "browserslist";
import { SelectorHackKind, SelectorHackScan, scanSelectorHacks, findSelectorHacks } from "./scanner.cp";
import { FF_2, IE_5_5, IE_6, IE_7, IE_8, OP_9, MEDIA_QUERY, PROPERTY, SELECTOR, VALUE, IMPORTANT_ID, CssNodeKind, CssNode, HackPluginId, HackFinding, isMixin, pluginTargets, pluginAcceptsNode, runPlugin } from "./plugins.cp";
export fn makeRule(selector: &[]u8, raw_selector: (&[]u8)?): CssNode;
export fn makeDecl(prop: &[]u8, value: &[]u8, raw_before: (&[]u8)?): CssNode;
export fn makeAtRule(name: &[]u8, params: &[]u8): CssNode;
export fn freeFindings(allocator: std.mem.Allocator, findings: []HackFinding);
export fn parseTargetBrowser(target: &[]u8): struct { name: []const u8, maj: u32, min: u32 };
export fn targetMatchesBrowserSpec(target: &[]u8, browser_spec: &[]u8): bool;
export fn isPluginDisjointFromBrowsers(id: HackPluginId, browsers: &[]&[]u8): bool;
export fn detect(allocator: std.mem.Allocator, node: CssNode): !bool;
export class Stylehacks {
    allocator: std.mem.Allocator,
    browsers: std.ArrayList([]const u8),
    fn init(allocator: std.mem.Allocator, override_browsers: &[]&[]u8): !Stylehacks;
    fn deinit(_: auto);
    fn activePlugins(allocator: std.mem.Allocator): ![]HackPluginId;
    fn analyze(allocator: std.mem.Allocator, nodes: &[]CssNode): ![]HackFinding;
    fn filterCleanNodes(allocator: std.mem.Allocator, nodes: &[]CssNode): ![]CssNode;
}

