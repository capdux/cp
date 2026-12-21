// parser.cp — Joyent HTTP Signature Authorization / Signature header parser
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, strEq } from "cap:ascii";
import {
    HEADER_AUTH,
    HEADER_SIG,
    HttpRequest,
    HttpSignatureError,
    validateAlgorithm,
    toLowerAlloc,
    toUpperAlloc,
    parseRfc1123,
} from "./utils.cp";

enum ParseState {
    New,
    Params,
}

enum ParamsState {
    Name,
    Quote,
    Value,
    Comma,
    Number,
}

pub struct ParseOptions {
    pub clock_skew: i64 = 300,
    pub now_sec: i64? = null,
    pub headers: ([]const []const u8)? = null,
    pub algorithms: ([]const []const u8)? = null,
    pub authorization_header_name: ([]const u8)? = null,
    pub strict: bool = false,
}

pub struct SignatureParams {
    pub key_id: []u8,
    pub algorithm: []u8,
    pub signature: []u8,
    pub opaque_val: ([]u8)? = null,
    pub created: i64? = null,
    pub expires: i64? = null,
    pub headers: [][]u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key_id); }
        unsafe { alloc.free(_.algorithm); }
        unsafe { alloc.free(_.signature); }
        if (op := _.opaque_val) { unsafe { alloc.free(op); } }
        for (h of _.headers) unsafe { alloc.free(h); }
        unsafe { alloc.free(_.headers); }
    }
}

pub struct ParsedSignature {
    pub scheme: []u8,
    pub key_id: []u8,
    pub algorithm: []u8,
    pub opaque_val: ([]u8)? = null,
    pub params: SignatureParams,
    pub signing_string: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.scheme); }
        unsafe { alloc.free(_.key_id); }
        unsafe { alloc.free(_.algorithm); }
        if (op := _.opaque_val) { unsafe { alloc.free(op); } }
        _.params.deinit(alloc);
        unsafe { alloc.free(_.signing_string); }
    }
}

struct RawParams {
    key_id: ([]u8)? = null,
    algorithm: ([]u8)? = null,
    signature: ([]u8)? = null,
    headers_raw: ([]u8)? = null,
    opaque_val: ([]u8)? = null,
    created: i64? = null,
    expires: i64? = null,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.key_id) { unsafe { alloc.free(v); } }
        if (v := _.algorithm) { unsafe { alloc.free(v); } }
        if (v := _.signature) { unsafe { alloc.free(v); } }
        if (v := _.headers_raw) { unsafe { alloc.free(v); } }
        if (v := _.opaque_val) { unsafe { alloc.free(v); } }
    }

    fn assignStr(*_, alloc: std.mem.Allocator, name: []const u8, val: []const u8): !void {
        if (strEq(name, "keyId")) {
            if (old := _.key_id) { unsafe { alloc.free(old); } }
            _.key_id = try unsafe { alloc.dupe(u8, val) };
        } else if (strEq(name, "algorithm")) {
            if (old := _.algorithm) { unsafe { alloc.free(old); } }
            _.algorithm = try unsafe { alloc.dupe(u8, val) };
        } else if (strEq(name, "signature")) {
            if (old := _.signature) { unsafe { alloc.free(old); } }
            _.signature = try unsafe { alloc.dupe(u8, val) };
        } else if (strEq(name, "headers")) {
            if (old := _.headers_raw) { unsafe { alloc.free(old); } }
            _.headers_raw = try unsafe { alloc.dupe(u8, val) };
        } else if (strEq(name, "opaque")) {
            if (old := _.opaque_val) { unsafe { alloc.free(old); } }
            _.opaque_val = try unsafe { alloc.dupe(u8, val) };
        }
    }

    fn assignNum(*_, name: []const u8, num: i64) {
        if (strEq(name, "created")) _.created = num
        else if (strEq(name, "expires")) _.expires = num;
    }
}

fn freeOwnedSliceList(alloc: std.mem.Allocator, list: [][]u8) {
    for (item of list) unsafe { alloc.free(item); }
    unsafe { alloc.free(list); }
}

fn resolveAuthHeader(request: *const HttpRequest, opts: ParseOptions): ([]const u8)? {
    if (custom := opts.authorization_header_name) {
        if (v := request.getHeader(custom)) return v;
    }
    if (v := request.getHeader(HEADER_AUTH)) return v;
    return request.getHeader(HEADER_SIG);
}

fn isSigOnlyHeader(request: *const HttpRequest, authz: []const u8): bool {
    if (sig := request.getHeader(HEADER_SIG)) {
        return strEq(sig, authz);
    }
    return false;
}

