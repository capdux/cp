// Source: npm/loader-runner@4.3.2 (https://github.com/webpack/loader-runner, MIT) | Upstream LOC: 629 -> CP LOC: 677 (107.6%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { exists as fsExists, readFileSync as fsReadFile } from "cap:fs";
export { LoaderLoadingError } from "./loaderLoadingError.cp";
export {
    LoaderValueKind,
    LoaderValue,
    LoaderExecResult,
    NormalLoaderFn,
    PitchLoaderFn,
    LoaderModule,
    LoaderObject,
    LoaderRegistry,
    handleResult,
    loadLoader,
} from "./loadLoader.cp";
import { LoaderLoadingError } from "./loaderLoadingError.cp";
import {
    LoaderValueKind,
    LoaderValue,
    LoaderExecResult,
    LoaderObject,
    LoaderRegistry,
    loadLoader,
} from "./loadLoader.cp";

const UTF8_BOM_0: u8 = 0xef;
const UTF8_BOM_1: u8 = 0xbb;
const UTF8_BOM_2: u8 = 0xbf;

/// Strip UTF-8 BOM (EF BB BF) from a buffer when converting to string.
pub fn utf8BufferToString(buf: []const u8): []const u8 {
    if (buf.len >= 3 && buf[0] == UTF8_BOM_0 && buf[1] == UTF8_BOM_1 && buf[2] == UTF8_BOM_2) {
        return buf[3..];
    }
    return buf;
}

/// Escape `#` characters with a preceding `\0` byte.
pub fn escapeHash(allocator: std.mem.Allocator, str: []const u8): !([]u8) {
    if (std.mem.indexOfScalar(u8, str, '#') == null) {
        return try unsafe { allocator.dupe(u8, str) };
    }
    let out = OwnedBytes.init(allocator);
    for (c of str) {
        if (c == '#') {
            try out.appendByte(0);
        }
        try out.appendByte(c);
    }
    return try out.toOwnedSlice();
}

pub struct ParsedIdentifier {
    pub path: []u8,
    pub query: []u8,
    pub fragment: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.query); }
        unsafe { allocator.free(_.fragment); }
    }
}

/// Parse a webpack resource/loader identifier into (path, query, fragment), supporting `\0`-escapes.
pub fn parseIdentifier(allocator: std.mem.Allocator, identifier: []const u8): !ParsedIdentifier {
    if (std.mem.indexOfScalar(u8, identifier, 0) == null) {
        const query_start = std.mem.indexOfScalar(u8, identifier, '?');
        const frag_start = std.mem.indexOfScalar(u8, identifier, '#');

        if (frag_start == null) {
            if (q := query_start) {
                return ParsedIdentifier{
                    path: try unsafe { allocator.dupe(u8, identifier[0..q]) },
                    query: try unsafe { allocator.dupe(u8, identifier[q..]) },
                    fragment: try unsafe { allocator.dupe(u8, "") },
                };
            }
            return ParsedIdentifier{
                path: try unsafe { allocator.dupe(u8, identifier) },
                query: try unsafe { allocator.dupe(u8, "") },
                fragment: try unsafe { allocator.dupe(u8, "") },
            };
        }

        const f = frag_start.?;
        if (query_start == null || f < query_start.?) {
            return ParsedIdentifier{
                path: try unsafe { allocator.dupe(u8, identifier[0..f]) },
                query: try unsafe { allocator.dupe(u8, "") },
                fragment: try unsafe { allocator.dupe(u8, identifier[f..]) },
            };
        }
        const q = query_start.?;
        return ParsedIdentifier{
            path: try unsafe { allocator.dupe(u8, identifier[0..q]) },
            query: try unsafe { allocator.dupe(u8, identifier[q..f]) },
            fragment: try unsafe { allocator.dupe(u8, identifier[f..]) },
        };
    }

    // Slow path with \0 escaping: state 0 = path, 1 = query, 2 = fragment
    let path_buf = OwnedBytes.init(allocator);
    let query_buf = OwnedBytes.init(allocator);
    let frag_buf = OwnedBytes.init(allocator);

    let state: u8 = 0;
    let i: usize = 0;
    while (i < identifier.len) : (i += 1) {
        const c = identifier[i];
        if (state == 0) {
            if (c == 0 && i + 1 < identifier.len) {
                i += 1;
                try path_buf.appendByte(identifier[i]);
            } else if (c == '?') {
                state = 1;
                try query_buf.appendByte(c);
            } else if (c == '#') {
                state = 2;
                try frag_buf.appendByte(c);
            } else {
                try path_buf.appendByte(c);
            }
        } else if (state == 1) {
            if (c == 0 && i + 1 < identifier.len) {
                i += 1;
                try query_buf.appendByte(identifier[i]);
            } else if (c == '#') {
                state = 2;
                try frag_buf.appendByte(c);
            } else {
                try query_buf.appendByte(c);
            }
        } else {
            try frag_buf.appendByte(c);
        }
    }

    return ParsedIdentifier{
        path: try path_buf.toOwnedSlice(),
        query: try query_buf.toOwnedSlice(),
        fragment: try frag_buf.toOwnedSlice(),
    };
}

