// packages/httpmock/src/server_history_query.cp
// Request history querying, mock coverage/audit reporting, and recorded YAML
// playback verification utilities.
const std = @import("std");
import { HttpMockRequest, HttpMockResponse } from "./common_types.cp";
import { RequestRequirements } from "./common_model.cp";
import { parseStaticMocksYaml } from "./common_static_mock.cp";
import { requestMatches } from "./server_matchers.cp";
import { HttpMockStateManager } from "./server_state.cp";
import { MockServer } from "./api_server.cp";

// ============================================================================
// Request History Querying & Filtering
// ============================================================================

/// Collect indices of all historical requests matching `requirements`.
pub fn queryHistoryIndices(
    alloc: std.mem.Allocator,
    state: *const HttpMockStateManager,
    requirements: *const RequestRequirements,
): std.ArrayListUnmanaged(usize)! {
    let out: std.ArrayListUnmanaged(usize) = .empty;
    errdefer out.deinit(alloc);

    for (i of 0..state.history.items.len) {
        if (try requestMatches(alloc, &state.history.items[i], requirements)) {
            try out.append(alloc, @as(usize, @intCast(i)));
        }
    }
    return out;
}

/// Count how many historical requests matched `requirements`.
pub fn countHistoryMatching(
    alloc: std.mem.Allocator,
    state: *const HttpMockStateManager,
    requirements: *const RequestRequirements,
): usize! {
    let count: usize = 0;
    for (i of 0..state.history.items.len) {
        if (try requestMatches(alloc, &state.history.items[i], requirements)) {
            count += 1;
        }
    }
    return count;
}

/// Clone all historical requests matching `requirements` for inspection.
pub fn cloneHistoryMatching(
    alloc: std.mem.Allocator,
    state: *const HttpMockStateManager,
    requirements: *const RequestRequirements,
): std.ArrayListUnmanaged(HttpMockRequest)! {
    let out: std.ArrayListUnmanaged(HttpMockRequest) = .empty;
    errdefer {
        for (*r of out.items) r.deinit(alloc);
        out.deinit(alloc);
    }

    for (i of 0..state.history.items.len) {
        if (try requestMatches(alloc, &state.history.items[i], requirements)) {
            try out.append(alloc, try state.history.items[i].clone(alloc));
        }
    }
    return out;
}

// ============================================================================
// Mock Coverage & Audit Reporting
// ============================================================================

pub struct MockCoverageEntry {
    mock_id: usize,
    hits: usize,
    is_static: bool,
    exhausted: bool,
}

pub struct CoverageReport {
    total_mocks: usize,
    matched_mocks: usize,
    unmatched_mocks: usize,
    total_hits: usize,
    history_requests: usize,
    entries: std.ArrayListUnmanaged(MockCoverageEntry) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn coverageRatio(): f64 {
        if (_.total_mocks == 0) return 1.0;
        return @as(f64, @floatFromInt(_.matched_mocks)) / @as(f64, @floatFromInt(_.total_mocks));
    }

    pub fn allMocksHit(): bool {
        return _.unmatched_mocks == 0;
    }
}

/// Compute a coverage report summarizing hit distribution and unused mocks on `state`.
pub fn computeCoverageReport(
    alloc: std.mem.Allocator,
    state: *const HttpMockStateManager,
): CoverageReport! {
    let rep = CoverageReport {
        total_mocks: state.mocks.items.len,
        matched_mocks: 0,
        unmatched_mocks: 0,
        total_hits: 0,
        history_requests: state.history.items.len,
        entries: .empty,
    };
    errdefer rep.deinit(alloc);

    for (m of state.mocks.items) {
        if (m.call_counter > 0) {
            rep.matched_mocks += 1;
        } else {
            rep.unmatched_mocks += 1;
        }
        rep.total_hits += m.call_counter;
        try rep.entries.append(alloc, MockCoverageEntry {
            mock_id: m.id,
            hits: m.call_counter,
            is_static: m.is_static,
            exhausted: m.isExhausted(),
        });
    }
    return rep;
}

/// Render a human-readable coverage summary table.
pub fn formatCoverageReport(alloc: std.mem.Allocator, rep: *const CoverageReport): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const pct = rep.coverageRatio() * 100.0;
    const hdr = try std.fmt.allocPrint(
        alloc,
        "Mock Coverage: {d}/{d} ({d:.1}%) | Total Hits: {d} | History: {d}\n",
        .{ rep.matched_mocks, rep.total_mocks, pct, rep.total_hits, rep.history_requests },
    );
    defer alloc.free(hdr);
    try out.appendSlice(alloc, hdr);

    for (e of rep.entries.items) {
        const line = try std.fmt.allocPrint(
            alloc,
            "  - mock #{d}: hits={d} static={s} exhausted={s}\n",
            .{
                e.mock_id,
                e.hits,
                if (e.is_static) "true" else "false",
                if (e.exhausted) "true" else "false",
            },
        );
        defer alloc.free(line);
        try out.appendSlice(alloc, line);
    }
    return try out.toOwnedSlice(alloc);
}

// ============================================================================
// Recorded YAML Playback Self-Verification
// ============================================================================

pub struct PlaybackVerificationReport {
    total_documents: usize,
    passed: usize,
    failed: usize,

    pub fn allPassed(): bool {
        return _.failed == 0;
    }
}

/// Load a multi-document YAML recording onto `server`, synthesize each recorded request,
/// dispatch it against `server`, and verify status code + body parity.
pub fn verifyRecordedYamlPlayback(
    alloc: std.mem.Allocator,
    server: *MockServer,
    yaml_content: []const u8,
): PlaybackVerificationReport! {
    let docs = try parseStaticMocksYaml(alloc, yaml_content);
    defer {
        for (*d of docs.items) d.deinit(alloc);
        docs.deinit(alloc);
    }

    * = try server.playbackFromYaml(yaml_content);

    let report = PlaybackVerificationReport {
        total_documents: docs.items.len,
        passed: 0,
        failed: 0,
    };

    for (sd of docs.items) {
        let def = try sd.toMockDefinition(alloc);
        defer def.deinit(alloc);

        const method_s: []const u8 = def.request.method ?? "GET";
        const path_s: []const u8 = def.request.path ?? "/";

        // Reconstruct URI with query params
        let uri_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer uri_buf.deinit(alloc);
        try uri_buf.appendSlice(alloc, path_s);
        for (qi of 0..def.request.query_param.items.len) {
            try uri_buf.append(alloc, if (qi == 0) '?' else '&');
            try uri_buf.appendSlice(alloc, def.request.query_param.items[qi].key);
            try uri_buf.append(alloc, '=');
            try uri_buf.appendSlice(alloc, def.request.query_param.items[qi].value);
        }

        let req = try HttpMockRequest.init(alloc, method_s, uri_buf.items);
        defer req.deinit(alloc);

        if (sch := def.request.scheme) try req.setScheme(alloc, sch);
        if (h := def.request.host) try req.setHost(alloc, h);
        if (p := def.request.port) req.setPort(p);
        for (hdr of def.request.header.items) {
            try req.withHeader(alloc, hdr.key, hdr.value);
        }
        if (b := def.request.body) {
            try req.setBody(alloc, b.asSlice());
        }

        let resp = try server.handleRequest(&req);
        defer resp.deinit(alloc);

        const exp_status = def.response.effectiveStatus();
        const exp_body: []const u8 = if (b := def.response.body) b.asSlice() else "";
        if (resp.status == exp_status && std.mem.eql(u8, resp.bodyBytes(), exp_body)) {
            report.passed += 1;
        } else {
            report.failed += 1;
        }
    }

    return report;
}
