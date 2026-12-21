// Full typed Content-Security-Policy (CSP Level 3) & W3C Server-Timing parser.
// Ported 1:1 from crates.io/http-types@2.12.0 src/security/csp.rs & src/trace/server_timing/parse.rs.

import { eqIgnoreCase } from "cap:ascii";
import { Headers, CONTENT_SECURITY_POLICY, CONTENT_SECURITY_POLICY_REPORT_ONLY, SERVER_TIMING } from "./headers.cp";
import { ServerTiming, ServerTimingMetric } from "./transfer_proxies_security.cp";
import { trimOws, parseQuotedString } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Typed CSP Directives (all 24 W3C CSP Level 3 Directives)
// ============================================================================

/// Strongly typed Content-Security-Policy directive names.
pub enum CspDirectiveName {
    DefaultSrc,
    ScriptSrc,
    StyleSrc,
    ImgSrc,
    ConnectSrc,
    FontSrc,
    ObjectSrc,
    MediaSrc,
    FrameSrc,
    ChildSrc,
    WorkerSrc,
    FrameAncestors,
    FormAction,
    BaseUri,
    PluginTypes,
    Sandbox,
    ReportUri,
    ReportTo,
    UpgradeInsecureRequests,
    BlockAllMixedContent,
    RequireSriFor,
    NavigateTo,
    PrefetchSrc,
    ManifestSrc,

    pub fn asStr(): []const u8 {
        switch (_) {
            CspDirectiveName.DefaultSrc => return "default-src",
            CspDirectiveName.ScriptSrc => return "script-src",
            CspDirectiveName.StyleSrc => return "style-src",
            CspDirectiveName.ImgSrc => return "img-src",
            CspDirectiveName.ConnectSrc => return "connect-src",
            CspDirectiveName.FontSrc => return "font-src",
            CspDirectiveName.ObjectSrc => return "object-src",
            CspDirectiveName.MediaSrc => return "media-src",
            CspDirectiveName.FrameSrc => return "frame-src",
            CspDirectiveName.ChildSrc => return "child-src",
            CspDirectiveName.WorkerSrc => return "worker-src",
            CspDirectiveName.FrameAncestors => return "frame-ancestors",
            CspDirectiveName.FormAction => return "form-action",
            CspDirectiveName.BaseUri => return "base-uri",
            CspDirectiveName.PluginTypes => return "plugin-types",
            CspDirectiveName.Sandbox => return "sandbox",
            CspDirectiveName.ReportUri => return "report-uri",
            CspDirectiveName.ReportTo => return "report-to",
            CspDirectiveName.UpgradeInsecureRequests => return "upgrade-insecure-requests",
            CspDirectiveName.BlockAllMixedContent => return "block-all-mixed-content",
            CspDirectiveName.RequireSriFor => return "require-sri-for",
            CspDirectiveName.NavigateTo => return "navigate-to",
            CspDirectiveName.PrefetchSrc => return "prefetch-src",
            CspDirectiveName.ManifestSrc => return "manifest-src",
        }
    }

    pub static fn fromStr(raw: []const u8): CspDirectiveName? {
        const s = trimOws(raw);
        if (eqIgnoreCase(s, "default-src")) return CspDirectiveName.DefaultSrc;
        if (eqIgnoreCase(s, "script-src")) return CspDirectiveName.ScriptSrc;
        if (eqIgnoreCase(s, "style-src")) return CspDirectiveName.StyleSrc;
        if (eqIgnoreCase(s, "img-src")) return CspDirectiveName.ImgSrc;
        if (eqIgnoreCase(s, "connect-src")) return CspDirectiveName.ConnectSrc;
        if (eqIgnoreCase(s, "font-src")) return CspDirectiveName.FontSrc;
        if (eqIgnoreCase(s, "object-src")) return CspDirectiveName.ObjectSrc;
        if (eqIgnoreCase(s, "media-src")) return CspDirectiveName.MediaSrc;
        if (eqIgnoreCase(s, "frame-src")) return CspDirectiveName.FrameSrc;
        if (eqIgnoreCase(s, "child-src")) return CspDirectiveName.ChildSrc;
        if (eqIgnoreCase(s, "worker-src")) return CspDirectiveName.WorkerSrc;
        if (eqIgnoreCase(s, "frame-ancestors")) return CspDirectiveName.FrameAncestors;
        if (eqIgnoreCase(s, "form-action")) return CspDirectiveName.FormAction;
        if (eqIgnoreCase(s, "base-uri")) return CspDirectiveName.BaseUri;
        if (eqIgnoreCase(s, "plugin-types")) return CspDirectiveName.PluginTypes;
        if (eqIgnoreCase(s, "sandbox")) return CspDirectiveName.Sandbox;
        if (eqIgnoreCase(s, "report-uri")) return CspDirectiveName.ReportUri;
        if (eqIgnoreCase(s, "report-to")) return CspDirectiveName.ReportTo;
        if (eqIgnoreCase(s, "upgrade-insecure-requests")) return CspDirectiveName.UpgradeInsecureRequests;
        if (eqIgnoreCase(s, "block-all-mixed-content")) return CspDirectiveName.BlockAllMixedContent;
        if (eqIgnoreCase(s, "require-sri-for")) return CspDirectiveName.RequireSriFor;
        if (eqIgnoreCase(s, "navigate-to")) return CspDirectiveName.NavigateTo;
        if (eqIgnoreCase(s, "prefetch-src")) return CspDirectiveName.PrefetchSrc;
        if (eqIgnoreCase(s, "manifest-src")) return CspDirectiveName.ManifestSrc;
        return null;
    }
}

