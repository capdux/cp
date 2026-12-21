// Source: npm/relateurl@0.2.7 (https://github.com/stevenvachon/relateurl, MIT) | Upstream LOC: 1161 -> CP LOC: 1078 (92.9%)
const std = @import("std");

export {
    Output,
    ABSOLUTE,
    PATH_RELATIVE,
    ROOT_RELATIVE,
    SHORTEST,
    parseOutput,
    outputToString,
} from "./constants.cp";

export {
    RelateError,
    PortEntry,
    HostInfo,
    PathSegment,
    PathInfo,
    QueryEntry,
    QueryStrings,
    QueryInfo,
    HrefInfo,
    RelationInfo,
    ExtraInfo,
    UrlObj,
} from "./types.cp";

export {
    DEFAULT_PORTS,
    DEFAULT_DIRECTORY_INDEXES,
    DEFAULT_REJECTED_SCHEMES,
    Options,
    OptionsPatch,
    mergeOptions,
} from "./options.cp";

import { RelateError, UrlObj } from "./types.cp";
import { Options, OptionsPatch, mergeOptions } from "./options.cp";
import { parseFromUrl, parseToUrl } from "./parse_parts.cp";
import { relateUrlObj } from "./relate.cp";
import { formatUrl } from "./format.cp";

pub struct RelateUrl {
    arena: std.heap.ArenaAllocator,
    pub options: Options,
    pub from: UrlObj?,

    /// Create a reusable `RelateUrl` instance with a base `from` URL and default options.
    pub static fn init(
        alloc: std.mem.Allocator,
        from_url: ([]const u8)?,
        options_patch: OptionsPatch?,
    ): !RelateUrl {
        let arena = std.heap.ArenaAllocator.init(alloc);
        errdefer arena.deinit();
        const a = arena.allocator();

        const opts = mergeOptions(a, options_patch, Options {}) catch return RelateError.OutOfMemory;
        const from_copy: ([]const u8)? = if (f := from_url) try a.dupe(u8, f) else null;
        const parsed_from = try parseFromUrl(a, from_copy, opts, null);

        return RelateUrl {
            arena: arena,
            options: opts,
            from: parsed_from,
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    /// Relate `to_url` against the instance's `from` URL (or `options.site`).
    pub fn relate(
        alloc: std.mem.Allocator,
        to_url: []const u8,
        options_patch: OptionsPatch?,
    ): RelateError![]u8 {
        return _.relateFrom(alloc, null, to_url, options_patch);
    }

    /// Relate `to_url` against an explicit `from_url` (falling back to `options.site` and `_.from`).
    pub fn relateFrom(
        alloc: std.mem.Allocator,
        from_url: ([]const u8)?,
        to_url: []const u8,
        options_patch: OptionsPatch?,
    ): RelateError![]u8 {
        let work = std.heap.ArenaAllocator.init(alloc);
        defer work.deinit();
        const wa = work.allocator();

        const opts = mergeOptions(wa, options_patch, _.options) catch return RelateError.OutOfMemory;
        const eff_from_str = from_url orelse opts.site;
        const from_obj_opt = parseFromUrl(wa, eff_from_str, opts, _.from) catch return RelateError.OutOfMemory;

        const from_obj = from_obj_opt orelse return RelateError.FromNotDefined;
        if (from_obj.href.len == 0) {
            return RelateError.FromNotDefined;
        }
        if (from_obj.extra.href_info.minimum_path_only) {
            return RelateError.FromNotAbsolute;
        }

        let to_obj = parseToUrl(wa, to_url, opts) catch return RelateError.OutOfMemory;
        if (!to_obj.valid) {
            return unsafe { alloc.dupe(u8, to_obj.href) } catch return RelateError.OutOfMemory;
        }

        relateUrlObj(wa, from_obj, &to_obj, opts) catch return RelateError.OutOfMemory;
        return formatUrl(alloc, to_obj, opts) catch return RelateError.OutOfMemory;
    }

    /// One-shot static helper matching `RelateUrl.relate(from, to, options)`.
    pub static fn relateOnce(
        alloc: std.mem.Allocator,
        from_url: []const u8,
        to_url: []const u8,
        options_patch: OptionsPatch?,
    ): RelateError![]u8 {
        let inst = RelateUrl.init(alloc, null, null) catch return RelateError.OutOfMemory;
        defer inst.deinit();
        return inst.relateFrom(alloc, from_url, to_url, options_patch);
    }
}

/// Top-level convenience function matching `RelateUrl.relate(from, to, options)`.
pub fn relate(
    alloc: std.mem.Allocator,
    from_url: []const u8,
    to_url: []const u8,
    options_patch: OptionsPatch?,
): RelateError![]u8 {
    return RelateUrl.relateOnce(alloc, from_url, to_url, options_patch);
}
