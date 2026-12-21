// Source: crates.io/urlpattern@0.6.0 (https://github.com/denoland/rust-urlpattern, MIT) | Upstream LOC: 3134 -> CP LOC: 3208 (102.4%)
// WHATWG URLPattern parser, compiler, test & exec matching across all 8 URL components.

const std = @import("std");

export * from "./error.cp";
export * from "./tokenizer.cp";
export * from "./parser.cp";
export * from "./quirks.cp";
export * from "./constructor_parser.cp";
export * from "./canonicalize.cp";
export * from "./regexp.cp";
export * from "./matcher.cp";
export * from "./component.cp";

import { UrlPatternErr } from "./error.cp";
import { PatternOptions, identityEncode } from "./parser.cp";
import {
    ParsedUrl,
    parseUrlString,
    canonicalizeProtocol,
    canonicalizeUsername,
    canonicalizePassword,
    canonicalizeHostname,
    canonicalizePort,
    canonicalizePathname,
    canonicalizeOpaquePathname,
    canonicalizeSearch,
    canonicalizeHash,
} from "./quirks.cp";
import { UrlPatternInit, parseConstructorString } from "./constructor_parser.cp";
import { ProcessType, processUrlPatternInit } from "./canonicalize.cp";
import { Component } from "./component.cp";

/// Options passed when constructing a `UrlPattern`.
pub struct UrlPatternOptions {
    ignore_case: bool = false;

    pub static fn defaultOpts(): UrlPatternOptions {
        return .{ .ignore_case = false };
    }
}

/// A single named or positional capture group from a matched component.
pub struct GroupEntry {
    name: []u8;
    value: ([]u8)?;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        if (v := _.value) unsafe { allocator.free(v); }
    }
}

/// Match result for a single URL component (`input` string + captured `groups`).
pub struct UrlPatternComponentResult {
    input: []u8;
    groups: []GroupEntry;

    /// Looks up a captured group value by name (or numeric index string like `"0"`).
    pub fn getGroup(name: []const u8): ([]const u8)? {
        for (g of _.groups) {
            if (std.mem.eql(u8, g.name, name)) {
                return g.value;
            }
        }
        return null;
    }

    pub fn hasGroup(name: []const u8): bool {
        for (g of _.groups) {
            if (std.mem.eql(u8, g.name, name)) return true;
        }
        return false;
    }

    pub fn groupCount(): usize {
        return _.groups.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.input); }
        for (i of 0.._.groups.len) {
            _.groups[i].deinit(allocator);
        }
        unsafe { allocator.free(_.groups); }
    }
}

/// Full result returned by `UrlPattern.execUrl` / `UrlPattern.execInit`.
pub struct UrlPatternResult {
    protocol: UrlPatternComponentResult;
    username: UrlPatternComponentResult;
    password: UrlPatternComponentResult;
    hostname: UrlPatternComponentResult;
    port: UrlPatternComponentResult;
    pathname: UrlPatternComponentResult;
    search: UrlPatternComponentResult;
    hash: UrlPatternComponentResult;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.protocol.deinit(allocator);
        _.username.deinit(allocator);
        _.password.deinit(allocator);
        _.hostname.deinit(allocator);
        _.port.deinit(allocator);
        _.pathname.deinit(allocator);
        _.search.deinit(allocator);
        _.hash.deinit(allocator);
    }
}

fn buildComponentResult(
    allocator: std.mem.Allocator,
    comp: Component,
    input: []const u8,
): (UrlPatternComponentResult?)! {
    let mres = (try comp.matches(allocator, input)) orelse return null;
    defer mres.deinit(allocator);

    const in_copy = try unsafe { allocator.dupe(u8, input) };
    errdefer { unsafe { allocator.free(in_copy); } }

    let entries: std.ArrayList(GroupEntry) = .empty;
    errdefer {
        for (i of 0..entries.items.len) entries.items[i].deinit(allocator);
        entries.deinit(allocator);
    }

    for (i of 0..comp.group_names.len) {
        const name_copy = try unsafe { allocator.dupe(u8, comp.group_names[i]) };
        errdefer { unsafe { allocator.free(name_copy); } }
        let val_copy: ([]u8)? = null;
        if (i < mres.groups.len) {
            if (g := mres.groups[i]) {
                val_copy = try unsafe { allocator.dupe(u8, g) };
            }
        }
        try entries.append(allocator, GroupEntry { .name = name_copy, .value = val_copy });
    }

    return UrlPatternComponentResult {
        .input = in_copy,
        .groups = try entries.toOwnedSlice(allocator),
    };
}

/// Compiled WHATWG `URLPattern` matching across all 8 URL components.
pub struct UrlPattern {
    protocol_comp: Component;
    username_comp: Component;
    password_comp: Component;
    hostname_comp: Component;
    port_comp: Component;
    pathname_comp: Component;
    search_comp: Component;
    hash_comp: Component;