/// Compute dirname matching webpack loader-runner semantics for both `/` and `\`.
pub fn dirname(path: []const u8): []const u8 {
    if (std.mem.eql(u8, path, "/")) return "/";
    const i_opt = std.mem.lastIndexOfScalar(u8, path, '/');
    const j_opt = std.mem.lastIndexOfScalar(u8, path, '\\');
    const i2_opt = std.mem.indexOfScalar(u8, path, '/');
    const j2_opt = std.mem.indexOfScalar(u8, path, '\\');

    const i: isize = if (v := i_opt) (v as isize) else -1;
    const j: isize = if (v := j_opt) (v as isize) else -1;
    const first_slash: isize = if (v := i2_opt) (v as isize) else -1;
    const first_bslash: isize = if (v := j2_opt) (v as isize) else -1;

    const idx = if (i > j) i else j;
    const idx2 = if (i > j) first_slash else first_bslash;
    if (idx < 0) return path;
    const uidx: usize = idx as usize;
    if (idx == idx2) return path[0 .. uidx + 1];
    return path[0..uidx];
}

/// Extract the directory context from a resource identifier string.
pub fn getContext(allocator: std.mem.Allocator, resource: []const u8): !([]u8) {
    let parsed = try parseIdentifier(allocator, resource);
    defer parsed.deinit(allocator);
    return try unsafe { allocator.dupe(u8, dirname(parsed.path)) };
}

pub struct LoaderSpec {
    pub request_str: ([]const u8)? = null,
    pub loader: ([]const u8)? = null,
    pub fragment: ([]const u8)? = null,
    pub loader_type: ([]const u8)? = null,
    pub options_str: ([]const u8)? = null,
    pub ident: ([]const u8)? = null,

    pub static fn fromString(req: []const u8): LoaderSpec {
        return LoaderSpec{ request_str: req };
    }
}

pub fn createLoaderObject(allocator: std.mem.Allocator, spec: LoaderSpec): !LoaderObject {
    let obj = LoaderObject.init(allocator);
    if (req := spec.request_str) {
        let parsed = try parseIdentifier(allocator, req);
        obj.path = parsed.path;
        obj.query = parsed.query;
        obj.fragment = parsed.fragment;
        return obj;
    }
    const loader_path = spec.loader orelse return error.InvalidLoaderSpec;
    obj.path = try unsafe { allocator.dupe(u8, loader_path) };
    obj.fragment = try unsafe { allocator.dupe(u8, spec.fragment orelse "") };
    obj.loader_type = spec.loader_type;
    obj.options_json = spec.options_str;
    obj.ident = spec.ident;

    if (spec.options_str == null) {
        obj.query = try unsafe { allocator.dupe(u8, "") };
    } else if (ident_val := spec.ident) {
        obj.query = try std.fmt.allocPrint(allocator, "??{s}", .{ident_val});
    } else {
        obj.query = try std.fmt.allocPrint(allocator, "?{s}", .{spec.options_str.?});
    }
    return obj;
}

