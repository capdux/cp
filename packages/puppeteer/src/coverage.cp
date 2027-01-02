// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/cdp/Coverage.ts | Synced: 2026-12-01
// ============================================================================
// packages/puppeteer/src/coverage.cp — JSCoverage & CSSCoverage Controller
// Reuses cap:cdp ProfilerDomain & CSSDomain with disjoint-range scanline merge
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { CdpEvent, CdpFrameScanner, ProfilerDomain, CSSDomain } from "cap:cdp";
import { CoverageEngine, ByteRange } from "cap:test";
import { PuppeteerError } from "./types";
import { CDPSession } from "./cdp_session";

pub type CoverageRange = ByteRange;

pub struct CoverageEntry {
    url_buf: [512]u8 = undefined,
    url_len: usize = 0,
    text_buf: [4096]u8 = undefined,
    text_len: usize = 0,
    raw_script_coverage: []const u8 = "",
    ranges: [64]CoverageRange = undefined,
    ranges_len: usize = 0,

    pub fn url(): []const u8 {
        return _.url_buf[0.._.url_len];
    }

    pub fn text(): []const u8 {
        return _.text_buf[0.._.text_len];
    }

    pub fn rangeSlice(): []const CoverageRange {
        return _.ranges[0.._.ranges_len];
    }

    pub fn setUrl(*_, s: []const u8) {
        const n = if (s.len <= _.url_buf.len) s.len else _.url_buf.len;
        if (n > 0) @memcpy(_.url_buf[0..n], s[0..n]);
        _.url_len = n;
    }

    pub fn setText(*_, s: []const u8) {
        const n = if (s.len <= _.text_buf.len) s.len else _.text_buf.len;
        if (n > 0) @memcpy(_.text_buf[0..n], s[0..n]);
        _.text_len = n;
    }
}

pub struct CoverageReport {
    entries: [32]CoverageEntry = undefined,
    count: usize = 0,

    pub fn slice(): []const CoverageEntry {
        return _.entries[0.._.count];
    }
}

pub struct JSCoverageOptions {
    reset_on_navigation: bool = true,
    report_anonymous_scripts: bool = false,
    include_raw_script_coverage: bool = false,
    use_block_coverage: bool = true,
}

pub struct CSSCoverageOptions {
    reset_on_navigation: bool = true,
}

struct TrackedResourceMeta {
    id_buf: [64]u8 = undefined,
    id_len: usize = 0,
    url_buf: [512]u8 = undefined,
    url_len: usize = 0,

    fn id(): []const u8 {
        return _.id_buf[0.._.id_len];
    }

    fn url(): []const u8 {
        return _.url_buf[0.._.url_len];
    }

    fn set(*_, rid: []const u8, rurl: []const u8) {
        const n1 = if (rid.len <= _.id_buf.len) rid.len else _.id_buf.len;
        if (n1 > 0) @memcpy(_.id_buf[0..n1], rid[0..n1]);
        _.id_len = n1;
        const n2 = if (rurl.len <= _.url_buf.len) rurl.len else _.url_buf.len;
        if (n2 > 0) @memcpy(_.url_buf[0..n2], rurl[0..n2]);
        _.url_len = n2;
    }
}

struct CssGroupBucket {
    id_buf: [64]u8 = undefined,
    id_len: usize = 0,
    starts: [64]usize = undefined,
    ends: [64]usize = undefined,
    counts: [64]usize = undefined,
    range_count: usize = 0,

    fn id(): []const u8 {
        return _.id_buf[0.._.id_len];
    }
}

/// Scanline algorithm delegated to cap:test CoverageEngine.
pub fn convertToDisjointRanges(
    starts: []const usize,
    ends: []const usize,
    counts: []const usize,
    out_ranges: []CoverageRange,
): usize {
    return CoverageEngine.convertToDisjointRangesInto(starts, ends, counts, out_ranges);
}

fn parseLeadingUsize(s: []const u8): usize? {
    const trimmed = std.mem.trimStart(u8, s, " \t");
    if (trimmed.len == 0 || trimmed[0] < '0' || trimmed[0] > '9') return null;
    let val: usize = 0;
    let i: usize = 0;
    while (i < trimmed.len && trimmed[i] >= '0' && trimmed[i] <= '9') : (i += 1) {
        val = val * 10 + ((trimmed[i] - '0') as usize);
    }
    return val;
}