/// Typed Content-Security-Policy source expression (`'self'`, `'none'`, `'nonce-...'`, hosts, etc.).
pub enum CspSourceKind {
    SelfOrigin,
    None,
    UnsafeInline,
    UnsafeEval,
    StrictDynamic,
    UnsafeHashes,
    ReportSample,
    Scheme,
    Nonce,
    Sha256,
    Sha384,
    Sha512,
    Host,
}

/// A single CSP source token inside a directive.
pub struct CspSource {
    pub kind: CspSourceKind,
    pub raw_val: ([]u8)?,
    pub allocator: std.mem.Allocator,

    pub static fn keyword(allocator: std.mem.Allocator, kind: CspSourceKind): CspSource {
        return CspSource { kind: kind, raw_val: null, allocator: allocator };
    }

    pub static fn host(allocator: std.mem.Allocator, host_expr: []const u8): !CspSource {
        const dup = try unsafe { allocator.dupe(u8, host_expr) };
        return CspSource { kind: CspSourceKind.Host, raw_val: dup, allocator: allocator };
    }

    pub static fn scheme(allocator: std.mem.Allocator, scheme_expr: []const u8): !CspSource {
        const dup = try unsafe { allocator.dupe(u8, scheme_expr) };
        return CspSource { kind: CspSourceKind.Scheme, raw_val: dup, allocator: allocator };
    }

    pub static fn nonce(allocator: std.mem.Allocator, nonce_b64: []const u8): !CspSource {
        const dup = try unsafe { allocator.dupe(u8, nonce_b64) };
        return CspSource { kind: CspSourceKind.Nonce, raw_val: dup, allocator: allocator };
    }

    pub static fn sha256(allocator: std.mem.Allocator, digest_b64: []const u8): !CspSource {
        const dup = try unsafe { allocator.dupe(u8, digest_b64) };
        return CspSource { kind: CspSourceKind.Sha256, raw_val: dup, allocator: allocator };
    }

    pub fn deinit(*_) {
        if (_.raw_val != null) {
            unsafe { _.allocator.free(_.raw_val.?); }
            _.raw_val = null;
        }
    }

