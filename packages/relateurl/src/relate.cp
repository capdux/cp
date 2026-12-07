// Relation detection, absolutization, and relativization (1:1 port of lib/relate/*.js)
const std = @import("std");
import { Options } from "./options.cp";
import { UrlObj } from "./types.cp";
import { joinPath, resolveDotSegments, concatPaths, prependSlash } from "./util_path.cp";

fn optStrEq(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (av := a) {
        if (bv := b) {
            return std.mem.eql(u8, av, bv);
        }
        return false;
    }
    return b == null;
}

pub fn findRelationUpToPath(url_obj: *UrlObj, site_url_obj: UrlObj, options: Options) {
    const path_only = url_obj.extra.href_info.minimum_path_only;

    const minimum_scheme = (optStrEq(url_obj.scheme, site_url_obj.scheme) || url_obj.scheme == null);
    const minimum_auth = minimum_scheme && (optStrEq(url_obj.auth, site_url_obj.auth) || options.remove_auth || path_only);

    const url_host = if (options.ignore_www) url_obj.host.stripped else url_obj.host.full;
    const site_host = if (options.ignore_www) site_url_obj.host.stripped else site_url_obj.host.full;
    const minimum_host = minimum_auth && (optStrEq(url_host, site_host) || path_only);

    const minimum_port = minimum_host && (optStrEq(url_obj.port, site_url_obj.port) || path_only);

    url_obj.extra.relation.minimum_scheme = minimum_scheme;
    url_obj.extra.relation.minimum_auth = minimum_auth;
    url_obj.extra.relation.minimum_host = minimum_host;
    url_obj.extra.relation.minimum_port = minimum_port;

    url_obj.extra.relation.maximum_scheme = !minimum_scheme || (minimum_scheme && !minimum_auth);
    url_obj.extra.relation.maximum_auth = !minimum_scheme || (minimum_scheme && !minimum_host);
    url_obj.extra.relation.maximum_host = !minimum_scheme || (minimum_scheme && !minimum_port);
}

pub fn findRelationPathOn(url_obj: *UrlObj, site_url_obj: UrlObj, options: Options) {
    const query_only = url_obj.extra.href_info.minimum_query_only;
    const hash_only = url_obj.extra.href_info.minimum_hash_only;
    const empty = url_obj.extra.href_info.empty;

    const minimum_port = url_obj.extra.relation.minimum_port;
    const minimum_scheme = url_obj.extra.relation.minimum_scheme;

    const minimum_path = minimum_port && optStrEq(url_obj.path.absolute.string, site_url_obj.path.absolute.string);

    const matching_resource =
        (optStrEq(url_obj.resource, site_url_obj.resource) || (url_obj.resource == null && site_url_obj.extra.resource_is_index)) ||
        (options.remove_directory_indexes && url_obj.extra.resource_is_index && site_url_obj.resource == null);
    const minimum_resource = minimum_path && (matching_resource || query_only || hash_only || empty);

    const url_query = if (options.remove_empty_queries) url_obj.query.string.stripped else url_obj.query.string.full;
    const site_url_query = if (options.remove_empty_queries) site_url_obj.query.string.stripped else site_url_obj.query.string.full;
    const minimum_query =
        (minimum_resource && url_query.len > 0 && std.mem.eql(u8, url_query, site_url_query)) ||
        ((hash_only || empty) && !url_obj.extra.href_info.separator_only_query);

    const minimum_hash = minimum_query && optStrEq(url_obj.hash, site_url_obj.hash);

    url_obj.extra.relation.minimum_path = minimum_path;
    url_obj.extra.relation.minimum_resource = minimum_resource;
    url_obj.extra.relation.minimum_query = minimum_query;
    url_obj.extra.relation.minimum_hash = minimum_hash;

    url_obj.extra.relation.maximum_port = !minimum_scheme || (minimum_scheme && !minimum_path);
    url_obj.extra.relation.maximum_path = !minimum_scheme || (minimum_scheme && !minimum_resource);
    url_obj.extra.relation.maximum_resource = !minimum_scheme || (minimum_scheme && !minimum_query);
    url_obj.extra.relation.maximum_query = !minimum_scheme || (minimum_scheme && !minimum_hash);
    url_obj.extra.relation.maximum_hash = !minimum_scheme || (minimum_scheme && !minimum_hash);

    url_obj.extra.relation.overrides_query =
        minimum_path && url_obj.extra.relation.maximum_resource && !minimum_query && site_url_query.len > 0;
}