pub fn parseRequest(alloc: std.mem.Allocator, request: *const HttpRequest, opts: ParseOptions): !ParsedSignature {
    const authz = resolveAuthHeader(request, opts) orelse return error.MissingHeader;
    const from_sig_hdr = isSigOnlyHeader(request, authz);
    const clock_skew: i64 = if (opts.clock_skew > 0) opts.clock_skew else 300;

    let state: ParseState = if (from_sig_hdr) .Params else .New;
    let substate: ParamsState = .Name;
    let scheme_buf = OwnedBytes.init(alloc);
    if (from_sig_hdr) try scheme_buf.appendSlice("Signature");

    let tmp_name = OwnedBytes.init(alloc);
    let tmp_val = OwnedBytes.init(alloc);

    let raw = RawParams {};
    defer raw.deinit(alloc);

    for (i of 0..authz.len) {
        const c = authz[i];
        switch (state) {
            .New => {
                if (c != ' ') try scheme_buf.appendByte(c)
                else state = .Params;
            },
            .Params => {
                switch (substate) {
                    .Name => {
                        const is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
                        if (is_alpha) {
                            try tmp_name.appendByte(c);
                        } else if (c == '=') {
                            if (tmp_name.items.len == 0) return error.InvalidHeader;
                            substate = .Quote;
                        } else {
                            return error.InvalidHeader;
                        }
                    },
                    .Quote => {
                        if (c == '"') {
                            tmp_val.clearRetainingCapacity();
                            substate = .Value;
                        } else if (c >= '0' && c <= '9') {
                            tmp_val.clearRetainingCapacity();
                            try tmp_val.appendByte(c);
                            substate = .Number;
                        } else {
                            return error.InvalidHeader;
                        }
                    },
                    .Value => {
                        if (c == '"') {
                            try raw.assignStr(alloc, tmp_name.items, tmp_val.items);
                            substate = .Comma;
                        } else {
                            try tmp_val.appendByte(c);
                        }
                    },
                    .Number => {
                        if (c == ',') {
                            const num = std.fmt.parseInt(i64, tmp_val.items, 10) catch return error.InvalidHeader;
                            raw.assignNum(tmp_name.items, num);
                            tmp_name.clearRetainingCapacity();
                            substate = .Name;
                        } else if (c >= '0' && c <= '9') {
                            try tmp_val.appendByte(c);
                        } else {
                            return error.InvalidHeader;
                        }
                    },
                    .Comma => {
                        if (c == ',') {
                            tmp_name.clearRetainingCapacity();
                            substate = .Name;
                        } else {
                            return error.InvalidHeader;
                        }
                    },
                }
            },
        }
    }
    if (state == .Params && substate == .Number && tmp_name.items.len > 0 && tmp_val.items.len > 0) {
        const num = std.fmt.parseInt(i64, tmp_val.items, 10) catch return error.InvalidHeader;
        raw.assignNum(tmp_name.items, num);
    }

    if (!strEq(scheme_buf.items, "Signature")) return error.InvalidHeader;
    const raw_key_id = raw.key_id orelse return error.InvalidHeader;
    const raw_alg = raw.algorithm orelse return error.InvalidHeader;
    const raw_sig = raw.signature orelse return error.InvalidHeader;

    * = validateAlgorithm(raw_alg) catch return error.InvalidParams;

    let hdr_list: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (item of hdr_list.items) unsafe { alloc.free(item); }
        hdr_list.deinit(alloc);
    }
    if (raw.headers_raw == null || raw.headers_raw.?.len == 0) {
        if (request.hasHeader("x-date")) {
            try hdr_list.append(alloc, try unsafe { alloc.dupe(u8, "x-date") });
        } else {
            try hdr_list.append(alloc, try unsafe { alloc.dupe(u8, "date") });
        }
    } else {
        let hit = std.mem.splitScalar(u8, raw.headers_raw.?, ' ');
        while (tok := hit.next()) {
            try hdr_list.append(alloc, try toLowerAlloc(alloc, tok));
        }
    }

    let signing = OwnedBytes.init(alloc);

    for (i of 0..hdr_list.items.len) {
        const h = hdr_list.items[i];
        if (strEq(h, "request-line")) {
            if (opts.strict) return error.StrictParsing;
            try signing.appendSlice(request.method);
            try signing.appendByte(' ');
            try signing.appendSlice(request.url);
            try signing.appendSlice(" HTTP/");
            try signing.appendSlice(request.http_version);
        } else if (strEq(h, "(request-target)")) {
            const lower_method = try toLowerAlloc(alloc, request.method);
            defer { unsafe { alloc.free(lower_method); } }
            try signing.appendSlice("(request-target): ");
            try signing.appendSlice(lower_method);
            try signing.appendByte(' ');
            try signing.appendSlice(request.url);
        } else if (strEq(h, "(keyid)")) {
            try signing.appendSlice("(keyid): ");
            try signing.appendSlice(raw_key_id);
        } else if (strEq(h, "(algorithm)")) {
            try signing.appendSlice("(algorithm): ");
            try signing.appendSlice(raw_alg);
        } else if (strEq(h, "(opaque)")) {
            const op = raw.opaque_val orelse return error.MissingHeader;
            try signing.appendSlice("(opaque): ");
            try signing.appendSlice(op);
        } else if (strEq(h, "(created)")) {
            const cr = raw.created orelse return error.MissingHeader;
            let nbuf: [32]u8 = undefined;
            const ns = std.fmt.bufPrint(&nbuf, "{d}", .{cr}) catch unreachable;
            try signing.appendSlice("(created): ");
            try signing.appendSlice(ns);
        } else if (strEq(h, "(expires)")) {
            const ex = raw.expires orelse return error.MissingHeader;
            let nbuf: [32]u8 = undefined;
            const ns = std.fmt.bufPrint(&nbuf, "{d}", .{ex}) catch unreachable;
            try signing.appendSlice("(expires): ");
            try signing.appendSlice(ns);
        } else {
            const val = request.getHeader(h) orelse return error.MissingHeader;
            try signing.appendSlice(h);
            try signing.appendSlice(": ");
            try signing.appendSlice(val);
        }
        if (i + 1 < hdr_list.items.len) try signing.appendByte('\n');
    }

    const now_sec: i64 = opts.now_sec ?? @as(i64, @intCast(std.Io.Clock.real.now(std.Io.Threaded.global_single_threaded.io()).toSeconds()));
    if (date_hdr := (request.getHeader("x-date") ?? request.getHeader("date"))) {
        if (parsed_ts := parseRfc1123(date_hdr)) {
            const diff = now_sec - parsed_ts;
            const abs_diff = if (diff < 0) -diff else diff;
            if (abs_diff > clock_skew) return error.ExpiredRequest;
        }
    }
    if (cr := raw.created) {
        if (cr - now_sec > clock_skew) return error.ExpiredRequest;
    }
    if (ex := raw.expires) {
        if (now_sec - ex > clock_skew) return error.ExpiredRequest;
    }

    if (req_headers := opts.headers) {
        for (req_h of req_headers) {
            let found = false;
            for (sh of hdr_list.items) {
                if (eqIgnoreCase(sh, req_h)) { found = true; break; }
            }
            if (!found) return error.MissingHeader;
        }
    } else {
        const def_hdr: []const u8 = if (request.hasHeader("x-date")) "x-date" else "date";
        let found = false;
        for (sh of hdr_list.items) {
            if (strEq(sh, def_hdr)) { found = true; break; }
        }
        if (!found) return error.MissingHeader;
    }

    const alg_lower = try toLowerAlloc(alloc, raw_alg);
    errdefer { unsafe { alloc.free(alg_lower); } }
    if (allowed := opts.algorithms) {
        let ok = false;
        for (a of allowed) {
            if (eqIgnoreCase(a, alg_lower)) { ok = true; break; }
        }
        if (!ok) return error.InvalidParams;
    }

    const alg_upper = try toUpperAlloc(alloc, alg_lower);
    errdefer { unsafe { alloc.free(alg_upper); } }
    const owned_scheme = try unsafe { alloc.dupe(u8, scheme_buf.items) };
    errdefer { unsafe { alloc.free(owned_scheme); } }
    const owned_key_id = try unsafe { alloc.dupe(u8, raw_key_id) };
    errdefer { unsafe { alloc.free(owned_key_id); } }
    const owned_params_key_id = try unsafe { alloc.dupe(u8, raw_key_id) };
    errdefer { unsafe { alloc.free(owned_params_key_id); } }
    const owned_sig = try unsafe { alloc.dupe(u8, raw_sig) };
    errdefer { unsafe { alloc.free(owned_sig); } }
    const owned_opaque: ([]u8)? = if (op := raw.opaque_val) try unsafe { alloc.dupe(u8, op) } else null;
    errdefer if (op := owned_opaque) { unsafe { alloc.free(op); } }
    const owned_params_opaque: ([]u8)? = if (op := raw.opaque_val) try unsafe { alloc.dupe(u8, op) } else null;
    errdefer if (op := owned_params_opaque) { unsafe { alloc.free(op); } }

    const owned_headers = try hdr_list.toOwnedSlice(alloc);
    errdefer freeOwnedSliceList(alloc, owned_headers);
    const owned_signing = try signing.toOwnedSlice();

    return ParsedSignature {
        scheme: owned_scheme,
        key_id: owned_key_id,
        algorithm: alg_upper,
        opaque_val: owned_opaque,
        params: SignatureParams {
            key_id: owned_params_key_id,
            algorithm: alg_lower,
            signature: owned_sig,
            opaque_val: owned_params_opaque,
            created: raw.created,
            expires: raw.expires,
            headers: owned_headers,
        },
        signing_string: owned_signing,
    };
}
