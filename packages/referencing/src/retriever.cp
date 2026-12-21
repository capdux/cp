// packages/referencing/src/retriever.cp
// External resource retrieval abstractions (`Retriever`, `DefaultRetriever`, `RetrieveFn`, `MapRetriever`).

const std = @import("std");
import { JsonValue, JSON } from "cap:json";
import { RefError } from "./error.cp";
import { trimTrailingHash } from "./uri.cp";

/// Result of attempting to retrieve an external JSON Schema resource by URI.
pub struct RetrieveResult {
    ok: bool = true,
    value: JsonValue = .{},
    err_msg: []const u8 = "",

    pub static fn success(val: JsonValue): RetrieveResult {
        return RetrieveResult{
            ok: true,
            value: val,
            err_msg: "",
        };
    }

    pub static fn failure(msg: []const u8): RetrieveResult {
        return RetrieveResult{
            ok: false,
            value: .{},
            err_msg: msg,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Stateless callback function type for retrieving external resources by URI.
pub type RetrieveFn = fn(std.mem.Allocator, []const u8) RetrieveResult;

/// Context-carrying callback function type (uses integer context handle, avoiding `anyopaque`).
pub type RetrieveCtxFn = fn(usize, std.mem.Allocator, []const u8) RetrieveResult;

/// A retriever that always fails, used as the default when external resource fetching is not configured.
pub struct DefaultRetriever {
    pub static fn init(): DefaultRetriever {
        return DefaultRetriever{};
    }

    pub fn retrieve(allocator: std.mem.Allocator, uri: []const u8): RetrieveResult {
        * = allocator;
        * = uri;
        return RetrieveResult.failure("Default retriever does not fetch resources");
    }
}

/// An in-memory map-backed retriever storing URI -> `JsonValue` or URI -> JSON text entries.
pub struct MapRetriever {
    allocator: std.mem.Allocator,
    values: std.StringHashMap(JsonValue),
    json_sources: std.StringHashMap([]const u8),

    pub static fn init(allocator: std.mem.Allocator): MapRetriever {
        return MapRetriever{
            allocator: allocator,
            values: std.StringHashMap(JsonValue).init(allocator),
            json_sources: std.StringHashMap([]const u8).init(allocator),
        };
    }

    pub fn deinit(*_) {
        let it1 = _.values.keyIterator();
        while (k := it1.next()) {
            unsafe { _.allocator.free(k.*); }
        }
        _.values.deinit();

        let it2 = _.json_sources.iterator();
        while (kv := it2.next()) {
            unsafe { _.allocator.free(kv.key_ptr.*); }
            unsafe { _.allocator.free(kv.value_ptr.*); }
        }
        _.json_sources.deinit();
    }

    pub fn insertValue(*_, uri: []const u8, val: JsonValue): void! {
        const clean = trimTrailingHash(uri);
        if (existing := _.values.getPtr(clean)) {
            existing.* = val;
            return;
        }
        const key = try unsafe { _.allocator.dupe(u8, clean) };
        errdefer { unsafe { _.allocator.free(key); } }
        try _.values.put(key, val);
    }

    pub fn insertJson(*_, uri: []const u8, json_src: []const u8): void! {
        const clean = trimTrailingHash(uri);
        const dup_src = try unsafe { _.allocator.dupe(u8, json_src) };
        errdefer { unsafe { _.allocator.free(dup_src); } }
        if (existing := _.json_sources.getPtr(clean)) {
            unsafe { _.allocator.free(existing.*); }
            existing.* = dup_src;
            return;
        }
        const key = try unsafe { _.allocator.dupe(u8, clean) };
        errdefer { unsafe { _.allocator.free(key); } }
        try _.json_sources.put(key, dup_src);
    }

    pub fn contains(uri: []const u8): bool {
        const clean = trimTrailingHash(uri);
        return _.values.contains(clean) || _.json_sources.contains(clean);
    }

    pub fn len(): usize {
        return _.values.count() + _.json_sources.count();
    }

    pub fn retrieve(allocator: std.mem.Allocator, uri: []const u8): RetrieveResult {
        const clean = trimTrailingHash(uri);
        if (val := _.values.get(clean)) {
            return RetrieveResult.success(val);
        }
        if (src := _.json_sources.get(clean)) {
            const parsed = JSON.parse(allocator, src) catch {
                return RetrieveResult.failure("Failed to parse JSON from MapRetriever");
            };
            return RetrieveResult.success(parsed);
        }
        return RetrieveResult.failure("Resource not found in MapRetriever");
    }
}

/// Discriminant for the unified `Retriever` implementation.
pub enum RetrieverKind {
    Default,
    Fn,
    CtxFn,
    Map,
}

/// Unified retriever supporting default (failing), function pointer, context function pointer,
/// or in-memory `MapRetriever`.
pub struct Retriever {
    kind: RetrieverKind = .Default,
    func: RetrieveFn? = null,
    ctx_func: RetrieveCtxFn? = null,
    ctx: usize = 0,
    map_ptr: (*const MapRetriever)? = null,

    pub static fn defaultRetriever(): Retriever {
        return Retriever{ kind: .Default };
    }

    pub static fn fromFn(f: RetrieveFn): Retriever {
        return Retriever{
            kind: .Fn,
            func: f,
        };
    }

    pub static fn fromCtxFn(ctx: usize, f: RetrieveCtxFn): Retriever {
        return Retriever{
            kind: .CtxFn,
            ctx_func: f,
            ctx: ctx,
        };
    }

    pub static fn fromMap(m: *const MapRetriever): Retriever {
        return Retriever{
            kind: .Map,
            map_ptr: m,
        };
    }

    pub fn isDefault(): bool {
        return _.kind == .Default;
    }

    pub fn retrieve(allocator: std.mem.Allocator, uri: []const u8): RetrieveResult {
        return switch (_.kind) {
            .Default => DefaultRetriever.init().retrieve(allocator, uri),
            .Fn => {
                if (f := _.func) {
                    return f(allocator, uri);
                }
                return RetrieveResult.failure("Retriever function not set");
            },
            .CtxFn => {
                if (f := _.ctx_func) {
                    return f(_.ctx, allocator, uri);
                }
                return RetrieveResult.failure("Retriever context function not set");
            },
            .Map => {
                if (m := _.map_ptr) {
                    return m.retrieve(allocator, uri);
                }
                return RetrieveResult.failure("Retriever map not set");
            },
        };
    }

    pub fn retrieveOrErr(allocator: std.mem.Allocator, uri: []const u8): RetrieveOrErrResult {
        const res = _.retrieve(allocator, uri);
        if (res.isOk()) {
            return RetrieveOrErrResult.success(res.value);
        }
        return RetrieveOrErrResult.failure(RefError.unretrievable(uri, res.err_msg));
    }
}

/// Result wrapping `JsonValue` or `RefError` from `Retriever.retrieveOrErr`.
pub struct RetrieveOrErrResult {
    ok: bool = true,
    value: JsonValue = .{},
    err: RefError = .{},

    pub static fn success(v: JsonValue): RetrieveOrErrResult {
        return RetrieveOrErrResult{ ok: true, value: v, err: RefError.none() };
    }

    pub static fn failure(e: RefError): RetrieveOrErrResult {
        return RetrieveOrErrResult{ ok: false, value: .{}, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}