pub fn formatLoaderRequest(allocator: std.mem.Allocator, obj: *const LoaderObject): !([]u8) {
    const ep = try escapeHash(allocator, obj.path);
    defer { unsafe { allocator.free(ep); } }
    const eq = try escapeHash(allocator, obj.query);
    defer { unsafe { allocator.free(eq); } }
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ ep, eq, obj.fragment });
}

pub fn convertArgs(val: *LoaderValue, raw: bool) {
    if (!raw && val.kind == .Buffer) {
        val.bytes = utf8BufferToString(val.bytes);
        val.kind = .String;
    } else if (raw && val.kind == .String) {
        val.kind = .Buffer;
    }
}

pub struct LoaderContext {
    pub allocator: std.mem.Allocator,
    pub context: ([]const u8)? = null,
    pub loaderIndex: isize = 0,
    pub loaders: []LoaderObject = [],
    pub resourcePath: []const u8 = "",
    pub resourceQuery: []const u8 = "",
    pub resourceFragment: []const u8 = "",
    pub requestCacheable: bool = true,
    pub fileDependencies: std.ArrayList([]const u8),
    pub contextDependencies: std.ArrayList([]const u8),
    pub missingDependencies: std.ArrayList([]const u8),

    pub static fn init(allocator: std.mem.Allocator): LoaderContext {
        return LoaderContext{
            allocator: allocator,
            fileDependencies: std.ArrayList([]const u8).empty,
            contextDependencies: std.ArrayList([]const u8).empty,
            missingDependencies: std.ArrayList([]const u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.fileDependencies.deinit(_.allocator);
        _.contextDependencies.deinit(_.allocator);
        _.missingDependencies.deinit(_.allocator);
    }

    pub fn cacheable(*_, flag: bool) {
        if (!flag) _.requestCacheable = false;
    }

    pub fn addDependency(*_, file: []const u8) {
        _.fileDependencies.append(_.allocator, file) catch {};
    }

    pub fn dependency(*_, file: []const u8) {
        _.addDependency(file);
    }

    pub fn addContextDependency(*_, ctx: []const u8) {
        _.contextDependencies.append(_.allocator, ctx) catch {};
    }

    pub fn addMissingDependency(*_, ctx: []const u8) {
        _.missingDependencies.append(_.allocator, ctx) catch {};
    }

    pub fn getDependencies(): []const []const u8 {
        return _.fileDependencies.items;
    }

    pub fn getContextDependencies(): []const []const u8 {
        return _.contextDependencies.items;
    }

    pub fn getMissingDependencies(): []const []const u8 {
        return _.missingDependencies.items;
    }

    pub fn clearDependencies(*_) {
        _.fileDependencies.clearRetainingCapacity();
        _.contextDependencies.clearRetainingCapacity();
        _.missingDependencies.clearRetainingCapacity();
        _.requestCacheable = true;
    }

    pub fn getResource(allocator: std.mem.Allocator): !([]u8) {
        const ep = try escapeHash(allocator, _.resourcePath);
        defer { unsafe { allocator.free(ep); } }
        const eq = try escapeHash(allocator, _.resourceQuery);
        defer { unsafe { allocator.free(eq); } }
        return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ ep, eq, _.resourceFragment });
    }

    pub fn getRequest(allocator: std.mem.Allocator): !([]u8) {
        const res = try _.getResource(allocator);
        defer { unsafe { allocator.free(res); } }
        return try joinRequests(allocator, _.loaders, 0, _.loaders.len, res);
    }

    pub fn getRemainingRequest(allocator: std.mem.Allocator): !([]u8) {
        const res = try _.getResource(allocator);
        defer { unsafe { allocator.free(res); } }
        const start: usize = if (_.loaderIndex + 1 < 0) 0 else ((_.loaderIndex + 1) as usize);
        return try joinRequests(allocator, _.loaders, start, _.loaders.len, res);
    }

