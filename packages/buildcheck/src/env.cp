const std = @import("std");
import { strEq, trim } from "cap:ascii";
import {
    BuildCheckError,
    CompilerKind,
    CompilerVersion,
    DEFAULT_HEADERS_MSVC,
    DEFAULT_HEADERS_POSIX,
    LangType,
    buildDeclaredCheckCode,
    buildFunctionCheckCode,
    buildHeaderCheckCode,
    buildStrerrorRCharPCode,
    langFlag,
    makeDefine,
    normalizeHeader,
    renderHeaders,
    stripHeaderDecoration,
} from "./helpers.cp";

pub struct CompileOutcome {
    pub ok: bool,
    pub output: []const u8 = "",
}

pub type CompileCallback = fn (lang: LangType, code: []const u8, params: []const []const u8): CompileOutcome;

pub struct BuildCheckConfig {
    pub compiler_c: ([]const u8)? = null,
    pub compiler_cxx: ([]const u8)? = null,
    pub cache: bool = true,
    pub compile_hook: CompileCallback? = null,
    pub forced_kind: CompilerKind = .unknown,
}

pub struct CheckOptions {
    pub headers: ([]const []const u8)? = null,
    pub search_libs: []const []const u8 = &.{},
}

pub struct StrerrorRResult {
    pub declared: bool,
    pub returns_char_ptr: bool,
}

struct BoolCacheItem {
    lang: LangType,
    subtype: []const u8,
    key: []u8,
    value: bool,
}

struct FuncCacheItem {
    lang: LangType,
    key: []u8,
    lib_flag: ([]u8)?,
}

fn getEnvStr(name: [*:0]const u8): ([]const u8)? {
    if (p := std.c.getenv(name)) return std.mem.span(p);
    return null;
}

fn containsStr(items: []const []u8, needle: []const u8): bool {
    for (it of items) {
        if (strEq(it, needle)) return true;
    }
    return false;
}

pub struct BuildEnvironment {
    pub cc: []const u8,
    pub cxx: []const u8,
    pub cc_kind: CompilerKind = .unknown,
    pub cc_version: CompilerVersion = CompilerVersion{},
    pub cxx_kind: CompilerKind = .unknown,
    pub cxx_version: CompilerVersion = CompilerVersion{},
    pub cache_enabled: bool = true,
    pub compile_hook: CompileCallback? = null,
    bool_cache: std.ArrayList(BoolCacheItem) = .empty,
    func_cache: std.ArrayList(FuncCacheItem) = .empty,
    feature_defines: std.ArrayList([]u8) = .empty,
    feature_libs: std.ArrayList([]u8) = .empty,
    strerror_cached: StrerrorRResult? = null,

