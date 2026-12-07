// Source: npm/caniuse-api@4.0.0 (https://github.com/MoOx/caniuse-api, MIT) | Upstream LOC: 133 -> CP LOC: 151 (113.5%)
// Browser feature support query engine over caniuse feature stats & browserslist.

const std = @import("std");
import { trim, eqIgnoreCase, findByte } from "cap:ascii";
import { parseBrowserClause, matchBrowserVersion } from "browserslist";

pub struct BrowserStat { browser: []const u8, version: []const u8, status: []const u8 }
pub struct FeatureData { name: []const u8, title: []const u8, stats: []const BrowserStat }
pub struct BrowserSupport { browser: []const u8, y: f64?, n: f64?, a: f64?, x: f64?, u: f64? }

pub fn contains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn parseLeftVersion(ver: []const u8): f64? {
    const dash = findByte(ver, '-', 0) ?? ver.len;
    const part = trim(ver[0..dash]);
    if (part.len == 0) return null;
    return std.fmt.parseFloat(f64, part) catch return null;
}

fn parseMajorMinor(ver: []const u8): struct { maj: u32, min: u32 } {
    const dash = findByte(ver, '-', 0) ?? ver.len;
    const part = trim(ver[0..dash]);
    const dot = findByte(part, '.', 0) ?? part.len;
    const maj = std.fmt.parseInt(u32, part[0..dot], 10) catch 0;
    const min: u32 = if (dot + 1 < part.len) (std.fmt.parseInt(u32, part[(dot + 1)..part.len], 10) catch 0) else 0;
    return .{ .maj = maj, .min = min };
}

pub fn parseCaniuseData(allocator: std.mem.Allocator, feat: FeatureData, scope: []const []const u8): ![]BrowserSupport {
    let out = std.ArrayList(BrowserSupport).empty;
    errdefer out.deinit(allocator);
    for (browser of scope) {
        let sup = BrowserSupport{ browser: browser, y: null, n: null, a: null, x: null, u: null };
        for (st of feat.stats) {
            if (!eqIgnoreCase(st.browser, browser)) continue;
            const ver_num = parseLeftVersion(st.version) orelse continue;
            let it = std.mem.tokenizeScalar(u8, st.status, ' ');
            while (tok := it.next()) {
                if (tok.len == 0 || tok[0] == '#' || tok[0] == 'd') continue;
                const ch = tok[0];
                if (ch == 'y' && (sup.y == null || ver_num < sup.y.?)) sup.y = ver_num
                else if (ch == 'n' && (sup.n == null || ver_num > sup.n.?)) sup.n = ver_num
                else if (ch == 'a' && (sup.a == null || ver_num > sup.a.?)) sup.a = ver_num
                else if (ch == 'x' && (sup.x == null || ver_num > sup.x.?)) sup.x = ver_num
                else if (ch == 'u' && (sup.u == null || ver_num > sup.u.?)) sup.u = ver_num;
            }
        }
        try out.append(allocator, sup);
    }
    return out.toOwnedSlice(allocator);
}

pub fn getLatestStableBrowsers(): [4][]const u8 {
    return ["chrome 126", "firefox 127", "safari 17.5", "edge 126"];
}

pub class CaniuseApi {
    allocator: std.mem.Allocator,
    features: []const FeatureData,
    scope: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator, features: []const FeatureData): !CaniuseApi {
        let scope = std.ArrayList([]const u8).empty;
        errdefer scope.deinit(allocator);
        const defaults: [4][]const u8 = ["chrome", "firefox", "safari", "edge"];
        try scope.appendSlice(allocator, &defaults);
        return CaniuseApi{ allocator: allocator, features: features, scope: scope };
    }

    pub fn deinit(*_) {
        _.scope.deinit(_.allocator);
    }

    pub fn setBrowserScope(*_, browsers: []const []const u8): !void {
        _.scope.clearRetainingCapacity();
        for (b of browsers) {
            const sp = findByte(b, ' ', 0) ?? b.len;
            const name = trim(b[0..sp]);
            if (name.len == 0) continue;
            let exists = false;
            for (cur of _.scope.items) {
                if (eqIgnoreCase(cur, name)) { exists = true; break; }
            }
            if (!exists) try _.scope.append(_.allocator, name);
        }
    }

    pub fn getBrowserScope(): []const []const u8 {
        return _.scope.items;
    }

    pub fn find(allocator: std.mem.Allocator, query: []const u8): ![][]const u8 {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        for (f of _.features) {
            if (std.mem.eql(u8, f.name, query)) {
                try out.append(allocator, f.name);
                return out.toOwnedSlice(allocator);
            }
        }
        for (f of _.features) {
            if (contains(f.name, query)) try out.append(allocator, f.name);
        }
        return out.toOwnedSlice(allocator);
    }

    fn resolveFeature(query: []const u8): FeatureData? {
        for (f of _.features) {
            if (std.mem.eql(u8, f.name, query)) return f;
        }
        let match_idx: usize? = null;
        let match_cnt: usize = 0;
        for (i of 0.._.features.len) {
            if (contains(_.features[i].name, query)) {
                match_idx = i;
                match_cnt += 1;
            }
        }
        if (match_cnt == 1) return _.features[match_idx.?];
        return null;
    }

    pub fn getSupport(allocator: std.mem.Allocator, query: []const u8): ![]BrowserSupport {
        const feat = _.resolveFeature(query) orelse return error.FeatureNotFound;
        return parseCaniuseData(allocator, feat, _.scope.items);
    }

    pub fn isSupported(query: []const u8, browser_query: []const u8): !bool {
        const feat = _.resolveFeature(query) orelse return error.FeatureNotFound;
        const clause = parseBrowserClause(browser_query);
        let matched: usize = 0;
        for (st of feat.stats) {
            const mm = parseMajorMinor(st.version);
            const hit = if (clause.browser.len > 0 || clause.op != .Unknown)
                matchBrowserVersion(clause, st.browser, mm.maj, mm.min, 127)
            else blk: {
                const sp = findByte(browser_query, ' ', 0) ?? browser_query.len;
                break :blk eqIgnoreCase(st.browser, trim(browser_query[0..sp])) &&
                    (sp == browser_query.len || std.mem.eql(u8, st.version, trim(browser_query[(sp + 1)..browser_query.len])));
            };
            if (hit) {
                matched += 1;
                if (st.status.len == 0 || st.status[0] != 'y') return false;
            }
        }
        return matched > 0;
    }
}
