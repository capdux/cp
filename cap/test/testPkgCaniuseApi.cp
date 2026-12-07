// Tests for caniuse-api (npm/caniuse-api@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { CaniuseApi, FeatureData, BrowserStat, getLatestStableBrowsers } from "caniuse-api";

test("caniuse-api: find, getSupport, isSupported, setBrowserScope, getLatestStableBrowsers", () => {
    const alloc = std.testing.allocator;
    const grid_stats: [5]BrowserStat = [
        BrowserStat{ browser: "chrome", version: "56", status: "n" },
        BrowserStat{ browser: "chrome", version: "57", status: "y #1" },
        BrowserStat{ browser: "chrome", version: "120", status: "y" },
        BrowserStat{ browser: "ie", version: "11", status: "a x" },
        BrowserStat{ browser: "firefox", version: "52", status: "y" },
    ];
    const flex_stats: [2]BrowserStat = [
        BrowserStat{ browser: "chrome", version: "29", status: "y" },
        BrowserStat{ browser: "ie", version: "11", status: "a" },
    ];
    const feats: [2]FeatureData = [
        FeatureData{ name: "css-grid", title: "CSS Grid Layout", stats: &grid_stats },
        FeatureData{ name: "flexbox", title: "CSS Flexible Box Layout", stats: &flex_stats },
    ];

    let api = try CaniuseApi.init(alloc, &feats);
    defer api.deinit();

    // find exact and substring
    const exact = try api.find(alloc, "css-grid");
    defer alloc.free(exact);
    expect(exact.len).toBe(1);
    expect(exact[0]).toBe("css-grid");

    const sub = try api.find(alloc, "flex");
    defer alloc.free(sub);
    expect(sub.len).toBe(1);
    expect(sub[0]).toBe("flexbox");

    // setBrowserScope & getSupport
    const scope: [2][]const u8 = ["chrome 120", "ie 11"];
    try api.setBrowserScope(&scope);
    expect(api.getBrowserScope().len).toBe(2);

    const sup = try api.getSupport(alloc, "css-grid");
    defer alloc.free(sup);
    expect(sup.len).toBe(2);
    expect(sup[0].y.?).toBe(57.0);
    expect(sup[0].n.?).toBe(56.0);
    expect(sup[1].a.?).toBe(11.0);
    expect(sup[1].x.?).toBe(11.0);

    // isSupported
    expect(try api.isSupported("css-grid", "chrome >= 57")).toBe(true);
    expect(try api.isSupported("css-grid", "chrome >= 56")).toBe(false);
    expect(try api.isSupported("css-grid", "ie 11")).toBe(false);
    expect(try api.isSupported("css-grid", "safari 99")).toBe(false);

    // getLatestStableBrowsers
    const latest = getLatestStableBrowsers();
    expect(latest.len).toBe(4);
    expect(latest[0]).toBe("chrome 126");
});
