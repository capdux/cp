// Component parsers: host, port, path, query, hrefInfo (1:1 port of lib/parse/*.js)
const std = @import("std");
import { PercentEncoding } from "cap:url";
import { Options } from "./options.cp";
import { UrlObj, QueryEntry } from "./types.cp";
import { parseUrlString } from "./parse_urlstring.cp";
import { splitPath, joinPath, resolveDotSegments, prependSlash } from "./util_path.cp";

const HEX_UPPER: []const u8 = "0123456789ABCDEF";

fn isJsUriComponentUnescaped(c: u8): bool {
    return PercentEncoding.isUnreserved(c) || c == '!' || c == '\'' || c == '(' || c == ')' || c == '*';
}

fn encodeUriComponent(alloc: std.mem.Allocator, s: []const u8, space_as_plus: bool): ![]const u8 {
    let out: std.ArrayList(u8) = .empty;
    for (i of 0..s.len) {
        const c = s[i];
        if (space_as_plus && c == ' ') {
            try out.append(alloc, '+');
        } else if (isJsUriComponentUnescaped(c)) {
            try out.append(alloc, c);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, HEX_UPPER[((c >> 4) & 0x0F) as usize]);
            try out.append(alloc, HEX_UPPER[(c & 0x0F) as usize]);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn parseHost(url_obj: *UrlObj, options: Options) {
    if (options.ignore_www) {
        if (host := url_obj.host.full) {
            let stripped = host;
            if (std.mem.startsWith(u8, host, "www.")) {
                stripped = host[4..];
            }
            url_obj.host.stripped = stripped;
        }
    }
}

pub fn parsePort(alloc: std.mem.Allocator, url_obj: *UrlObj, options: Options): !void {
    const scheme = url_obj.scheme orelse return;
    let default_port: u16? = null;

    for (i of 0..options.default_ports.len) {
        if (std.mem.eql(u8, options.default_ports[i].scheme, scheme)) {
            default_port = options.default_ports[i].port;
            break;
        }
    }

    if (dp := default_port) {
        const dp_str = try std.fmt.allocPrint(alloc, "{d}", .{dp});
        if (url_obj.port == null) {
            url_obj.port = dp_str;
        }
        url_obj.extra.port_is_default = std.mem.eql(u8, url_obj.port.?, dp_str);
    }
}

fn isDirectoryIndex(resource: ([]const u8)?, options: Options): bool {
    const res = resource orelse return false;
    for (i of 0..options.directory_indexes.len) {
        if (std.mem.eql(u8, options.directory_indexes[i], res)) {
            return true;
        }
    }
    return false;
}

pub fn parsePath(alloc: std.mem.Allocator, url_obj: *UrlObj, options: Options): !void {
    const raw_path = url_obj.path.absolute.string orelse return;
    if (raw_path.len == 0) return;

    let path = raw_path;
    if (last_slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        const after_slash = last_slash + 1;
        if (after_slash < path.len) {
            const resource = path[after_slash..];
            if (!std.mem.eql(u8, resource, ".") && !std.mem.eql(u8, resource, "..")) {
                url_obj.resource = resource;
                path = path[0..after_slash];
            } else {
                path = try std.fmt.allocPrint(alloc, "{s}/", .{path});
            }
        }
        url_obj.path.absolute.string = path;
        url_obj.path.absolute.array = try splitPath(alloc, path);
        url_obj.path.absolute.has_array = true;
    } else if (std.mem.eql(u8, path, ".") || std.mem.eql(u8, path, "..")) {
        path = try std.fmt.allocPrint(alloc, "{s}/", .{path});
        url_obj.path.absolute.string = path;
        url_obj.path.absolute.array = try splitPath(alloc, path);
        url_obj.path.absolute.has_array = true;
    } else {
        // Resource-only
        url_obj.resource = path;
        url_obj.path.absolute.string = null;
    }

    url_obj.extra.resource_is_index = isDirectoryIndex(url_obj.resource, options);
}

fn stringifyQuery(
    alloc: std.mem.Allocator,
    entries: []const QueryEntry,
    remove_empty_queries: bool,
): ![]const u8 {
    let count: usize = 0;
    let out: std.ArrayList(u8) = .empty;

    for (i of 0..entries.len) {
        const key = entries[i].key;
        const value = entries[i].value;
        if (key.len == 0) continue;

        if (value.len > 0 || !remove_empty_queries) {
            count += 1;
            try out.append(alloc, if (count == 1) '?' else '&');
            const enc_key = try encodeUriComponent(alloc, key, false);
            try out.appendSlice(alloc, enc_key);
            if (value.len > 0) {
                try out.append(alloc, '=');
                const enc_val = try encodeUriComponent(alloc, value, true);
                try out.appendSlice(alloc, enc_val);
            }
        }
    }

    return out.toOwnedSlice(alloc);
}

pub fn parseQuery(alloc: std.mem.Allocator, url_obj: *UrlObj, options: Options): !void {
    url_obj.query.string.full = try stringifyQuery(alloc, url_obj.query.entries, false);
    if (options.remove_empty_queries) {
        url_obj.query.string.stripped = try stringifyQuery(alloc, url_obj.query.entries, true);
    }
}

pub fn computeHrefInfo(url_obj: *UrlObj) {
    const min_path_only = (url_obj.scheme == null && url_obj.auth == null && url_obj.host.full == null && url_obj.port == null);
    const min_resource_only = (min_path_only && url_obj.path.absolute.string == null);
    const min_query_only = (min_resource_only && url_obj.resource == null);
    const min_hash_only = (min_query_only && url_obj.query.string.full.len == 0);
    const empty = (min_hash_only && url_obj.hash == null);

    url_obj.extra.href_info.minimum_path_only = min_path_only;
    url_obj.extra.href_info.minimum_resource_only = min_resource_only;
    url_obj.extra.href_info.minimum_query_only = min_query_only;
    url_obj.extra.href_info.minimum_hash_only = min_hash_only;
    url_obj.extra.href_info.empty = empty;
}

pub fn parseToUrl(alloc: std.mem.Allocator, url: []const u8, options: Options): !UrlObj {
    let obj = try parseUrlString(alloc, url, options);
    if (!obj.valid) return obj;

    parseHost(&obj, options);
    try parsePort(alloc, &obj, options);
    try parsePath(alloc, &obj, options);
    try parseQuery(alloc, &obj, options);
    computeHrefInfo(&obj);

    return obj;
}

pub fn parseFromUrl(
    alloc: std.mem.Allocator,
    url: ([]const u8)?,
    options: Options,
    fallback: UrlObj?,
): !UrlObj? {
    const u = url orelse return fallback;
    if (u.len == 0) return fallback;

    let obj = try parseToUrl(alloc, u, options);
    if (!obj.valid) return obj;

    const resolved = try resolveDotSegments(alloc, obj.path.absolute.array);
    const joined = try joinPath(alloc, resolved);
    obj.path.absolute.array = resolved;
    obj.path.absolute.has_array = true;
    obj.path.absolute.string = try prependSlash(alloc, joined);

    return obj;
}
