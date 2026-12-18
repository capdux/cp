// Source: npm/psl@1.15.0 (https://github.com/lupomontero/psl, MIT) | Upstream LOC: 247 -> CP LOC: 259 (104.9%)
const std = @import("std");
import { toAsciiDomain, isAsciiOnly } from "punycode";
import { eqIgnoreCase } from "cap:ascii";

pub enum PslErrorCode {
    DOMAIN_TOO_SHORT,
    DOMAIN_TOO_LONG,
    LABEL_STARTS_WITH_DASH,
    LABEL_ENDS_WITH_DASH,
    LABEL_TOO_LONG,
    LABEL_TOO_SHORT,
    LABEL_INVALID_CHARS,
}

pub fn errorMessage(code: PslErrorCode): []const u8 {
    return switch (code) {
        .DOMAIN_TOO_SHORT => "Domain name too short.",
        .DOMAIN_TOO_LONG => "Domain name too long. It should be no more than 255 chars.",
        .LABEL_STARTS_WITH_DASH => "Domain name label can not start with a dash.",
        .LABEL_ENDS_WITH_DASH => "Domain name label can not end with a dash.",
        .LABEL_TOO_LONG => "Domain name label should be at most 63 chars long.",
        .LABEL_TOO_SHORT => "Domain name label should be at least 1 character long.",
        .LABEL_INVALID_CHARS => "Domain name label can only contain alphanumeric characters or dashes.",
    };
}

pub struct PslRule {
    pub rule: []const u8;
    pub suffix: []const u8;
    pub wildcard: bool;
    pub exception: bool;

    pub static fn fromRaw(raw: []const u8): PslRule {
        if (raw.len >= 2 && raw[0] == '*' && raw[1] == '.') {
            return PslRule { rule: raw, suffix: raw[2..], wildcard: true, exception: false };
        }
        if (raw.len >= 1 && raw[0] == '!') {
            return PslRule { rule: raw, suffix: raw[1..], wildcard: false, exception: true };
        }
        return PslRule { rule: raw, suffix: raw, wildcard: false, exception: false };
    }
}

pub const DEFAULT_RULES: []const []const u8 = &[
    "com", "org", "net", "edu", "gov", "mil", "int", "io", "dev", "app", "ai", "co", "me", "tv", "cc",
    "info", "biz", "xyz", "top", "site", "online", "cloud", "tech", "sh", "gg", "fm", "ly", "so", "to",
    "uk", "co.uk", "org.uk", "ac.uk", "gov.uk", "me.uk", "net.uk", "nhs.uk", "police.uk", "sch.uk",
    "us", "ca", "de", "fr", "nl", "es", "it", "ch", "se", "no", "dk", "fi", "be", "at", "pl", "ru",
    "jp", "co.jp", "ne.jp", "or.jp", "ac.jp", "go.jp", "ed.jp", "gr.jp", "lg.jp",
    "*.kawasaki.jp", "!city.kawasaki.jp", "*.kobe.jp", "!city.kobe.jp", "*.nagoya.jp", "!city.nagoya.jp",
    "*.sapporo.jp", "!city.sapporo.jp", "*.sendai.jp", "!city.sendai.jp", "*.yokohama.jp", "!city.yokohama.jp",
    "cn", "com.cn", "net.cn", "org.cn", "gov.cn", "edu.cn", "ac.cn",
    "au", "com.au", "net.au", "org.au", "edu.au", "gov.au", "asn.au", "id.au",
    "br", "com.br", "net.br", "org.br", "gov.br", "edu.br",
    "in", "co.in", "net.in", "org.in", "gen.in", "firm.in", "ind.in", "ac.in", "edu.in", "gov.in",
    "nz", "co.nz", "net.nz", "org.nz", "govt.nz", "ac.nz",
    "za", "co.za", "org.za", "net.za", "gov.za", "ac.za",
    "sg", "com.sg", "net.sg", "org.sg", "gov.sg", "edu.sg",
    "tw", "com.tw", "net.tw", "org.tw", "gov.tw", "edu.tw",
    "hk", "com.hk", "net.hk", "org.hk", "gov.hk", "edu.hk",
    "kr", "co.kr", "or.kr", "ne.kr", "go.kr", "ac.kr",
    "mx", "com.mx", "org.mx", "gob.mx", "edu.mx",
    "ck", "*.ck", "!www.ck", "*.bd", "*.bn", "*.er", "*.fj", "*.fk", "*.jm", "*.kh", "*.kw", "*.mm",
    "github.io", "gitlab.io", "s3.amazonaws.com", "herokuapp.com", "pages.dev", "workers.dev",
    "vercel.app", "netlify.app", "blogspot.com", "appspot.com", "compute.amazonaws.com",
];