    /// Parses and compiles a `UrlPattern` from a constructor string (and optional `base_url`).
    pub static fn fromString(
        allocator: std.mem.Allocator,
        input: []const u8,
        base_url: ([]const u8)?,
        options: UrlPatternOptions,
    ): UrlPattern! {
        let parsed_init = try parseConstructorString(allocator, input);
        defer parsed_init.deinit(allocator);

        if (base_url == null and parsed_init.protocol == null) {
            return UrlPatternErr.BaseUrlRequired;
        }

        let init = parsed_init.asInit();
        init.base_url = base_url;
        return fromInit(allocator, init, options);
    }

    /// Parses and compiles a `UrlPattern` from a `UrlPatternInit` dictionary.
    pub static fn fromInit(
        allocator: std.mem.Allocator,
        init: UrlPatternInit,
        options: UrlPatternOptions,
    ): UrlPattern! {
        let processed = try processUrlPatternInit(allocator, init, ProcessType.Pattern);
        defer processed.deinit(allocator);

        const default_opts = PatternOptions.defaultOpts();
        const host_opts = PatternOptions.hostnameOpts();
        const path_opts = PatternOptions.pathnameOpts(options.ignore_case);
        const ci_opts = PatternOptions { .delimiter = 0, .prefix = 0, .ignore_case = options.ignore_case };

        let proto_comp = try Component.compile(allocator, processed.protocol, default_opts, canonicalizeProtocol);
        errdefer proto_comp.deinit(allocator);

        const is_special = try proto_comp.protocolMatchesSpecialScheme(allocator);

        let user_comp = try Component.compile(allocator, processed.username, default_opts, canonicalizeUsername);
        errdefer user_comp.deinit(allocator);

        let pass_comp = try Component.compile(allocator, processed.password, default_opts, canonicalizePassword);
        errdefer pass_comp.deinit(allocator);

        let host_comp = try Component.compile(allocator, processed.hostname, host_opts, canonicalizeHostname);
        errdefer host_comp.deinit(allocator);

        let port_comp = try Component.compile(allocator, processed.port, default_opts, identityEncode);
        errdefer port_comp.deinit(allocator);

        let path_comp = if (is_special)
            try Component.compile(allocator, processed.pathname, path_opts, canonicalizePathname)
        else
            try Component.compile(allocator, processed.pathname, ci_opts, canonicalizeOpaquePathname);
        errdefer path_comp.deinit(allocator);

        let search_comp = try Component.compile(allocator, processed.search, ci_opts, canonicalizeSearch);
        errdefer search_comp.deinit(allocator);

        let hash_comp = try Component.compile(allocator, processed.hash, ci_opts, canonicalizeHash);
        errdefer hash_comp.deinit(allocator);

        return UrlPattern {
            .protocol_comp = proto_comp,
            .username_comp = user_comp,
            .password_comp = pass_comp,
            .hostname_comp = host_comp,
            .port_comp = port_comp,
            .pathname_comp = path_comp,
            .search_comp = search_comp,
            .hash_comp = hash_comp,
        };
    }

    pub fn protocol(): []const u8 {
        return _.protocol_comp.pattern_string;
    }

    pub fn username(): []const u8 {
        return _.username_comp.pattern_string;
    }

    pub fn password(): []const u8 {
        return _.password_comp.pattern_string;
    }

    pub fn hostname(): []const u8 {
        return _.hostname_comp.pattern_string;
    }

    pub fn port(): []const u8 {
        return _.port_comp.pattern_string;
    }

    pub fn pathname(): []const u8 {
        return _.pathname_comp.pattern_string;
    }

    pub fn search(): []const u8 {
        return _.search_comp.pattern_string;
    }

    pub fn hash(): []const u8 {
        return _.hash_comp.pattern_string;
    }

    pub fn hasRegExpGroups(): bool {
        return _.protocol_comp.has_regexp_groups or
            _.username_comp.has_regexp_groups or
            _.password_comp.has_regexp_groups or
            _.hostname_comp.has_regexp_groups or
            _.port_comp.has_regexp_groups or
            _.pathname_comp.has_regexp_groups or
            _.search_comp.has_regexp_groups or
            _.hash_comp.has_regexp_groups;
    }

