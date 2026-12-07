// Type definitions for CP

import { trim, eqIgnoreCase, findByte } from "cap:ascii";
import { parseBrowserClause, matchBrowserVersion } from "browserslist";
export class BrowserStat {
    browser: &[]u8,
    version: &[]u8,
    status: &[]u8,
}

export class FeatureData {
    name: &[]u8,
    title: &[]u8,
    stats: &[]BrowserStat,
}

export class BrowserSupport {
    browser: &[]u8,
    y: f64?,
    n: f64?,
    a: f64?,
    x: f64?,
    u: f64?,
}

export fn contains(haystack: &[]u8, needle: &[]u8): bool;
export fn parseLeftVersion(ver: &[]u8): f64?;
export fn parseMajorMinor(ver: &[]u8): struct { maj: u32, min: u32 };
export fn parseCaniuseData(allocator: std.mem.Allocator, feat: FeatureData, scope: &[]&[]u8): ![]BrowserSupport;
export fn getLatestStableBrowsers(): [4]&[]u8;
export class CaniuseApi {
    allocator: std.mem.Allocator,
    features: &[]FeatureData,
    scope: std.ArrayList([]const u8),
    fn init(allocator: std.mem.Allocator, features: &[]FeatureData): !CaniuseApi;
    fn deinit(_: auto);
    fn setBrowserScope(_: auto, browsers: &[]&[]u8): !void;
    fn getBrowserScope(): &[]&[]u8;
    fn find(allocator: std.mem.Allocator, query: &[]u8): ![]&[]u8;
    fn resolveFeature(query: &[]u8): FeatureData?;
    fn getSupport(allocator: std.mem.Allocator, query: &[]u8): ![]BrowserSupport;
    fn isSupported(query: &[]u8, browser_query: &[]u8): !bool;
}