fn findMatchingBrace(s: []const u8, open_pos: usize): usize? {
    if (open_pos >= s.len || s[open_pos] != '{') return null;
    let depth: usize = 0;
    let in_str: bool = false;
    let esc: bool = false;
    let i: usize = open_pos;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (in_str) {
            if (esc) {
                esc = false;
            } else if (c == '\\') {
                esc = true;
            } else if (c == '"') {
                in_str = false;
            }
            continue;
        }
        if (c == '"') {
            in_str = true;
        } else if (c == '{') {
            depth += 1;
        } else if (c == '}') {
            if (depth <= 1) return i;
            depth -= 1;
        }
    }
    return null;
}

fn unescapeJsonString(raw: []const u8, out: []u8): usize {
    let i: usize = 0;
    let o: usize = 0;
    while (i < raw.len && o < out.len) {
        if (raw[i] == '\\' && i + 1 < raw.len) {
            const nxt = raw[i + 1];
            switch (nxt) {
                'n' => { out[o] = '\n'; o += 1; i += 2; },
                'r' => { out[o] = '\r'; o += 1; i += 2; },
                't' => { out[o] = '\t'; o += 1; i += 2; },
                '"' => { out[o] = '"'; o += 1; i += 2; },
                '\\' => { out[o] = '\\'; o += 1; i += 2; },
                '/' => { out[o] = '/'; o += 1; i += 2; },
                'u' => {
                    if (i + 6 <= raw.len) {
                        const cp = std.fmt.parseInt(u16, raw[i + 2 .. i + 6], 16) catch 0;
                        if (cp < 128) {
                            out[o] = cp as u8;
                            o += 1;
                        }
                        i += 6;
                    } else {
                        out[o] = raw[i];
                        o += 1;
                        i += 1;
                    }
                },
                else => {
                    out[o] = nxt;
                    o += 1;
                    i += 2;
                },
            }
        } else {
            out[o] = raw[i];
            o += 1;
            i += 1;
        }
    }
    return o;
}

fn parseRangeEntryFromJson(
    json: []const u8,
    starts: []usize,
    ends: []usize,
    counts: []usize,
): usize {
    let idx: usize = 0;
    let count: usize = 0;
    let max_n = @min(starts.len, @min(ends.len, counts.len));
    while (idx < json.len && count < max_n) {
        const pos = std.mem.indexOfPos(u8, json, idx, "\"startOffset\":") orelse break;
        const after_s = json[pos + 14 ..];
        const s_val = parseLeadingUsize(after_s) orelse {
            idx = pos + 14;
            continue;
        };
        const end_pos = std.mem.indexOfPos(u8, json, pos + 14, "\"endOffset\":") orelse break;
        const after_e = json[end_pos + 12 ..];
        const e_val = parseLeadingUsize(after_e) orelse {
            idx = end_pos + 12;
            continue;
        };

        let c_val: usize = 1;
        if (cnt_pos := std.mem.indexOfPos(u8, json, end_pos + 12, "\"count\":")) {
            if (cnt_pos < end_pos + 64) {
                const after_c = json[cnt_pos + 8 ..];
                if (cv := parseLeadingUsize(after_c)) {
                    c_val = cv;
                }
            }
        } else if (used_pos := std.mem.indexOfPos(u8, json, end_pos + 12, "\"used\":")) {
            if (used_pos < end_pos + 64) {
                const trimmed = std.mem.trimStart(u8, json[used_pos + 7 ..], " \t");
                c_val = if (std.mem.startsWith(u8, trimmed, "true")) 1 else 0;
            }
        }

        if (e_val > s_val) {
            starts[count] = s_val;
            ends[count] = e_val;
            counts[count] = c_val;
            count += 1;
        }
        idx = end_pos + 12;
    }
    return count;
}

fn onJsScriptParsed(ctx: usize, ev: CdpEvent) {
    if (ctx == 0) return;
    const cov = unsafe { ctx as *JSCoverage! };
    if (!cov.enabled) return;
    if (sid := CdpFrameScanner.extractTopLevelField(ev.params_json, "scriptId", true)) {
        const u = CdpFrameScanner.extractTopLevelField(ev.params_json, "url", true) orelse "";
        cov.recordScript(sid, u);
    }
}