fn toAsciiLower(input: []const u8, buf: []u8): []const u8 {
    let tmp: [512]u8 = undefined;
    let ascii_slice: []const u8 = input;
    if (!isAsciiOnly(input)) {
        const n = toAsciiDomain(input, tmp[0..]);
        if (n >= 0) {
            ascii_slice = tmp[0..@intCast(n)];
        }
    }
    const len = if (ascii_slice.len < buf.len) ascii_slice.len else buf.len;
    for (i of 0..len) {
        buf[i] = std.ascii.toLower(ascii_slice[i]);
    }
    return buf[0..len];
}

pub fn validate(input: []const u8): PslErrorCode? {
    let buf: [512]u8 = undefined;
    const ascii = toAsciiLower(input, buf[0..]);
    if (ascii.len < 1) return PslErrorCode.DOMAIN_TOO_SHORT;
    if (ascii.len > 255) return PslErrorCode.DOMAIN_TOO_LONG;

    let it = std.mem.splitScalar(u8, ascii, '.');
    while (label := it.next()) {
        if (label.len == 0) return PslErrorCode.LABEL_TOO_SHORT;
        if (label.len > 63) return PslErrorCode.LABEL_TOO_LONG;
        if (label[0] == '-') return PslErrorCode.LABEL_STARTS_WITH_DASH;
        if (label[label.len - 1] == '-') return PslErrorCode.LABEL_ENDS_WITH_DASH;
        for (i of 0..label.len) {
            const c = label[i];
            const ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
            if (!ok) return PslErrorCode.LABEL_INVALID_CHARS;
        }
    }
    return null;
}

pub fn findRule(domain: []const u8, extra_rules: []const []const u8): PslRule? {
    let ascii_buf: [512]u8 = undefined;
    const puny = toAsciiLower(domain, ascii_buf[0..]);

    // Try matching longest suffix first (exact/exception/wildcard), checking extra_rules then DEFAULT_RULES.
    let start: usize = 0;
    while (true) {
        const candidate = puny[start..];
        let matched: PslRule? = null;
        for (i of 0..extra_rules.len) {
            const r = PslRule.fromRaw(extra_rules[i]);
            if (eqIgnoreCase(r.suffix, candidate)) {
                if (r.exception) return r;
                if (matched == null || (r.wildcard && !matched.?.wildcard)) matched = r;
            }
        }
        for (i of 0..DEFAULT_RULES.len) {
            const r = PslRule.fromRaw(DEFAULT_RULES[i]);
            if (eqIgnoreCase(r.suffix, candidate)) {
                if (r.exception) return r;
                if (matched == null || (r.wildcard && !matched.?.wildcard)) matched = r;
            }
        }
        if (m := matched) return m;
        if (dot := std.mem.indexOfScalarPos(u8, puny, start, '.')) {
            start = dot + 1;
        } else {
            break;
        }
    }
    return null;
}

pub struct ParsedDomain {
    pub allocator: std.mem.Allocator;
    pub input: []const u8;
    pub tld: ([]const u8)? = null;
    pub sld: ([]const u8)? = null;
    pub domain: ([]const u8)? = null;
    pub subdomain: ([]const u8)? = null;
    pub listed: bool = false;
    pub err_code: PslErrorCode? = null;
    pub err_msg: ([]const u8)? = null;

    pub fn deinit(*_) {
        if (v := _.tld) _.allocator.free(v);
        if (v := _.sld) _.allocator.free(v);
        if (v := _.domain) _.allocator.free(v);
        if (v := _.subdomain) _.allocator.free(v);
    }
}

