// URL formatting from related UrlObj (1:1 port of lib/format.js)
const std = @import("std");
import { Options } from "./options.cp";
import { UrlObj } from "./types.cp";

fn getQuery(url_obj: UrlObj, options: Options): []const u8 {
    const strip_query = options.remove_empty_queries && url_obj.extra.relation.minimum_port;
    return if (strip_query) url_obj.query.string.stripped else url_obj.query.string.full;
}

fn showQuery(url_obj: UrlObj, options: Options): bool {
    return !url_obj.extra.relation.minimum_query || options.output == .absolute || options.output == .root_relative;
}

fn showResource(url_obj: UrlObj, options: Options): bool {
    const remove_index = options.remove_directory_indexes && url_obj.extra.resource_is_index;
    const remove_matching_resource =
        url_obj.extra.relation.minimum_resource && options.output != .absolute && options.output != .root_relative;
    return url_obj.resource != null && !remove_matching_resource && !remove_index;
}

fn appendScheme(out: *std.ArrayList(u8), alloc: std.mem.Allocator, url_obj: UrlObj, options: Options): !void {
    if (url_obj.extra.relation.maximum_host || options.output == .absolute) {
        if (!url_obj.extra.relation.minimum_scheme || !options.scheme_relative || options.output == .absolute) {
            if (scheme := url_obj.scheme) {
                try out.appendSlice(alloc, scheme);
            }
            try out.appendSlice(alloc, "://");
        } else {
            try out.appendSlice(alloc, "//");
        }
    }
}

fn appendAuth(out: *std.ArrayList(u8), alloc: std.mem.Allocator, url_obj: UrlObj, options: Options): !void {
    if (auth := url_obj.auth) {
        if (!options.remove_auth && (url_obj.extra.relation.maximum_host || options.output == .absolute)) {
            try out.appendSlice(alloc, auth);
            try out.append(alloc, '@');
        }
    }
}

fn appendHost(out: *std.ArrayList(u8), alloc: std.mem.Allocator, url_obj: UrlObj, options: Options): !void {
    if (host := url_obj.host.full) {
        if (url_obj.extra.relation.maximum_auth || options.output == .absolute) {
            try out.appendSlice(alloc, host);
        }
    }
}

fn appendPort(out: *std.ArrayList(u8), alloc: std.mem.Allocator, url_obj: UrlObj): !void {
    if (port := url_obj.port) {
        if (!url_obj.extra.port_is_default && url_obj.extra.relation.maximum_host) {
            try out.append(alloc, ':');
            try out.appendSlice(alloc, port);
        }
    }
}

fn formatPathSlice(url_obj: UrlObj, options: Options): []const u8 {
    let str: []const u8 = "";
    const absolute_path = url_obj.path.absolute.string orelse "";
    const relative_path = url_obj.path.relative.string orelse "";
    const resource = showResource(url_obj, options);

    if (url_obj.extra.relation.maximum_host || options.output == .absolute || options.output == .root_relative) {
        str = absolute_path;
    } else if ((relative_path.len <= absolute_path.len && options.output == .shortest) || options.output == .path_relative) {
        str = relative_path;
        if (str.len == 0) {
            const has_query = showQuery(url_obj, options) && getQuery(url_obj, options).len > 0;
            if (url_obj.extra.relation.maximum_path && !resource) {
                str = "./";
            } else if (url_obj.extra.relation.overrides_query && !resource && !has_query) {
                str = "./";
            }
        }
    } else {
        str = absolute_path;
    }

    if (std.mem.eql(u8, str, "/") && !resource && options.remove_root_trailing_slash && (!url_obj.extra.relation.minimum_port || options.output == .absolute)) {
        str = "";
    }

    return str;
}

fn formatResourceSlice(url_obj: UrlObj, options: Options): []const u8 {
    if (!showResource(url_obj, options)) return "";
    return url_obj.resource orelse "";
}

fn formatQuerySlice(url_obj: UrlObj, options: Options): []const u8 {
    return if (showQuery(url_obj, options)) getQuery(url_obj, options) else "";
}

fn formatHashSlice(url_obj: UrlObj): []const u8 {
    return url_obj.hash orelse "";
}

pub fn formatUrl(alloc: std.mem.Allocator, url_obj: UrlObj, options: Options): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    try appendScheme(&out, alloc, url_obj, options);
    try appendAuth(&out, alloc, url_obj, options);
    try appendHost(&out, alloc, url_obj, options);
    try appendPort(&out, alloc, url_obj);
    try out.appendSlice(alloc, formatPathSlice(url_obj, options));
    try out.appendSlice(alloc, formatResourceSlice(url_obj, options));
    try out.appendSlice(alloc, formatQuerySlice(url_obj, options));
    try out.appendSlice(alloc, formatHashSlice(url_obj));

    return out.toOwnedSlice(alloc);
}