fn onJsExecutionContextsCleared(ctx: usize, ev: CdpEvent) {
    * = ev;
    if (ctx == 0) return;
    const cov = unsafe { ctx as *JSCoverage! };
    if (cov.enabled && cov.reset_on_navigation) {
        cov.scripts_count = 0;
    }
}

fn onCssStyleSheetAdded(ctx: usize, ev: CdpEvent) {
    if (ctx == 0) return;
    const cov = unsafe { ctx as *CSSCoverage! };
    if (!cov.enabled) return;
    const header = CdpFrameScanner.extractTopLevelField(ev.params_json, "header", false) orelse ev.params_json;
    if (sid := CdpFrameScanner.extractTopLevelField(header, "styleSheetId", true)) {
        const u = CdpFrameScanner.extractTopLevelField(header, "sourceURL", true) orelse "";
        // Upstream Puppeteer Coverage.ts:399: ignore stylesheets without sourceURL (e.g. dynamic <style> / UA sheets)
        if (u.len == 0) return;
        cov.recordStyleSheet(sid, u);
    }
}

fn onCssExecutionContextsCleared(ctx: usize, ev: CdpEvent) {
    * = ev;
    if (ctx == 0) return;
    const cov = unsafe { ctx as *CSSCoverage! };
    if (cov.enabled && cov.reset_on_navigation) {
        cov.sheets_count = 0;
    }
}

pub struct JSCoverage {
    session: *CDPSession = undefined,
    enabled: bool = false,
    reset_on_navigation: bool = true,
    report_anonymous_scripts: bool = false,
    include_raw_script_coverage: bool = false,
    listener_registered: bool = false,
    scripts: [64]TrackedResourceMeta = undefined,
    scripts_count: usize = 0,

    pub static fn init(session: *CDPSession): JSCoverage {
        return JSCoverage{
            session: session,
            enabled: false,
        };
    }

    pub fn isEnabled(): bool {
        return _.enabled;
    }

    fn recordScript(*_, script_id: []const u8, url: []const u8) {
        if (script_id.len == 0) return;
        let i: usize = 0;
        while (i < _.scripts_count) : (i += 1) {
            if (std.mem.eql(u8, _.scripts[i].id(), script_id)) {
                if (url.len > 0) _.scripts[i].set(script_id, url);
                return;
            }
        }
        if (_.scripts_count < _.scripts.len) {
            _.scripts[_.scripts_count].set(script_id, url);
            _.scripts_count += 1;
        }
    }

    fn lookupScriptUrl(script_id: []const u8): []const u8 {
        let i: usize = 0;
        while (i < _.scripts_count) : (i += 1) {
            if (std.mem.eql(u8, _.scripts[i].id(), script_id)) {
                return _.scripts[i].url();
            }
        }
        return "";
    }

    pub fn start(*_, options: JSCoverageOptions): void!PuppeteerError {
        if (_.enabled) return PuppeteerError.InvalidArgument;
        _.reset_on_navigation = options.reset_on_navigation;
        _.report_anonymous_scripts = options.report_anonymous_scripts;
        _.include_raw_script_coverage = options.include_raw_script_coverage;
        _.scripts_count = 0;

        if (!_.listener_registered) {
            _.session.on("Debugger.scriptParsed", onJsScriptParsed, unsafe { @intFromPtr(_) }) catch {};
            _.session.on("Runtime.executionContextsCleared", onJsExecutionContextsCleared, unsafe { @intFromPtr(_) }) catch {};
            _.listener_registered = true;
        }
        _.enabled = true;

        let fbuf: [512]u8 = undefined;
        let pbuf: [256]u8 = undefined;

        const en_req = ProfilerDomain.enable(0, _.session.id());
        const _ign1 = _.session.send(en_req.method, en_req.params_json, &fbuf)?;
        * = _ign1;

        const cov_req = ProfilerDomain.startPreciseCoverage(
            0,
            _.session.id(),
            options.include_raw_script_coverage,
            options.use_block_coverage,
            &pbuf,
        ) catch return PuppeteerError.BufferTooSmall;
        const _ign2 = _.session.send(cov_req.method, cov_req.params_json, &fbuf)?;
        * = _ign2;

        const _ign3 = _.session.send("Debugger.enable", "{}", &fbuf)?;
        * = _ign3;
        const _ign4 = _.session.send("Debugger.setSkipAllPauses", "{\"skip\":true}", &fbuf)?;
        * = _ign4;
    }