fn joinParts(alloc: std.mem.Allocator, parts: []const []const u8): ([]const u8)! {
    return std.mem.join(alloc, ".", parts);
}

pub fn parseWithRules(allocator: std.mem.Allocator, input: []const u8, extra_rules: []const []const u8): ParsedDomain! {
    let lower_buf: [512]u8 = undefined;
    let domain = toAsciiLower(input, lower_buf[0..]);
    if (domain.len > 0 && domain[domain.len - 1] == '.') {
        domain = domain[0..domain.len - 1];
    }

    if (ec := validate(domain)) {
        return ParsedDomain {
            allocator: allocator,
            input: input,
            err_code: ec,
            err_msg: errorMessage(ec),
        };
    }

    let parsed = ParsedDomain { allocator: allocator, input: input };
    let parts: std.ArrayList([]const u8) = .empty;
    defer parts.deinit(allocator);
    let it = std.mem.splitScalar(u8, domain, '.');
    while (p := it.next()) {
        try parts.append(allocator, p);
    }

    if (parts.items.len > 0 && std.mem.eql(u8, parts.items[parts.items.len - 1], "local")) {
        return parsed;
    }

    const maybe_rule = findRule(domain, extra_rules);
    if (maybe_rule == null) {
        if (parts.items.len < 2) return parsed;
        const tld_str = parts.pop().?;
        const sld_str = parts.pop().?;
        parsed.tld = try allocator.dupe(u8, tld_str);
        parsed.sld = try allocator.dupe(u8, sld_str);
        parsed.domain = try joinParts(allocator, &.{ sld_str, tld_str });
        if (parts.items.len > 0) {
            parsed.subdomain = try joinParts(allocator, parts.items);
        }
        return parsed;
    }

    const rule = maybe_rule.?;
    parsed.listed = true;

    let tld_parts: std.ArrayList([]const u8) = .empty;
    defer tld_parts.deinit(allocator);
    let tit = std.mem.splitScalar(u8, rule.suffix, '.');
    while (tp := tit.next()) try tld_parts.append(allocator, tp);

    let priv_len = if (parts.items.len >= tld_parts.items.len) parts.items.len - tld_parts.items.len else 0;
    let priv_parts: std.ArrayList([]const u8) = .empty;
    defer priv_parts.deinit(allocator);
    for (i of 0..priv_len) try priv_parts.append(allocator, parts.items[i]);

    if (rule.exception && tld_parts.items.len > 0) {
        const shifted = tld_parts.orderedRemove(0);
        try priv_parts.append(allocator, shifted);
    }

    parsed.tld = try joinParts(allocator, tld_parts.items);
    if (priv_parts.items.len == 0) return parsed;

    if (rule.wildcard) {
        const popped = priv_parts.pop().?;
        try tld_parts.insert(allocator, 0, popped);
        if (old_tld := parsed.tld) allocator.free(old_tld);
        parsed.tld = try joinParts(allocator, tld_parts.items);
    }
    if (priv_parts.items.len == 0) return parsed;

    const sld_part = priv_parts.pop().?;
    parsed.sld = try allocator.dupe(u8, sld_part);
    parsed.domain = try joinParts(allocator, &.{ sld_part, parsed.tld.? });
    if (priv_parts.items.len > 0) {
        parsed.subdomain = try joinParts(allocator, priv_parts.items);
    }
    return parsed;
}

pub fn parse(allocator: std.mem.Allocator, input: []const u8): ParsedDomain! {
    const empty: []const []const u8 = DEFAULT_RULES[0..0];
    return parseWithRules(allocator, input, empty);
}

pub fn get(allocator: std.mem.Allocator, input: []const u8): ([]const u8)?! {
    if (input.len == 0) return null;
    let p = try parse(allocator, input);
    defer p.deinit();
    if (d := p.domain) return try allocator.dupe(u8, d);
    return null;
}

pub fn isValid(allocator: std.mem.Allocator, input: []const u8): bool! {
    let p = try parse(allocator, input);
    defer p.deinit();
    return p.listed && (p.domain != null);
}