    pub fn getCurrentRequest(allocator: std.mem.Allocator): !([]u8) {
        const res = try _.getResource(allocator);
        defer { unsafe { allocator.free(res); } }
        const start: usize = if (_.loaderIndex < 0) 0 else (_.loaderIndex as usize);
        return try joinRequests(allocator, _.loaders, start, _.loaders.len, res);
    }

    pub fn getPreviousRequest(allocator: std.mem.Allocator): !([]u8) {
        if (_.loaderIndex <= 0) return try unsafe { allocator.dupe(u8, "") };
        const end: usize = _.loaderIndex as usize;
        let out = OwnedBytes.init(allocator);
        for (i of 0..end) {
            if (i > 0) try out.appendByte('!');
            const req = try formatLoaderRequest(allocator, &_.loaders[i]);
            defer { unsafe { allocator.free(req); } }
            try out.appendSlice(req);
        }
        return try out.toOwnedSlice();
    }

    pub fn getQuery(): []const u8 {
        if (_.loaderIndex < 0) return "";
        const idx: usize = _.loaderIndex as usize;
        if (idx >= _.loaders.len) return "";
        return _.loaders[idx].query;
    }
}

fn joinRequests(
    allocator: std.mem.Allocator,
    loaders: []const LoaderObject,
    start: usize,
    end: usize,
    resource: []const u8,
): !([]u8) {
    let out = OwnedBytes.init(allocator);
    let i: usize = start;
    while (i < end) : (i += 1) {
        const req = try formatLoaderRequest(allocator, &loaders[i]);
        defer { unsafe { allocator.free(req); } }
        try out.appendSlice(req);
        try out.appendByte('!');
    }
    try out.appendSlice(resource);
    return try out.toOwnedSlice();
}

pub type ReadResourceFn = fn([]const u8): ([]const u8)?;

pub struct RunLoadersOptions {
    pub resource: []const u8 = "",
    pub loaders: []const LoaderSpec = [],
    pub registry: *const LoaderRegistry,
    pub readResource: ReadResourceFn? = null,
}

pub struct RunLoadersResult {
    pub result: LoaderValue = LoaderValue.none(),
    pub resourceBuffer: ([]const u8)? = null,
    pub cacheable: bool = true,
    pub fileDependencies: std.ArrayList([]const u8),
    pub contextDependencies: std.ArrayList([]const u8),
    pub missingDependencies: std.ArrayList([]const u8),
    pub err_msg: ([]const u8)? = null,
    pub allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        _.fileDependencies.deinit(_.allocator);
        _.contextDependencies.deinit(_.allocator);
        _.missingDependencies.deinit(_.allocator);
    }
}

fn iterateNormalLoaders(ctx: *LoaderContext, initial: LoaderValue): LoaderExecResult {
    let current = initial;
    while (ctx.loaderIndex >= 0) {
        const idx: usize = ctx.loaderIndex as usize;
        let obj = &ctx.loaders[idx];
        if (obj.normalExecuted) {
            ctx.loaderIndex -= 1;
            continue;
        }
        obj.normalExecuted = true;
        if (fn_normal := obj.normal) {
            convertArgs(&current, obj.raw);
            const exec_res = fn_normal(ctx, current);
            if (exec_res.err_msg != null) return exec_res;
            current = exec_res.value;
        }
        ctx.loaderIndex -= 1;
    }
    return LoaderExecResult{ value: current, has_value: true };
}

fn defaultReadResource(path: []const u8): ([]const u8)? {
    if (!fsExists(path)) return null;
    return fsReadFile(path);
}