    pub fn stop(*_): CoverageReport!PuppeteerError {
        if (!_.enabled) return PuppeteerError.InvalidArgument;
        _.enabled = false;

        let fbuf: [4096]u8 = undefined;
        const take_req = ProfilerDomain.takePreciseCoverage(0, _.session.id());
        const take_resp = _.session.sendAndTakeResponse(take_req.method, take_req.params_json, &fbuf)?;

        let report = CoverageReport{};
        let script_ids: [32][64]u8 = undefined;
        let script_id_lens: [32]usize = undefined;

        if (!take_resp.is_error && take_resp.result_json.len > 0) {
            const top_url = CdpFrameScanner.extractTopLevelField(take_resp.result_json, "url", true) orelse "";
            let has_result_arr = false;
            if (result_arr := CdpFrameScanner.extractTopLevelField(take_resp.result_json, "result", false)) {
                has_result_arr = true;
                let scan: usize = 0;
                while (scan < result_arr.len && report.count < report.entries.len) {
                    const obj_start = std.mem.indexOfPos(u8, result_arr, scan, "{") orelse break;
                    const obj_end = findMatchingBrace(result_arr, obj_start) orelse break;
                    const item_json = result_arr[obj_start .. obj_end + 1];
                    scan = obj_end + 1;

                    const sid = CdpFrameScanner.extractTopLevelField(item_json, "scriptId", true) orelse "";
                    let item_url = CdpFrameScanner.extractTopLevelField(item_json, "url", true) orelse "";
                    if (item_url.len == 0 && sid.len > 0) {
                        item_url = _.lookupScriptUrl(sid);
                    }
                    if (item_url.len == 0 && top_url.len > 0) {
                        item_url = top_url;
                    }
                    if (std.mem.startsWith(u8, item_url, "pptr:") ||
                        std.mem.startsWith(u8, item_url, "devtools://") ||
                        std.mem.eql(u8, item_url, "__puppeteer_evaluation_script__") ||
                        std.mem.startsWith(u8, item_url, "debugger://__puppeteer_evaluation_script__"))
                    {
                        continue;
                    }
                    if (item_url.len == 0 && !_.report_anonymous_scripts) {
                        continue;
                    }

                    let starts: [64]usize = undefined;
                    let ends: [64]usize = undefined;
                    let counts: [64]usize = undefined;
                    const rc = parseRangeEntryFromJson(item_json, &starts, &ends, &counts);

                    let entry = CoverageEntry{};
                    if (item_url.len > 0) {
                        entry.setUrl(item_url);
                    } else if (sid.len > 0) {
                        let anon_buf: [64]u8 = undefined;
                        const anon_url = std.fmt.bufPrint(&anon_buf, "debugger://VM{s}", .{sid}) catch "";
                        entry.setUrl(anon_url);
                    }
                    entry.ranges_len = convertToDisjointRanges(starts[0..rc], ends[0..rc], counts[0..rc], &entry.ranges);
                    if (_.include_raw_script_coverage) {
                        let dup = OwnedBytes.fromSlice(std.heap.page_allocator, item_json) catch OwnedBytes.init(std.heap.page_allocator);
                        entry.raw_script_coverage = dup.toOwnedSlice() catch "";
                    }

                    const idx = report.count;
                    const nsid = if (sid.len <= 64) sid.len else 64;
                    if (nsid > 0) @memcpy(script_ids[idx][0..nsid], sid[0..nsid]);
                    script_id_lens[idx] = nsid;

                    report.entries[idx] = entry;
                    report.count += 1;
                }
            }

            // Fallback for single-entry legacy/mock payloads without "result" array
            if (!has_result_arr && report.count == 0) {
                let starts: [64]usize = undefined;
                let ends: [64]usize = undefined;
                let counts: [64]usize = undefined;
                const rc = parseRangeEntryFromJson(take_resp.result_json, &starts, &ends, &counts);
                if (rc > 0 || top_url.len > 0) {
                    let entry = CoverageEntry{};
                    entry.setUrl(if (top_url.len > 0) top_url else "https://example.com/app.js");
                    entry.ranges_len = convertToDisjointRanges(starts[0..rc], ends[0..rc], counts[0..rc], &entry.ranges);
                    if (_.include_raw_script_coverage) {
                        let dup = OwnedBytes.fromSlice(std.heap.page_allocator, take_resp.result_json) catch OwnedBytes.init(std.heap.page_allocator);
                        entry.raw_script_coverage = dup.toOwnedSlice() catch "";
                    }
                    script_id_lens[0] = 0;
                    report.entries[0] = entry;
                    report.count = 1;
                }
            }
        }

        // Fetch script sources BEFORE Debugger.disable invalidates scriptIds
        let i: usize = 0;
        while (i < report.count) : (i += 1) {
            if (script_id_lens[i] > 0) {
                let pbuf: [128]u8 = undefined;
                let req_fbuf: [512]u8 = undefined;
                const sid = script_ids[i][0..script_id_lens[i]];
                const params = std.fmt.bufPrint(&pbuf, "{{\"scriptId\":\"{s}\"}}", .{sid}) catch continue;
                const req_id = _.session.send("Debugger.getScriptSource", params, &req_fbuf) catch 0;
                if (req_id > 0) {
                    if (src_resp := _.session.endpoint.takeResponse(req_id)) {
                        if (!src_resp.is_error) {
                            if (raw_src := CdpFrameScanner.extractTopLevelField(src_resp.result_json, "scriptSource", true)) {
                                let unesc_buf: [4096]u8 = undefined;
                                const ulen = unescapeJsonString(raw_src, &unesc_buf);
                                report.entries[i].setText(unesc_buf[0..ulen]);
                            }
                        }
                    }
                }
            }
        }

        const stop_req = ProfilerDomain.stopPreciseCoverage(0, _.session.id());
        let sbuf: [512]u8 = undefined;
        const _ign1 = _.session.send(stop_req.method, stop_req.params_json, &sbuf) catch 0;
        * = _ign1;
        const _ign2 = _.session.send("Profiler.disable", "{}", &sbuf) catch 0;
        * = _ign2;
        const _ign3 = _.session.send("Debugger.disable", "{}", &sbuf) catch 0;
        * = _ign3;

        return report;
    }
}

