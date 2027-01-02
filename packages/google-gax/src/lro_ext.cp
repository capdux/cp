// packages/google-gax/src/lro_ext.cp
// Extended Long-Running Operations (LRO) helpers: operation filter matching, batch LRO tracking,
// progress/ETA estimation, and Google Compute Engine regional/zonal LRO adapters.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { trim, eqIgnoreCase } from "cap:ascii";
import { Status } from "./status.cp";
import { LongRunningOperation, OperationPoller } from "./longrunning.cp";
import { BackoffSettings } from "./gax_settings.cp";

/// Scope of a Google Cloud Long-Running Operation (standard, global, regional, zonal).
pub enum OperationScope {
    Standard = 0,
    Global = 1,
    Regional = 2,
    Zonal = 3,
}

/// Parsed operation resource path metadata.
pub struct ParsedOperationPath {
    pub scope: OperationScope = OperationScope.Standard;
    pub project: string = "";
    pub location: string = "";
    pub operationId: string = "";
}

/// Parse standard & Compute operation names:
/// - `projects/{p}/locations/{l}/operations/{id}`
/// - `projects/{p}/zones/{z}/operations/{id}`
/// - `projects/{p}/regions/{r}/operations/{id}`
/// - `projects/{p}/global/operations/{id}`
pub fn parseOperationName(name: string): ParsedOperationPath {
    let out = ParsedOperationPath{};
    let it = std.mem.splitScalar(u8, name, '/');
    let parts: [8]string = ["", "", "", "", "", "", "", ""];
    let n: usize = 0;
    while (tok := it.next()) {
        if (n < 8) parts[n] = tok;
        n += 1;
    }
    if (n >= 6 && std.mem.eql(u8, parts[0], "projects")) {
        out.project = parts[1];
        if (std.mem.eql(u8, parts[2], "locations") && std.mem.eql(u8, parts[4], "operations")) {
            out.scope = OperationScope.Standard;
            out.location = parts[3];
            out.operationId = parts[5];
        } else if (std.mem.eql(u8, parts[2], "zones") && std.mem.eql(u8, parts[4], "operations")) {
            out.scope = OperationScope.Zonal;
            out.location = parts[3];
            out.operationId = parts[5];
        } else if (std.mem.eql(u8, parts[2], "regions") && std.mem.eql(u8, parts[4], "operations")) {
            out.scope = OperationScope.Regional;
            out.location = parts[3];
            out.operationId = parts[5];
        }
    } else if (n >= 5 && std.mem.eql(u8, parts[0], "projects") && std.mem.eql(u8, parts[2], "global") && std.mem.eql(u8, parts[3], "operations")) {
        out.scope = OperationScope.Global;
        out.project = parts[1];
        out.operationId = parts[4];
    }
    return out;
}

/// Evaluate a simple `ListOperationsRequest.filter` expression (`done=true`, `done=false`, `name:<prefix>`).
pub fn matchesOperationFilter(op: LongRunningOperation, filter: string): bool {
    const f = trim(filter);
    if (f.len == 0) return true;

    let it = std.mem.splitSequence(u8, f, " AND ");
    while (clauseRaw := it.next()) {
        const clause = trim(clauseRaw);
        if (clause.len == 0) continue;
        if (eqIgnoreCase(clause, "done=true")) {
            if (!op.done) return false;
        } else if (eqIgnoreCase(clause, "done=false")) {
            if (op.done) return false;
        } else if (std.mem.startsWith(u8, clause, "name:")) {
            const pat = trim(clause["name:".len..]);
            if (std.mem.indexOf(u8, op.name, pat) == null) return false;
        } else if (std.mem.startsWith(u8, clause, "error=")) {
            const wantErr = eqIgnoreCase(trim(clause["error=".len..]), "true");
            if (op.hasError != wantErr) return false;
        }
    }
    return true;
}

/// Progress snapshot for a tracked long-running operation.
pub struct OperationProgress {
    pub percentComplete: u8 = 0,
    pub elapsedMs: u64 = 0,
    pub estimatedRemainingMs: u64? = null,
}

/// Estimate remaining time for an in-progress LRO given percent complete `[0..100]`.
pub fn estimateOperationProgress(startedAtMs: u64, nowMs: u64, percentComplete: u8): OperationProgress {
    const elapsed = if (nowMs >= startedAtMs) nowMs - startedAtMs else 0;
    const pct = if (percentComplete > 100) @as(u8, 100) else percentComplete;
    let rem: u64? = null;
    if (pct > 0 && pct < 100 && elapsed > 0) {
        const totalEst = (elapsed * 100) / u64(pct);
        rem = if (totalEst > elapsed) totalEst - elapsed else 0;
    } else if (pct == 100) {
        rem = 0;
    }
    return OperationProgress{
        percentComplete: pct,
        elapsedMs: elapsed,
        estimatedRemainingMs: rem,
    };
}

/// Multi-operation LRO tracker managing concurrent polling of multiple `OperationPoller`s.
pub struct BatchOperationTracker {
    pub pollers: ManagedVec<OperationPoller>? = null;

    pub static fn init(): BatchOperationTracker {
        return BatchOperationTracker{ pollers: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.pollers != null) {
            const v = &_.pollers.?;
            v.deinit();
            _.pollers = null;
        }
    }

    pub fn track(*_, alloc: std.mem.Allocator, op: LongRunningOperation, backoff: BackoffSettings, nowMs: u64): usize! {
        if (_.pollers == null) {
            _.pollers = ManagedVec<OperationPoller>.init(alloc);
        }
        const v = &_.pollers.?;
        try v.push(OperationPoller.init(op, backoff, nowMs));
        return v.length() - 1;
    }

    pub fn updateByName(*_, op: LongRunningOperation): bool {
        if (_.pollers != null) {
            const v = &_.pollers.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].latest.name, op.name)) {
                    slice[i].update(op);
                    return true;
                }
                i += 1;
            }
        }
        return false;
    }

    pub fn pendingCount(): usize {
        let cnt: usize = 0;
        if (_.pollers != null) {
            const slice = _.pollers.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (!slice[i].latest.done && !slice[i].cancelled) cnt += 1;
                i += 1;
            }
        }
        return cnt;
    }

    pub fn succeededCount(): usize {
        let cnt: usize = 0;
        if (_.pollers != null) {
            const slice = _.pollers.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i].latest.isSucceeded()) cnt += 1;
                i += 1;
            }
        }
        return cnt;
    }

    pub fn failedCount(): usize {
        let cnt: usize = 0;
        if (_.pollers != null) {
            const slice = _.pollers.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i].latest.isFailed()) cnt += 1;
                i += 1;
            }
        }
        return cnt;
    }

    pub fn allDone(): bool {
        return _.pendingCount() == 0;
    }
}