fn copyPath(alloc: std.mem.Allocator, url_obj: *UrlObj, site_url_obj: UrlObj): !void {
    if (url_obj.extra.relation.maximum_host || !url_obj.extra.href_info.minimum_resource_only) {
        let path_array = url_obj.path.absolute.array;
        let path_string: []const u8 = "/";

        if (url_obj.path.absolute.has_array) {
            const abs_str = url_obj.path.absolute.string orelse "";
            if (url_obj.extra.href_info.minimum_path_only && !std.mem.startsWith(u8, abs_str, "/")) {
                path_array = try concatPaths(alloc, site_url_obj.path.absolute.array, path_array);
            }
            path_array = try resolveDotSegments(alloc, path_array);
            const joined = try joinPath(alloc, path_array);
            path_string = try prependSlash(alloc, joined);
        } else {
            path_array = path_array[0..0];
        }

        url_obj.path.absolute.array = path_array;
        url_obj.path.absolute.has_array = true;
        url_obj.path.absolute.string = path_string;
    } else {
        url_obj.path = site_url_obj.path;
    }
}

fn copyPort(url_obj: *UrlObj, site_url_obj: UrlObj) {
    url_obj.port = site_url_obj.port;
    url_obj.extra.port_is_default = site_url_obj.extra.port_is_default;
}

fn copyResource(url_obj: *UrlObj, site_url_obj: UrlObj) {
    url_obj.resource = site_url_obj.resource;
    url_obj.extra.resource_is_index = site_url_obj.extra.resource_is_index;
}

pub fn absolutize(alloc: std.mem.Allocator, url_obj: *UrlObj, site_url_obj: UrlObj, options: Options): !void {
    findRelationUpToPath(url_obj, site_url_obj, options);

    if (url_obj.extra.relation.minimum_scheme) { url_obj.scheme = site_url_obj.scheme; }
    if (url_obj.extra.relation.minimum_auth) { url_obj.auth = site_url_obj.auth; }
    if (url_obj.extra.relation.minimum_host) { url_obj.host = site_url_obj.host; }
    if (url_obj.extra.relation.minimum_port) { copyPort(url_obj, site_url_obj); }
    if (url_obj.extra.relation.minimum_scheme) { try copyPath(alloc, url_obj, site_url_obj); }

    findRelationPathOn(url_obj, site_url_obj, options);

    if (url_obj.extra.relation.minimum_resource) { copyResource(url_obj, site_url_obj); }
    if (url_obj.extra.relation.minimum_query) { url_obj.query = site_url_obj.query; }
    if (url_obj.extra.relation.minimum_hash) { url_obj.hash = site_url_obj.hash; }
}

fn relatePath(
    alloc: std.mem.Allocator,
    absolute_path: []const []const u8,
    site_absolute_path: []const []const u8,
): ![]const []const u8 {
    let relative_path: std.ArrayList([]const u8) = .empty;
    let related = true;
    let parent_index: isize = -1;

    for (i of 0..site_absolute_path.len) {
        if (related) {
            if (i >= absolute_path.len || !std.mem.eql(u8, absolute_path[i], site_absolute_path[i])) {
                related = false;
            } else {
                parent_index = @as(isize, @intCast(i));
            }
        }
        if (!related) {
            try relative_path.append(alloc, "..");
        }
    }

    for (i of 0..absolute_path.len) {
        if (@as(isize, @intCast(i)) > parent_index) {
            try relative_path.append(alloc, absolute_path[i]);
        }
    }

    return relative_path.toOwnedSlice(alloc);
}

pub fn relativize(alloc: std.mem.Allocator, url_obj: *UrlObj, site_url_obj: UrlObj): !void {
    if (url_obj.extra.relation.minimum_scheme) {
        const path_array = try relatePath(alloc, url_obj.path.absolute.array, site_url_obj.path.absolute.array);
        url_obj.path.relative.array = path_array;
        url_obj.path.relative.has_array = true;
        url_obj.path.relative.string = try joinPath(alloc, path_array);
    }
}

pub fn relateUrlObj(alloc: std.mem.Allocator, site_url_obj: UrlObj, url_obj: *UrlObj, options: Options): !void {
    try absolutize(alloc, url_obj, site_url_obj, options);
    try relativize(alloc, url_obj, site_url_obj);
}