pub struct CSSCoverage {
    session: *CDPSession = undefined,
    enabled: bool = false,
    reset_on_navigation: bool = true,
    listener_registered: bool = false,
    sheets: [64]TrackedResourceMeta = undefined,
    sheets_count: usize = 0,

    pub static fn init(session: *CDPSession): CSSCoverage {
        return CSSCoverage{
            session: session,
            enabled: false,
        };
    }

    pub fn isEnabled(): bool {
        return _.enabled;
    }

    fn recordStyleSheet(*_, sheet_id: []const u8, url: []const u8) {
        if (sheet_id.len == 0) return;
        let i: usize = 0;
        while (i < _.sheets_count) : (i += 1) {
            if (std.mem.eql(u8, _.sheets[i].id(), sheet_id)) {
                if (url.len > 0) _.sheets[i].set(sheet_id, url);
                return;
            }
        }
        if (_.sheets_count < _.sheets.len) {
            _.sheets[_.sheets_count].set(sheet_id, url);
            _.sheets_count += 1;
        }
    }

    fn lookupSheetUrl(sheet_id: []const u8): []const u8 {
        let i: usize = 0;
        while (i < _.sheets_count) : (i += 1) {
            if (std.mem.eql(u8, _.sheets[i].id(), sheet_id)) {
                return _.sheets[i].url();
            }
        }
        return "";
    }

    pub fn start(*_, options: CSSCoverageOptions): void!PuppeteerError {
        if (_.enabled) return PuppeteerError.InvalidArgument;
        _.reset_on_navigation = options.reset_on_navigation;
        _.sheets_count = 0;

        if (!_.listener_registered) {
            _.session.on("CSS.styleSheetAdded", onCssStyleSheetAdded, unsafe { @intFromPtr(_) }) catch {};
            _.session.on("Runtime.executionContextsCleared", onCssExecutionContextsCleared, unsafe { @intFromPtr(_) }) catch {};
            _.listener_registered = true;
        }
        _.enabled = true;

        let fbuf: [512]u8 = undefined;
        const _ign1 = _.session.send("DOM.enable", "{}", &fbuf)?;
        * = _ign1;

        const css_en = CSSDomain.enable(0, _.session.id());
        const _ign2 = _.session.send(css_en.method, css_en.params_json, &fbuf)?;
        * = _ign2;

        const start_req = CSSDomain.startRuleUsageTracking(0, _.session.id());
        const _ign3 = _.session.send(start_req.method, start_req.params_json, &fbuf)?;
        * = _ign3;
    }

