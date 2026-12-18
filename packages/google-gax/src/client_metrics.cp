// packages/google-gax/src/client_metrics.cp
// Per-method GCP client metrics registry tracking call counts, retries, status codes, and byte volumes.

const std = @import("std");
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
    pub entries: std.ArrayListUnmanaged(MethodMetrics);

    pub static fn init(): ClientMetricsRegistry {
        return ClientMetricsRegistry{ entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    fn findOrCreate(*_, alloc: std.mem.Allocator, service: string, method: string): usize! {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].serviceName, service) &&
                std.mem.eql(u8, _.entries.items[i].methodName, method)) {
                return i;
            }
            i += 1;
        }
        try _.entries.append(alloc, MethodMetrics{
            serviceName: service,
            methodName: method,
        });
        return _.entries.items.len - 1;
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
        _.entries.items[idx].totalCalls += 1;
        if (status == Status.OK) {
            _.entries.items[idx].okCalls += 1;
        } else {
            _.entries.items[idx].errorCalls += 1;
        }
        _.entries.items[idx].totalRetries += u64(retries);
        _.entries.items[idx].totalLatencyMs += latencyMs;
        _.entries.items[idx].requestBytes += u64(reqBytes);
        _.entries.items[idx].responseBytes += u64(respBytes);
        const sIdx = usize(@intFromEnum(status));
        if (sIdx < 17) _.entries.items[idx].statusCounts[sIdx] += 1;
    }

    pub fn get(service: string, method: string): MethodMetrics? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].serviceName, service) &&
                std.mem.eql(u8, _.entries.items[i].methodName, method)) {
                return _.entries.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn totalCallsAcrossAll(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            sum += _.entries.items[i].totalCalls;
            i += 1;
        }
        return sum;
    }
}