/// Execute the webpack loader pipeline (pitching -> resource read -> normal execution).
pub fn runLoaders(allocator: std.mem.Allocator, options: RunLoadersOptions): !RunLoadersResult {
    let parsed = try parseIdentifier(allocator, options.resource);
    defer parsed.deinit(allocator);

    let ctx = LoaderContext.init(allocator);
    defer ctx.deinit();

    let loader_objs = try unsafe { allocator.alloc(LoaderObject, options.loaders.len) };
    defer {
        for (i of 0..loader_objs.len) {
            unsafe { allocator.free(loader_objs[i].path); }
            unsafe { allocator.free(loader_objs[i].query); }
            unsafe { allocator.free(loader_objs[i].fragment); }
            loader_objs[i].deinit();
        }
        unsafe { allocator.free(loader_objs); }
    }
    for (i of 0..options.loaders.len) {
        loader_objs[i] = try createLoaderObject(allocator, options.loaders[i]);
    }

    ctx.loaders = loader_objs;
    ctx.resourcePath = parsed.path;
    ctx.resourceQuery = parsed.query;
    ctx.resourceFragment = parsed.fragment;
    ctx.context = if (parsed.path.len > 0) dirname(parsed.path) else null;
    ctx.loaderIndex = 0;

    let pitched_value: LoaderValue? = null;
    let err_out: ([]const u8)? = null;

    // 1. Pitching phase (left to right)
    while (ctx.loaderIndex < (ctx.loaders.len as isize)) {
        const idx: usize = ctx.loaderIndex as usize;
        let obj = &ctx.loaders[idx];
        if (obj.pitchExecuted) {
            ctx.loaderIndex += 1;
            continue;
        }
        if (load_err := loadLoader(obj, options.registry)) {
            ctx.cacheable(false);
            err_out = load_err.msg;
            break;
        }
        obj.pitchExecuted = true;
        if (fn_pitch := obj.pitch) {
            const rem = try ctx.getRemainingRequest(allocator);
            defer { unsafe { allocator.free(rem); } }
            const prev = try ctx.getPreviousRequest(allocator);
            defer { unsafe { allocator.free(prev); } }
            const pitch_res = fn_pitch(&ctx, rem, prev, &obj.data);
            if (pitch_res.err_msg != null) {
                err_out = pitch_res.err_msg;
                break;
            }
            if (pitch_res.has_value && !pitch_res.value.isNone()) {
                ctx.loaderIndex -= 1;
                pitched_value = pitch_res.value;
                break;
            }
        }
        ctx.loaderIndex += 1;
    }

    // 2. Resource processing & normal execution phase (right to left)
    let final_val = LoaderValue.none();
    let res_buf: ([]const u8)? = null;

    if (err_out == null) {
        if (pv := pitched_value) {
            const norm = iterateNormalLoaders(&ctx, pv);
            if (norm.err_msg != null) err_out = norm.err_msg else final_val = norm.value;
        } else {
            ctx.loaderIndex = (ctx.loaders.len as isize) - 1;
            let initial = LoaderValue.none();
            if (ctx.resourcePath.len > 0) {
                ctx.addDependency(ctx.resourcePath);
                const reader = options.readResource orelse defaultReadResource;
                if (raw_bytes := reader(ctx.resourcePath)) {
                    res_buf = raw_bytes;
                    initial = LoaderValue.fromBuffer(raw_bytes);
                } else {
                    err_out = "ResourceNotFound";
                }
            }
            if (err_out == null) {
                const norm = iterateNormalLoaders(&ctx, initial);
                if (norm.err_msg != null) err_out = norm.err_msg else final_val = norm.value;
            }
        }
    }

    let out = RunLoadersResult{
        result: final_val,
        resourceBuffer: res_buf,
        cacheable: ctx.requestCacheable,
        fileDependencies: std.ArrayList([]const u8).empty,
        contextDependencies: std.ArrayList([]const u8).empty,
        missingDependencies: std.ArrayList([]const u8).empty,
        err_msg: err_out,
        allocator: allocator,
    };
    try out.fileDependencies.appendSlice(allocator, ctx.fileDependencies.items);
    try out.contextDependencies.appendSlice(allocator, ctx.contextDependencies.items);
    try out.missingDependencies.appendSlice(allocator, ctx.missingDependencies.items);
    return out;
}