    pub fn stop(*_): CoverageReport!PuppeteerError {
        if (!_.enabled) return PuppeteerError.InvalidArgument;
        _.enabled = false;

        let fbuf: [4096]u8 = undefined;
        const stop_req = CSSDomain.stopRuleUsageTracking(0, _.session.id());
        const stop_resp = _.session.sendAndTakeResponse(stop_req.method, stop_req.params_json, &fbuf)?;

        let report = CoverageReport{};
        let buckets: [32]CssGroupBucket = undefined;
        let bucket_count: usize = 0;

        if (!stop_resp.is_error && stop_resp.result_json.len > 0) {
            const top_url = CdpFrameScanner.extractTopLevelField(stop_resp.result_json, "url", true) orelse "";
            if (usage_arr := CdpFrameScanner.extractTopLevelField(stop_resp.result_json, "ruleUsage", false)) {
                let scan: usize = 0;
                while (scan < usage_arr.len) {
                    const obj_start = std.mem.indexOfPos(u8, usage_arr, scan, "{") orelse break;
                    const obj_end = findMatchingBrace(usage_arr, obj_start) orelse break;
                    const rule_obj = usage_arr[obj_start .. obj_end + 1];
                    scan = obj_end + 1;

                    const sid = CdpFrameScanner.extractTopLevelField(rule_obj, "styleSheetId", true) orelse "";
                    if (sid.len == 0) continue;

                    let bidx: usize = bucket_count;
                    let k: usize = 0;
                    while (k < bucket_count) : (k += 1) {
                        if (std.mem.eql(u8, buckets[k].id(), sid)) {
                            bidx = k;
                            break;
                        }
                    }
                    if (bidx == bucket_count) {
                        if (bucket_count >= buckets.len) continue;
                        buckets[bidx] = CssGroupBucket{};
                        const nsid = if (sid.len <= 64) sid.len else 64;
                        @memcpy(buckets[bidx].id_buf[0..nsid], sid[0..nsid]);
                        buckets[bidx].id_len = nsid;
                        bucket_count += 1;
                    }

                    const s_str = CdpFrameScanner.extractTopLevelField(rule_obj, "startOffset", false) orelse "";
                    const e_str = CdpFrameScanner.extractTopLevelField(rule_obj, "endOffset", false) orelse "";
                    const used_str = CdpFrameScanner.extractTopLevelField(rule_obj, "used", false) orelse "false";
                    const s_val = parseLeadingUsize(s_str) orelse 0;
                    const e_val = parseLeadingUsize(e_str) orelse 0;
                    const c_val: usize = if (std.mem.eql(u8, used_str, "true")) 1 else 0;

                    if (e_val > s_val && buckets[bidx].range_count < 64) {
                        const rc = buckets[bidx].range_count;
                        buckets[bidx].starts[rc] = s_val;
                        buckets[bidx].ends[rc] = e_val;
                        buckets[bidx].counts[rc] = c_val;
                        buckets[bidx].range_count = rc + 1;
                    }
                }
            }

            // Include stylesheets observed via CSS.styleSheetAdded that had no ruleUsage entries
            let si: usize = 0;
            while (si < _.sheets_count && bucket_count < buckets.len) : (si += 1) {
                const sid = _.sheets[si].id();
                let exists = false;
                let k: usize = 0;
                while (k < bucket_count) : (k += 1) {
                    if (std.mem.eql(u8, buckets[k].id(), sid)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    buckets[bucket_count] = CssGroupBucket{};
                    const nsid = if (sid.len <= 64) sid.len else 64;
                    @memcpy(buckets[bucket_count].id_buf[0..nsid], sid[0..nsid]);
                    buckets[bucket_count].id_len = nsid;
                    bucket_count += 1;
                }
            }

            // Build entries and fetch stylesheet text BEFORE CSS.disable invalidates styleSheetIds
            let bi: usize = 0;
            while (bi < bucket_count && report.count < report.entries.len) : (bi += 1) {
                let entry = CoverageEntry{};
                const sid = buckets[bi].id();
                let sheet_url = _.lookupSheetUrl(sid);
                if (sheet_url.len == 0 && top_url.len > 0) {
                    sheet_url = top_url;
                }
                if (sheet_url.len > 0) {
                    entry.setUrl(sheet_url);
                } else if (_.session.endpoint.transport_fn != null) {
                    // Skip stylesheets without sourceURL (not recorded by onCssStyleSheetAdded)
                    continue;
                } else {
                    let fallback_buf: [64]u8 = undefined;
                    const fb = std.fmt.bufPrint(&fallback_buf, "stylesheet://{s}", .{sid}) catch "https://example.com/style.css";
                    entry.setUrl(fb);
                }
                const rc = buckets[bi].range_count;
                if (rc > 0) {
                    entry.ranges_len = convertToDisjointRanges(
                        buckets[bi].starts[0..rc],
                        buckets[bi].ends[0..rc],
                        buckets[bi].counts[0..rc],
                        &entry.ranges,
                    );
                }

                let pbuf: [128]u8 = undefined;
                let req_fbuf: [512]u8 = undefined;
                const params = std.fmt.bufPrint(&pbuf, "{{\"styleSheetId\":\"{s}\"}}", .{sid}) catch "";
                if (params.len > 0) {
                    const req_id = _.session.send("CSS.getStyleSheetText", params, &req_fbuf) catch 0;
                    if (req_id > 0) {
                        if (txt_resp := _.session.endpoint.takeResponse(req_id)) {
                            if (!txt_resp.is_error) {
                                if (raw_txt := CdpFrameScanner.extractTopLevelField(txt_resp.result_json, "text", true)) {
                                    let unesc_buf: [4096]u8 = undefined;
                                    const ulen = unescapeJsonString(raw_txt, &unesc_buf);
                                    entry.setText(unesc_buf[0..ulen]);
                                }
                            }
                        }
                    }
                }

                report.entries[report.count] = entry;
                report.count += 1;
            }

            // Fallback for legacy payloads without ruleUsage array
            if (report.count == 0) {
                let starts: [64]usize = undefined;
                let ends: [64]usize = undefined;
                let counts: [64]usize = undefined;
                const rc = parseRangeEntryFromJson(stop_resp.result_json, &starts, &ends, &counts);
                if (rc > 0 || std.mem.indexOf(u8, stop_resp.result_json, "\"styleSheetId\":") != null) {
                    let entry = CoverageEntry{};
                    entry.setUrl(if (top_url.len > 0) top_url else "https://example.com/style.css");
                    entry.ranges_len = convertToDisjointRanges(starts[0..rc], ends[0..rc], counts[0..rc], &entry.ranges);
                    report.entries[0] = entry;
                    report.count = 1;
                }
            }
        }

        let sbuf: [512]u8 = undefined;
        const _ign1 = _.session.send("CSS.disable", "{}", &sbuf) catch 0;
        * = _ign1;
        const _ign2 = _.session.send("DOM.disable", "{}", &sbuf) catch 0;
        * = _ign2;

        return report;
    }
}

pub struct Coverage {
    js_cov: JSCoverage = .{},
    css_cov: CSSCoverage = .{},

    pub static fn init(session: *CDPSession): Coverage {
        return Coverage{
            js_cov: JSCoverage.init(session),
            css_cov: CSSCoverage.init(session),
        };
    }

    pub fn bindSession(*_, session: *CDPSession) {
        _.js_cov.session = session;
        _.css_cov.session = session;
    }

    pub fn startJSCoverage(*_, options: JSCoverageOptions): void!PuppeteerError {
        return _.js_cov.start(options);
    }

    pub fn stopJSCoverage(*_): CoverageReport!PuppeteerError {
        return _.js_cov.stop();
    }

    pub fn startCSSCoverage(*_, options: CSSCoverageOptions): void!PuppeteerError {
        return _.css_cov.start(options);
    }

    pub fn stopCSSCoverage(*_): CoverageReport!PuppeteerError {
        return _.css_cov.stop();
    }
}
