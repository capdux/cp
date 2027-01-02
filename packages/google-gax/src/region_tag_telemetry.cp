// packages/google-gax/src/region_tag_telemetry.cp
// GCP API client-library telemetry attribution, client-side quota rate limiter, and usage tracking.

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Client library version metadata for `x-goog-api-client` attribution.
pub struct LibraryTelemetryInfo {
    pub langName: string = "gl-cp";
    pub langVersion: string = "0.1.0";
    pub gapicName: string = "gapic";
    pub gapicVersion: string = "1.0.0";
    pub gaxVersion: string = "6.18.0";
    pub transportName: string = "grpc";
    pub transportVersion: string = "1.12.0";
    pub gcclVersion: string = "";

    pub fn formatHeader(alloc: std.mem.Allocator): []u8! {
        if (_.gcclVersion.len > 0) {
            return std.fmt.allocPrint(
                alloc,
                "{s}/{s} gccl/{s} {s}/{s} gax/{s} {s}/{s}",
                .{ _.langName, _.langVersion, _.gcclVersion, _.gapicName, _.gapicVersion, _.gaxVersion, _.transportName, _.transportVersion },
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "{s}/{s} {s}/{s} gax/{s} {s}/{s}",
            .{ _.langName, _.langVersion, _.gapicName, _.gapicVersion, _.gaxVersion, _.transportName, _.transportVersion },
        );
    }
}

/// Client-side fixed-window API quota guard to prevent exceeding project QPS quotas.
pub struct QuotaWindow {
    pub quotaName: string = "";
    pub limitPerWindow: u64 = 1000;
    pub windowDurationMs: u64 = 60000;
    pub windowStartMs: u64 = 0;
    pub usedInWindow: u64 = 0;
    pub totalBlocked: u64 = 0;

    pub fn tryConsume(*_, units: u64, nowMs: u64): bool {
        if (nowMs >= _.windowStartMs + _.windowDurationMs) {
            _.windowStartMs = nowMs;
            _.usedInWindow = 0;
        }
        if (_.usedInWindow + units <= _.limitPerWindow) {
            _.usedInWindow += units;
            return true;
        }
        _.totalBlocked += 1;
        return false;
    }

    pub fn remaining(): u64 {
        if (_.usedInWindow >= _.limitPerWindow) return 0;
        return _.limitPerWindow - _.usedInWindow;
    }
}

/// Multi-quota client-side tracker keyed by quota metric name.
pub struct ApiQuotaTracker {
    pub windows: ManagedVec<QuotaWindow>? = null;

    pub static fn init(): ApiQuotaTracker {
        return ApiQuotaTracker{ windows: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.windows != null) {
            const v = &_.windows.?;
            v.deinit();
            _.windows = null;
        }
    }

    pub fn registerQuota(*_, alloc: std.mem.Allocator, name: string, limit: u64, windowMs: u64): void! {
        if (_.windows == null) {
            _.windows = ManagedVec<QuotaWindow>.init(alloc);
        }
        const v = &_.windows.?;
        try v.push(QuotaWindow{
            quotaName: name,
            limitPerWindow: limit,
            windowDurationMs: if (windowMs > 0) windowMs else 60000,
        });
    }

    pub fn consume(*_, name: string, units: u64, nowMs: u64): bool {
        if (_.windows != null) {
            const v = &_.windows.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].quotaName, name)) {
                    return slice[i].tryConsume(units, nowMs);
                }
                i += 1;
            }
        }
        return true; // untracked quota allowed
    }

    pub fn remainingFor(name: string): u64? {
        if (_.windows != null) {
            const v = &_.windows.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].quotaName, name)) {
                    return slice[i].remaining();
                }
                i += 1;
            }
        }
        return null;
    }
}