    /// Format this `CspSource` into `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            CspSourceKind.SelfOrigin => try out.appendSlice(allocator, "'self'"),
            CspSourceKind.None => try out.appendSlice(allocator, "'none'"),
            CspSourceKind.UnsafeInline => try out.appendSlice(allocator, "'unsafe-inline'"),
            CspSourceKind.UnsafeEval => try out.appendSlice(allocator, "'unsafe-eval'"),
            CspSourceKind.StrictDynamic => try out.appendSlice(allocator, "'strict-dynamic'"),
            CspSourceKind.UnsafeHashes => try out.appendSlice(allocator, "'unsafe-hashes'"),
            CspSourceKind.ReportSample => try out.appendSlice(allocator, "'report-sample'"),
            CspSourceKind.Nonce => {
                try out.appendSlice(allocator, "'nonce-");
                try out.appendSlice(allocator, _.raw_val ?? "");
                try out.append(allocator, '\'');
            },
            CspSourceKind.Sha256 => {
                try out.appendSlice(allocator, "'sha256-");
                try out.appendSlice(allocator, _.raw_val ?? "");
                try out.append(allocator, '\'');
            },
            CspSourceKind.Sha384 => {
                try out.appendSlice(allocator, "'sha384-");
                try out.appendSlice(allocator, _.raw_val ?? "");
                try out.append(allocator, '\'');
            },
            CspSourceKind.Sha512 => {
                try out.appendSlice(allocator, "'sha512-");
                try out.appendSlice(allocator, _.raw_val ?? "");
                try out.append(allocator, '\'');
            },
            CspSourceKind.Scheme => {
                try out.appendSlice(allocator, _.raw_val ?? "");
                if (_.raw_val != null && _.raw_val.?.len > 0 && _.raw_val.?[_.raw_val.?.len - 1] != ':') {
                    try out.append(allocator, ':');
                }
            },
            CspSourceKind.Host => try out.appendSlice(allocator, _.raw_val ?? ""),
        }
    }

    /// Parse a single CSP source token.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): CspSource? {
        const s = trimOws(raw);
        if (s.len == 0) return null;
        if (eqIgnoreCase(s, "'self'")) return CspSource.keyword(allocator, CspSourceKind.SelfOrigin);
        if (eqIgnoreCase(s, "'none'")) return CspSource.keyword(allocator, CspSourceKind.None);
        if (eqIgnoreCase(s, "'unsafe-inline'")) return CspSource.keyword(allocator, CspSourceKind.UnsafeInline);
        if (eqIgnoreCase(s, "'unsafe-eval'")) return CspSource.keyword(allocator, CspSourceKind.UnsafeEval);
        if (eqIgnoreCase(s, "'strict-dynamic'")) return CspSource.keyword(allocator, CspSourceKind.StrictDynamic);
        if (eqIgnoreCase(s, "'unsafe-hashes'")) return CspSource.keyword(allocator, CspSourceKind.UnsafeHashes);
        if (eqIgnoreCase(s, "'report-sample'")) return CspSource.keyword(allocator, CspSourceKind.ReportSample);
        if (s.len > 8 && s[0] == '\'' && s[s.len - 1] == '\'') {
            const inner = s[1 .. s.len - 1];
            if (inner.len > 6 && eqIgnoreCase(inner[0..6], "nonce-")) {
                return CspSource.nonce(allocator, inner[6..inner.len]) catch null;
            }
            if (inner.len > 7 && eqIgnoreCase(inner[0..7], "sha256-")) {
                return CspSource.sha256(allocator, inner[7..inner.len]) catch null;
            }
            if (inner.len > 7 && eqIgnoreCase(inner[0..7], "sha384-")) {
                const dup = unsafe { allocator.dupe(u8, inner[7..inner.len]) } catch return null;
                return CspSource { kind: CspSourceKind.Sha384, raw_val: dup, allocator: allocator };
            }
            if (inner.len > 7 && eqIgnoreCase(inner[0..7], "sha512-")) {
                const dup = unsafe { allocator.dupe(u8, inner[7..inner.len]) } catch return null;
                return CspSource { kind: CspSourceKind.Sha512, raw_val: dup, allocator: allocator };
            }
        }
        if (s[s.len - 1] == ':') {
            return CspSource.scheme(allocator, s) catch null;
        }
        return CspSource.host(allocator, s) catch null;
    }
}

/// A typed CSP rule pairing a `CspDirectiveName` with zero or more `CspSource`s.
pub struct CspRule {
    pub directive: CspDirectiveName,
    pub sources: std.ArrayList(CspSource),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, dir: CspDirectiveName): CspRule {
        return CspRule {
            directive: dir,
            sources: std.ArrayList(CspSource).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.sources.items.len) {
            _.sources.items[i].deinit();
            i += 1;
        }
        _.sources.deinit(_.allocator);
    }

    pub fn addSource(*_, src: CspSource): !void {
        try _.sources.append(_.allocator, src);
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(allocator, _.directive.asStr());
        let i: usize = 0;
        while (i < _.sources.items.len) {
            try out.append(allocator, ' ');
            try _.sources.items[i].writeTo(allocator, out);
            i += 1;
        }
    }
}

/// Typed `Content-Security-Policy` builder and parser (`http_types::security::ContentSecurityPolicy`).
pub struct TypedCsp {
    pub rules: std.ArrayList(CspRule),
    pub report_only: bool,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): TypedCsp {
        return TypedCsp {
            rules: std.ArrayList(CspRule).empty,
            report_only: false,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].deinit();
            i += 1;
        }
        _.rules.deinit(_.allocator);
    }

    pub fn addRule(*_, rule: CspRule): !void {
        try _.rules.append(_.allocator, rule);
    }

    /// Parse a `Content-Security-Policy` header string into typed `CspRule`s.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): TypedCsp? {
        let csp = TypedCsp.init(allocator);
        let pos: usize = 0;
        while (pos < raw.len) {
            let end = pos;
            while (end < raw.len && raw[end] != ';') end += 1;
            const seg = trimOws(raw[pos..end]);
            if (seg.len > 0) {
                // First whitespace-delimited token is directive name
                let sp: usize = 0;
                while (sp < seg.len && seg[sp] != ' ' && seg[sp] != '\t') sp += 1;
                const dname = CspDirectiveName.fromStr(seg[0..sp]) orelse {
                    csp.deinit();
                    return null;
                };
                let rule = CspRule.init(allocator, dname);
                let tpos = sp;
                while (tpos < seg.len) {
                    while (tpos < seg.len && (seg[tpos] == ' ' || seg[tpos] == '\t')) tpos += 1;
                    if (tpos >= seg.len) break;
                    const ts = tpos;
                    while (tpos < seg.len && seg[tpos] != ' ' && seg[tpos] != '\t') tpos += 1;
                    const src_tok = CspSource.parse(allocator, seg[ts..tpos]) orelse {
                        rule.deinit();
                        csp.deinit();
                        return null;
                    };
                    rule.addSource(src_tok) catch {
                        let tmp = src_tok;
                        tmp.deinit();
                        rule.deinit();
                        csp.deinit();
                        return null;
                    };
                }
                csp.addRule(rule) catch {
                    rule.deinit();
                    csp.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            pos = end + 1;
        }
        return csp;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (i > 0) try out.appendSlice(allocator, "; ");
            try _.rules.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        const h = if (_.report_only) CONTENT_SECURITY_POLICY_REPORT_ONLY else CONTENT_SECURITY_POLICY;
        * = try headers.insert(h, val);
    }
}