    fn execComponents(
        allocator: std.mem.Allocator,
        proto: []const u8,
        user: []const u8,
        pass: []const u8,
        host: []const u8,
        port_s: []const u8,
        path: []const u8,
        srch: []const u8,
        hsh: []const u8,
    ): (UrlPatternResult?)! {
        let r_proto = (try buildComponentResult(allocator, _.protocol_comp, proto)) orelse return null;
        errdefer r_proto.deinit(allocator);
        let r_user = (try buildComponentResult(allocator, _.username_comp, user)) orelse {
            r_proto.deinit(allocator);
            return null;
        };
        errdefer r_user.deinit(allocator);
        let r_pass = (try buildComponentResult(allocator, _.password_comp, pass)) orelse {
            r_user.deinit(allocator);
            r_proto.deinit(allocator);
            return null;
        };
        errdefer r_pass.deinit(allocator);
        let r_host = (try buildComponentResult(allocator, _.hostname_comp, host)) orelse {
            r_pass.deinit(allocator);
            r_user.deinit(allocator);
            r_proto.deinit(allocator);
            return null;
        };
        errdefer r_host.deinit(allocator);
        let r_port = (try buildComponentResult(allocator, _.port_comp, port_s)) orelse {
            r_host.deinit(allocator);
            r_pass.deinit(allocator);
            r_user.deinit(allocator);
            r_proto.deinit(allocator);
            return null;
        };
        errdefer r_port.deinit(allocator);
        let r_path = (try buildComponentResult(allocator, _.pathname_comp, path)) orelse {
            r_port.deinit(allocator);
            r_host.deinit(allocator);
            r_pass.deinit(allocator);
            r_user.deinit(allocator);
            r_proto.deinit(allocator);
            return null;
        };
        errdefer r_path.deinit(allocator);
        let r_search = (try buildComponentResult(allocator, _.search_comp, srch)) orelse {
            r_path.deinit(allocator);
            r_port.deinit(allocator);
            r_host.deinit(allocator);
            r_pass.deinit(allocator);
            r_user.deinit(allocator);
            r_proto.deinit(allocator);
            return null;
        };
        errdefer r_search.deinit(allocator);
        let r_hash = (try buildComponentResult(allocator, _.hash_comp, hsh)) orelse {
            r_search.deinit(allocator);
            r_path.deinit(allocator);
            r_port.deinit(allocator);
            r_host.deinit(allocator);
            r_pass.deinit(allocator);
            r_user.deinit(allocator);
            r_proto.deinit(allocator);
            return null;
        };

        return UrlPatternResult {
            .protocol = r_proto,
            .username = r_user,
            .password = r_pass,
            .hostname = r_host,
            .port = r_port,
            .pathname = r_path,
            .search = r_search,
            .hash = r_hash,
        };
    }

    /// Executes the pattern against a URL string (and optional `base_url`), returning `UrlPatternResult` or `null`.
    pub fn execUrl(allocator: std.mem.Allocator, url_str: []const u8, base_url: ([]const u8)?): (UrlPatternResult?)! {
        let parsed = parseUrlString(allocator, url_str, base_url) catch return null;
        defer parsed.deinit(allocator);
        return _.execComponents(
            allocator,
            parsed.protocol,
            parsed.username,
            parsed.password,
            parsed.hostname,
            parsed.port,
            parsed.pathname,
            parsed.search,
            parsed.hash,
        );
    }

    /// Executes the pattern against a `UrlPatternInit` dictionary, returning `UrlPatternResult` or `null`.
    pub fn execInit(allocator: std.mem.Allocator, init: UrlPatternInit): (UrlPatternResult?)! {
        let proc = processUrlPatternInit(allocator, init, ProcessType.Url) catch return null;
        defer proc.deinit(allocator);
        return _.execComponents(
            allocator,
            proc.protocol orelse "",
            proc.username orelse "",
            proc.password orelse "",
            proc.hostname orelse "",
            proc.port orelse "",
            proc.pathname orelse "",
            proc.search orelse "",
            proc.hash orelse "",
        );
    }

    /// Tests whether a URL string matches this pattern.
    pub fn testUrl(allocator: std.mem.Allocator, url_str: []const u8, base_url: ([]const u8)?): bool! {
        if (res := try _.execUrl(allocator, url_str, base_url)) {
            let mut_res = res;
            mut_res.deinit(allocator);
            return true;
        }
        return false;
    }

    /// Tests whether a `UrlPatternInit` dictionary matches this pattern.
    pub fn testInit(allocator: std.mem.Allocator, init: UrlPatternInit): bool! {
        if (res := try _.execInit(allocator, init)) {
            let mut_res = res;
            mut_res.deinit(allocator);
            return true;
        }
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.protocol_comp.deinit(allocator);
        _.username_comp.deinit(allocator);
        _.password_comp.deinit(allocator);
        _.hostname_comp.deinit(allocator);
        _.port_comp.deinit(allocator);
        _.pathname_comp.deinit(allocator);
        _.search_comp.deinit(allocator);
        _.hash_comp.deinit(allocator);
    }
}

pub const URLPattern = UrlPattern;
pub const URLPatternInit = UrlPatternInit;
pub const URLPatternOptions = UrlPatternOptions;
pub const URLPatternResult = UrlPatternResult;
