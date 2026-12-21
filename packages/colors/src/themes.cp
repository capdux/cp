const std = @import("std");
import { StyleId, parseStyleName, wrapStyle } from "./styles.cp";
import { america, rainbow, randomColor, trap, zalgo, zebra, ZalgoOptions } from "./maps.cp";

pub struct ThemeRule {
    name: []const u8;
    styles: []const []const u8;
}

pub const GENERIC_LOGGING_THEME: [10]ThemeRule = [
    ThemeRule { name: "silly", styles: &.{ "rainbow" } },
    ThemeRule { name: "input", styles: &.{ "grey" } },
    ThemeRule { name: "verbose", styles: &.{ "cyan" } },
    ThemeRule { name: "prompt", styles: &.{ "grey" } },
    ThemeRule { name: "info", styles: &.{ "green" } },
    ThemeRule { name: "data", styles: &.{ "grey" } },
    ThemeRule { name: "help", styles: &.{ "cyan" } },
    ThemeRule { name: "warn", styles: &.{ "yellow" } },
    ThemeRule { name: "debug", styles: &.{ "blue" } },
    ThemeRule { name: "error", styles: &.{ "red" } },
];

pub fn applyNamedStyle(alloc: std.mem.Allocator, text: []const u8, style_name: []const u8, enabled: bool): ![]u8 {
    if (!enabled) return try unsafe { alloc.dupe(u8, text) };
    if (id := parseStyleName(style_name)) {
        return wrapStyle(alloc, text, id, true);
    }
    if (std.mem.eql(u8, style_name, "rainbow")) return rainbow(alloc, text, true);
    if (std.mem.eql(u8, style_name, "zebra")) return zebra(alloc, text, true);
    if (std.mem.eql(u8, style_name, "america")) return america(alloc, text, true);
    if (std.mem.eql(u8, style_name, "random")) return randomColor(alloc, text, 42, true);
    if (std.mem.eql(u8, style_name, "trap")) return trap(alloc, text, 42);
    if (std.mem.eql(u8, style_name, "zalgo")) return zalgo(alloc, text, ZalgoOptions {});
    return try unsafe { alloc.dupe(u8, text) };
}

pub fn applyStyleChain(alloc: std.mem.Allocator, text: []const u8, styles: []const []const u8, enabled: bool): ![]u8 {
    let cur = try unsafe { alloc.dupe(u8, text) };
    errdefer { unsafe { alloc.free(cur); } }
    if (!enabled) return cur;
    for (s of styles) {
        const next = try applyNamedStyle(alloc, cur, s, true);
        unsafe { alloc.free(cur); }
        cur = next;
    }
    return cur;
}

pub struct ThemeRegistry {
    alloc: std.mem.Allocator;
    rules: std.ArrayList(ThemeRule);

    pub static fn init(alloc: std.mem.Allocator): ThemeRegistry {
        return ThemeRegistry { alloc: alloc, rules: .empty };
    }

    pub fn deinit(*_) {
        _.rules.deinit(_.alloc);
    }

    pub fn setTheme(*_, rules: []const ThemeRule): !void {
        for (rule of rules) {
            let replaced = false;
            for (i of 0.._.rules.items.len) {
                if (std.mem.eql(u8, _.rules.items[i].name, rule.name)) {
                    _.rules.items[i] = rule;
                    replaced = true;
                    break;
                }
            }
            if (!replaced) try _.rules.append(_.alloc, rule);
        }
    }

    pub fn get(name: []const u8): ([]const []const u8)? {
        for (rule of _.rules.items) {
            if (std.mem.eql(u8, rule.name, name)) return rule.styles;
        }
        return null;
    }

    pub fn apply(alloc: std.mem.Allocator, theme_name: []const u8, text: []const u8, enabled: bool): ![]u8 {
        if (chain := _.get(theme_name)) {
            return applyStyleChain(alloc, text, chain, enabled);
        }
        return applyNamedStyle(alloc, text, theme_name, enabled);
    }
}

pub struct StyleChain {
    styles: [16]StyleId;
    len: usize;
    enabled: bool;

    pub static fn init(enabled: bool): StyleChain {
        return StyleChain { styles: undefined, len: 0, enabled: enabled };
    }

    pub fn push(id: StyleId): StyleChain {
        let next = StyleChain { styles: _.styles, len: _.len, enabled: _.enabled };
        if (next.len < 16) {
            next.styles[next.len] = id;
            next.len += 1;
        }
        return next;
    }

    pub fn bold(): StyleChain { return _.push(.bold); }
    pub fn dim(): StyleChain { return _.push(.dim); }
    pub fn italic(): StyleChain { return _.push(.italic); }
    pub fn underline(): StyleChain { return _.push(.underline); }
    pub fn inverse(): StyleChain { return _.push(.inverse); }
    pub fn red(): StyleChain { return _.push(.red); }
    pub fn green(): StyleChain { return _.push(.green); }
    pub fn yellow(): StyleChain { return _.push(.yellow); }
    pub fn blue(): StyleChain { return _.push(.blue); }
    pub fn magenta(): StyleChain { return _.push(.magenta); }
    pub fn cyan(): StyleChain { return _.push(.cyan); }
    pub fn white(): StyleChain { return _.push(.white); }
    pub fn bgRed(): StyleChain { return _.push(.bgRed); }
    pub fn bgBlue(): StyleChain { return _.push(.bgBlue); }
    pub fn bgYellow(): StyleChain { return _.push(.bgYellow); }

    pub fn format(alloc: std.mem.Allocator, text: []const u8): ![]u8 {
        let cur = try unsafe { alloc.dupe(u8, text) };
        errdefer { unsafe { alloc.free(cur); } }
        if (!_.enabled) return cur;
        for (i of 0.._.len) {
            const next = try wrapStyle(alloc, cur, _.styles[i], true);
            unsafe { alloc.free(cur); }
            cur = next;
        }
        return cur;
    }
}
