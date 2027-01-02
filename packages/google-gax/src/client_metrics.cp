// packages/google-gax/src/client_metrics.cp
// Per-method GCP client metrics registry tracking call counts, retries, status codes, and byte volumes.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Status } from "./status.cp";

/// Aggregated metrics for a single `(service, method)` RPC pair.
pub struct MethodMetrics {
    pub serviceName: string = "";
    pub methodName: string = "";
    pub totalCalls: u64 = 0;
    pub okCalls: u64 = 0;
    pub errorCalls: u64 = 0;
    pub totalRetries: u64 = 0;
    pub totalLatencyMs: u64 = 0;
    pub requestBytes: u64 = 0;
    pub responseBytes: u64 = 0;
    pub statusCounts: [17]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];

    pub fn avgLatencyMs(): f64 {
        if (_.totalCalls == 0) return 0.0;
        return f64(_.totalLatencyMs) / f64(_.totalCalls);
    }

    pub fn errorRate(): f64 {
        if (_.totalCalls == 0) return 0.0;
        return f64(_.errorCalls) / f64(_.totalCalls);
    }

    pub fn countForStatus(s: Status): u64 {
        const idx = usize(@intFromEnum(s));
        if (idx < 17) return _.statusCounts[idx];
        return 0;
    }
}

/// Multi-method metrics collector for a Google Cloud client instance.
pub struct ClientMetricsRegistry {
    pub entries: ManagedVec<MethodMetrics>? = null;

    pub static fn init(): ClientMetricsRegistry {
        return ClientMetricsRegistry{ entries: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.entries != null) {
            const v = &_.entries.?;
            v.deinit();
            _.entries = null;
        }
    }

    fn findOrCreate(*_, alloc: std.mem.Allocator, service: string, method: string): usize! {
        if (_.entries == null) {
            _.entries = ManagedVec<MethodMetrics>.init(alloc);
        }
        const v = &_.entries.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].serviceName, service) &&
                std.mem.eql(u8, slice[i].methodName, method)) {
                return i;
            }
            i += 1;
        }
        try v.push(MethodMetrics{
            serviceName: service,
            methodName: method,
        });
        return v.length() - 1;
    }

    pub fn recordCall(
        *_,
        alloc: std.mem.Allocator,
        service: string,
        method: string,
        status: Status,
        latencyMs: u64,
        retries: u32,
        reqBytes: usize,
        respBytes: usize,
    ): void! {
        const idx = try _.findOrCreate(alloc, service, method);
        const v = &_.entries.?;
        const slice = v.asMutSlice();
        slice[idx].totalCalls += 1;
        if (status == Status.OK) {
            slice[idx].okCalls += 1;
        } else {
            slice[idx].errorCalls += 1;
        }
        slice[idx].totalRetries += u64(retries);
        slice[idx].totalLatencyMs += latencyMs;
        slice[idx].requestBytes += u64(reqBytes);
        slice[idx].responseBytes += u64(respBytes);
        const sIdx = usize(@intFromEnum(status));
        if (sIdx < 17) slice[idx].statusCounts[sIdx] += 1;
    }

    pub fn get(service: string, method: string): MethodMetrics? {
        if (_.entries != null) {
            const slice = _.entries.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].serviceName, service) &&
                    std.mem.eql(u8, slice[i].methodName, method)) {
                    return slice[i];
                }
                i += 1;
            }
        }
        return null;
    }

    pub fn totalCallsAcrossAll(): u64 {
        let sum: u64 = 0;
        if (_.entries != null) {
            const slice = _.entries.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                sum += slice[i].totalCalls;
                i += 1;
            }
        }
        return sum;
    }
}