    pub static fn init(cfg: BuildCheckConfig): BuildEnvironment {
        const cc = cfg.compiler_c orelse (getEnvStr("CC") orelse "cc");
        const cxx = cfg.compiler_cxx orelse (getEnvStr("CXX") orelse "c++");
        return BuildEnvironment{
            cc: cc,
            cxx: cxx,
            cc_kind: cfg.forced_kind,
            cxx_kind: cfg.forced_kind,
            cache_enabled: cfg.cache,
            compile_hook: cfg.compile_hook,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (it of _.bool_cache.items) unsafe { allocator.free(it.key); }
        _.bool_cache.deinit(allocator);
        for (it of _.func_cache.items) {
            unsafe { allocator.free(it.key); }
            if (lf := it.lib_flag) unsafe { allocator.free(lf); }
        }
        _.func_cache.deinit(allocator);
        for (d of _.feature_defines.items) unsafe { allocator.free(d); }
        _.feature_defines.deinit(allocator);
        for (l of _.feature_libs.items) unsafe { allocator.free(l); }
        _.feature_libs.deinit(allocator);
    }

    fn getBoolCache(lang: LangType, subtype: []const u8, key: []const u8): bool? {
        if (!_.cache_enabled) return null;
        for (it of _.bool_cache.items) {
            if (it.lang == lang && strEq(it.subtype, subtype) && strEq(it.key, key)) {
                return it.value;
            }
        }
        return null;
    }

    fn setBoolCache(*_, allocator: std.mem.Allocator, lang: LangType, subtype: []const u8, key: []const u8, value: bool): !void {
        if (!_.cache_enabled) return;
        for (*it of _.bool_cache.items) {
            if (it.lang == lang && strEq(it.subtype, subtype) && strEq(it.key, key)) {
                it.value = value;
                return;
            }
        }
        try _.bool_cache.append(allocator, BoolCacheItem{
            lang: lang,
            subtype: subtype,
            key: try unsafe { allocator.dupe(u8, key) },
            value: value,
        });
    }

    fn hasFuncCache(lang: LangType, key: []const u8): bool {
        if (!_.cache_enabled) return false;
        for (it of _.func_cache.items) {
            if (it.lang == lang && strEq(it.key, key)) return true;
        }
        return false;
    }

    fn setFuncCache(*_, allocator: std.mem.Allocator, lang: LangType, key: []const u8, lib_flag: ([]const u8)?): !void {
        if (!_.cache_enabled) return;
        const dup_flag: ([]u8)? = if (lf := lib_flag) try unsafe { allocator.dupe(u8, lf) } else null;
        try _.func_cache.append(allocator, FuncCacheItem{
            lang: lang,
            key: try unsafe { allocator.dupe(u8, key) },
            lib_flag: dup_flag,
        });
    }

    pub fn tryCompile(*_, lang: LangType, code: []const u8, compiler_params: []const []const u8): CompileOutcome {
        if (lang == .c && _.cc_kind == .unknown) _.cc_kind = .gnu;
        if (lang == .cxx && _.cxx_kind == .unknown) _.cxx_kind = .gnu;
        if (hook := _.compile_hook) {
            return hook(lang, code, compiler_params);
        }
        // Default fallback when no custom compile_hook is supplied
        return CompileOutcome{ ok: false, output: "no compiler hook configured" };
    }

    pub fn getDefaultHeaders(*_, allocator: std.mem.Allocator, lang: LangType): ![][]const u8 {
        const kind = if (lang == .c) _.cc_kind else _.cxx_kind;
        const candidates: []const []const u8 = if (kind == .msvc) &DEFAULT_HEADERS_MSVC else &DEFAULT_HEADERS_POSIX;
        let out: std.ArrayList([]const u8) = .empty;
        errdefer out.deinit(allocator);
        for (hdr of candidates) {
            if (try _.checkHeader(allocator, lang, hdr)) {
                try out.append(allocator, hdr);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn checkHeader(*_, allocator: std.mem.Allocator, lang: LangType, header: []const u8): !bool {
        const norm = try normalizeHeader(allocator, header);
        defer { unsafe { allocator.free(norm); } }
        if (cached := _.getBoolCache(lang, "headers", norm)) {
            return cached;
        }
        const single: [1][]const u8 = .{header};
        const headers_list = try renderHeaders(allocator, &single);
        defer { unsafe { allocator.free(headers_list); } }
        const code = try buildHeaderCheckCode(allocator, headers_list);
        defer { unsafe { allocator.free(code); } }

        const outcome = _.tryCompile(lang, code, &.{});
        try _.setBoolCache(allocator, lang, "headers", norm, outcome.ok);
        return outcome.ok;
    }

    pub fn checkDeclared(*_, allocator: std.mem.Allocator, lang: LangType, symbol_name: []const u8, opts: CheckOptions): !bool {
        if (symbol_name.len == 0) return error.InvalidSymbolName;
        if (cached := _.getBoolCache(lang, "declared", symbol_name)) {
            return cached;
        }

        let headers_list: []u8 = undefined;
        if (h := opts.headers) {
            headers_list = try renderHeaders(allocator, h);
        } else {
            const dh = try _.getDefaultHeaders(allocator, lang);
            defer { unsafe { allocator.free(dh); } }
            headers_list = try renderHeaders(allocator, dh);
        }
        defer { unsafe { allocator.free(headers_list); } }
        const code = try buildDeclaredCheckCode(allocator, headers_list, symbol_name);
        defer { unsafe { allocator.free(code); } }

        // First try with no extra library
        if (_.tryCompile(lang, code, &.{}).ok) {
            try _.setBoolCache(allocator, lang, "declared", symbol_name, true);
            return true;
        }

        // Then try each searchLib
        for (raw_lib of opts.search_libs) {
            const lib = trim(raw_lib);
            if (lib.len == 0) continue;
            const flag = try std.fmt.allocPrint(allocator, "-l{s}", .{lib});
            defer { unsafe { allocator.free(flag); } }
            const params: [1][]const u8 = .{flag};
            if (_.tryCompile(lang, code, &params).ok) {
                try _.setBoolCache(allocator, lang, "declared", symbol_name, true);
                return true;
            }
        }
        return false;
    }

    pub fn checkFunction(*_, allocator: std.mem.Allocator, lang: LangType, func_name: []const u8, opts: CheckOptions): !bool {
        if (func_name.len == 0) return error.InvalidFunctionName;
        if (_.hasFuncCache(lang, func_name)) return true;

        const code = try buildFunctionCheckCode(allocator, func_name);
        defer { unsafe { allocator.free(code); } }

        if (_.tryCompile(lang, code, &.{}).ok) {
            try _.setFuncCache(allocator, lang, func_name, null);
            return true;
        }
        for (raw_lib of opts.search_libs) {
            const lib = trim(raw_lib);
            if (lib.len == 0) continue;
            const flag = try std.fmt.allocPrint(allocator, "-l{s}", .{lib});
            defer { unsafe { allocator.free(flag); } }
            const params: [1][]const u8 = .{flag};
            if (_.tryCompile(lang, code, &params).ok) {
                try _.setFuncCache(allocator, lang, func_name, flag);
                return true;
            }
        }
        return false;
    }

    pub fn checkFeatureStrerrorR(*_, allocator: std.mem.Allocator): !StrerrorRResult {
        if (_.cache_enabled) {
            if (cached := _.strerror_cached) return cached;
        }
        const declared = try _.checkDeclared(allocator, .c, "strerror_r", CheckOptions{});
        let returns_char_ptr = false;
        if (declared) {
            const hdrs = try _.getDefaultHeaders(allocator, .c);
            defer { unsafe { allocator.free(hdrs); } }
            const headers_list = try renderHeaders(allocator, hdrs);
            defer { unsafe { allocator.free(headers_list); } }
            const code = try buildStrerrorRCharPCode(allocator, headers_list);
            defer { unsafe { allocator.free(code); } }
            returns_char_ptr = _.tryCompile(.c, code, &.{}).ok;
            if (returns_char_ptr && _.cache_enabled) {
                try _.feature_defines.append(allocator, try unsafe { allocator.dupe(u8, "STRERROR_R_CHAR_P") });
            }
        }
        const res = StrerrorRResult{ declared: declared, returns_char_ptr: returns_char_ptr };
        if (_.cache_enabled) _.strerror_cached = res;
        return res;
    }

    pub fn defines(allocator: std.mem.Allocator, lang_filter: LangType?, rendered: bool): ![][]u8 {
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (d of out.items) unsafe { allocator.free(d); }
            out.deinit(allocator);
        }
        if (!_.cache_enabled) return try out.toOwnedSlice(allocator);

        for (it of _.bool_cache.items) {
            if (!it.value) continue;
            if (lf := lang_filter) {
                if (it.lang != lf) continue;
            }
            const raw_name = if (strEq(it.subtype, "headers")) stripHeaderDecoration(it.key) else it.key;
            const def = try makeDefine(allocator, raw_name, rendered);
            if (!containsStr(out.items, def)) {
                try out.append(allocator, def);
            } else {
                unsafe { allocator.free(def); }
            }
        }
        for (it of _.func_cache.items) {
            if (lf := lang_filter) {
                if (it.lang != lf) continue;
            }
            const def = try makeDefine(allocator, it.key, rendered);
            if (!containsStr(out.items, def)) {
                try out.append(allocator, def);
            } else {
                unsafe { allocator.free(def); }
            }
        }
        for (fd of _.feature_defines.items) {
            const def = try makeDefine(allocator, fd, rendered);
            if (!containsStr(out.items, def)) {
                try out.append(allocator, def);
            } else {
                unsafe { allocator.free(def); }
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    pub fn libs(allocator: std.mem.Allocator, lang_filter: LangType?): ![][]u8 {
        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (l of out.items) unsafe { allocator.free(l); }
            out.deinit(allocator);
        }
        if (!_.cache_enabled) return try out.toOwnedSlice(allocator);

        for (it of _.func_cache.items) {
            if (lf := lang_filter) {
                if (it.lang != lf) continue;
            }
            if (flag := it.lib_flag) {
                if (!containsStr(out.items, flag)) {
                    try out.append(allocator, try unsafe { allocator.dupe(u8, flag) });
                }
            }
        }
        for (fl of _.feature_libs.items) {
            if (!containsStr(out.items, fl)) {
                try out.append(allocator, try unsafe { allocator.dupe(u8, fl) });
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}