// ============================================================================
// W3C Server-Timing Full Parser (from src/trace/server_timing/parse.rs)
// ============================================================================

/// Parse a W3C `Server-Timing` header string (e.g. `db;dur=53.2;desc="PostgreSQL", cache;desc="hit"`)
/// into a `ServerTiming` collection.
pub fn parseServerTiming(allocator: std.mem.Allocator, raw: []const u8): ServerTiming? {
    let st = ServerTiming.init(allocator);
    let pos: usize = 0;
    while (pos < raw.len) {
        while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t' || raw[pos] == ',')) pos += 1;
        if (pos >= raw.len) break;

        // Metric name ends at ';', ',', or end
        const name_start = pos;
        while (pos < raw.len && raw[pos] != ';' && raw[pos] != ',') pos += 1;
        const mname = trimOws(raw[name_start..pos]);
        if (mname.len == 0) {
            st.deinit();
            return null;
        }

        let dur: f64? = null;
        let desc_owned: ([]u8)? = null;

        while (pos < raw.len && raw[pos] == ';') {
            pos += 1;
            while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t')) pos += 1;
            const k_start = pos;
            while (pos < raw.len && raw[pos] != '=' && raw[pos] != ';' && raw[pos] != ',') pos += 1;
            const pkey = trimOws(raw[k_start..pos]);
            if (pos < raw.len && raw[pos] == '=') {
                pos += 1;
                while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t')) pos += 1;
                let vbuf = std.ArrayList(u8).empty;
                defer vbuf.deinit(allocator);
                if (pos < raw.len && raw[pos] == '"') {
                    const after = parseQuotedString(allocator, raw[pos..raw.len], &vbuf) orelse {
                        if (desc_owned != null) unsafe { allocator.free(desc_owned.?); }
                        st.deinit();
                        return null;
                    };
                    pos = raw.len - after.len;
                } else {
                    const v_start = pos;
                    while (pos < raw.len && raw[pos] != ';' && raw[pos] != ',') pos += 1;
                    vbuf.appendSlice(allocator, trimOws(raw[v_start..pos])) catch {
                        if (desc_owned != null) unsafe { allocator.free(desc_owned.?); }
                        st.deinit();
                        return null;
                    };
                }
                if (eqIgnoreCase(pkey, "dur")) {
                    const parsed_f = std.fmt.parseFloat(f64, vbuf.items) catch {
                        if (desc_owned != null) unsafe { allocator.free(desc_owned.?); }
                        st.deinit();
                        return null;
                    };
                    dur = parsed_f;
                } else if (eqIgnoreCase(pkey, "desc")) {
                    if (desc_owned != null) unsafe { allocator.free(desc_owned.?); }
                    desc_owned = unsafe { allocator.dupe(u8, vbuf.items) } catch {
                        st.deinit();
                        return null;
                    };
                }
            }
        }

        const desc_slice: ([]const u8)? = if (desc_owned != null) desc_owned.? else null;
        const metric = ServerTimingMetric.init(allocator, mname, dur, desc_slice) catch {
            if (desc_owned != null) unsafe { allocator.free(desc_owned.?); }
            st.deinit();
            return null;
        };
        if (desc_owned != null) unsafe { allocator.free(desc_owned.?); }
        st.push(metric) catch {
            let tmp = metric;
            tmp.deinit();
            st.deinit();
            return null;
        };
    }
    return st;
}

/// Parse `Server-Timing` directly from `Headers`.
pub fn parseServerTimingFromHeaders(allocator: std.mem.Allocator, headers: *const Headers): ServerTiming? {
    const val = headers.getStr(SERVER_TIMING) orelse return null;
    return parseServerTiming(allocator, val);
}
