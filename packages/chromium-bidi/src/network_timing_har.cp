// packages/chromium-bidi/src/network_timing_har.cp
// Network waterfall timing aggregator, status-struct counters, cache-hit stats, and HAR summary formatter.

const std = @import("std");
import { NetworkRequestFsm, RequestFsmPhase } from "./network_request_fsm.cp";

/// Aggregated network traffic telemetry across a BiDi session.
pub struct NetworkTrafficMetrics {
    pub totalRequests: u64;
    pub completedRequests: u64;
    pub failedRequests: u64;
    pub cachedRequests: u64;
    pub interceptedRequests: u64;
    pub status2xx: u64;
    pub status3xx: u64;
    pub status4xx: u64;
    pub status5xx: u64;
    pub totalBytesReceived: u64;
    pub totalDurationMs: f64;
    pub maxDurationMs: f64;

    pub static fn init(): NetworkTrafficMetrics {
        return NetworkTrafficMetrics{
            totalRequests: 0,
            completedRequests: 0,
            failedRequests: 0,
            cachedRequests: 0,
            interceptedRequests: 0,
            status2xx: 0,
            status3xx: 0,
            status4xx: 0,
            status5xx: 0,
            totalBytesReceived: 0,
            totalDurationMs: 0.0,
            maxDurationMs: 0.0,
        };
    }

    pub fn observeRequest(*_, req: NetworkRequestFsm) {
        _.totalRequests += 1;
        if (req.matchedIntercepts.items.len > 0) _.interceptedRequests += 1;
        if (req.fromCache) _.cachedRequests += 1;

        if (req.phase == RequestFsmPhase.FetchError) {
            _.failedRequests += 1;
            return;
        }
        if (req.phase == RequestFsmPhase.ResponseCompleted) {
            _.completedRequests += 1;
            _.totalBytesReceived += u64(req.encodedBodySize);
            const dur = req.timings.totalDurationMs();
            _.totalDurationMs += dur;
            if (dur > _.maxDurationMs) _.maxDurationMs = dur;

            if (req.statusCode >= 200 && req.statusCode < 300) {
                _.status2xx += 1;
            } else if (req.statusCode >= 300 && req.statusCode < 400) {
                _.status3xx += 1;
            } else if (req.statusCode >= 400 && req.statusCode < 500) {
                _.status4xx += 1;
            } else if (req.statusCode >= 500) {
                _.status5xx += 1;
            }
        }
    }

    pub fn cacheHitRatio(): f64 {
        if (_.totalRequests == 0) return 0.0;
        return f64(_.cachedRequests) / f64(_.totalRequests);
    }

    pub fn avgDurationMs(): f64 {
        if (_.completedRequests == 0) return 0.0;
        return _.totalDurationMs / f64(_.completedRequests);
    }

    pub fn formatSummaryJson(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"total\":{d},\"completed\":{d},\"failed\":{d},\"cached\":{d},\"bytes\":{d},\"s2xx\":{d},\"s4xx\":{d},\"s5xx\":{d}}}",
            .{ _.totalRequests, _.completedRequests, _.failedRequests, _.cachedRequests, _.totalBytesReceived, _.status2xx, _.status4xx, _.status5xx },
        );
    }
}
