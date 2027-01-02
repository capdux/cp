// packages/google-gax/src/compute_lro.cp
// Google Compute Engine Global/Regional/Zonal Long-Running Operations client
// (`compute_operations` + `operationsClient.js`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { Status } from "./status.cp";

/// Compute Engine operation lifecycle status (`PENDING` | `RUNNING` | `DONE`).
pub enum ComputeOpStatus {
    Pending = 0,
    Running = 1,
    Done = 2,
}

pub fn parseComputeOpStatus(raw: string): ComputeOpStatus {
    if (eqIgnoreCase(raw, "DONE")) return ComputeOpStatus.Done;
    if (eqIgnoreCase(raw, "RUNNING")) return ComputeOpStatus.Running;
    return ComputeOpStatus.Pending;
}

pub fn computeOpStatusStr(s: ComputeOpStatus): string {
    return switch (s) {
        ComputeOpStatus.Pending => "PENDING",
        ComputeOpStatus.Running => "RUNNING",
        ComputeOpStatus.Done => "DONE",
    };
}

/// Compute Engine operation scope (Global / Regional / Zonal).
pub enum ComputeOpScope {
    Global = 0,
    Regional = 1,
    Zonal = 2,
}

/// Compute Engine Operation record (`google.cloud.compute.v1.Operation`).
pub struct ComputeOperation {
    pub id: string = "";
    pub name: string = "";
    pub scope: ComputeOpScope = ComputeOpScope.Global;
    pub project: string = "";
    pub regionOrZone: string = "";
    pub operationType: string = "";
    pub targetLink: string = "";
    pub status: ComputeOpStatus = ComputeOpStatus.Pending;
    pub progress: u8 = 0;
    pub httpErrorStatusCode: u16 = 0;
    pub httpErrorMessage: string = "";
    pub warningCount: u32 = 0;

    pub fn isDone(): bool {
        return _.status == ComputeOpStatus.Done;
    }

    pub fn hasError(): bool {
        return _.httpErrorStatusCode >= 400;
    }

    /// Build REST polling URL for this Compute operation.
    pub fn buildPollUrl(alloc: std.mem.Allocator): []u8! {
        return switch (_.scope) {
            ComputeOpScope.Global => std.fmt.allocPrint(
                alloc,
                "https://compute.googleapis.com/compute/v1/projects/{s}/global/operations/{s}",
                .{ _.project, _.name },
            ),
            ComputeOpScope.Regional => std.fmt.allocPrint(
                alloc,
                "https://compute.googleapis.com/compute/v1/projects/{s}/regions/{s}/operations/{s}",
                .{ _.project, _.regionOrZone, _.name },
            ),
            ComputeOpScope.Zonal => std.fmt.allocPrint(
                alloc,
                "https://compute.googleapis.com/compute/v1/projects/{s}/zones/{s}/operations/{s}",
                .{ _.project, _.regionOrZone, _.name },
            ),
        };
    }
}

/// In-memory Compute Engine Operations poller & store.
pub struct ComputeOperationsClient {
    pub ops: ManagedVec<ComputeOperation>? = null;

    pub static fn init(): ComputeOperationsClient {
        return ComputeOperationsClient{ ops: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.ops != null) {
            const v = &_.ops.?;
            v.deinit();
            _.ops = null;
        }
    }

    pub fn upsert(*_, alloc: std.mem.Allocator, op: ComputeOperation): void! {
        if (_.ops == null) {
            _.ops = ManagedVec<ComputeOperation>.init(alloc);
        }
        const v = &_.ops.?;
        let slice = v.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].name, op.name) &&
                std.mem.eql(u8, slice[i].project, op.project)) {
                slice[i] = op;
                return;
            }
            i += 1;
        }
        try v.push(op);
    }

    pub fn get(project: string, name: string): ComputeOperation? {
        if (_.ops != null) {
            const slice = _.ops.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].project, project) &&
                    std.mem.eql(u8, slice[i].name, name)) {
                    return slice[i];
                }
                i += 1;
            }
        }
        return null;
    }

    pub fn waitSummary(project: string, name: string): Status {
        if (op := _.get(project, name)) {
            if (!op.isDone()) return Status.DEADLINE_EXCEEDED;
            if (op.hasError()) return Status.INTERNAL;
            return Status.OK;
        }
        return Status.NOT_FOUND;
    }

    pub fn countDone(): usize {
        let cnt: usize = 0;
        if (_.ops != null) {
            const slice = _.ops.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i].isDone()) cnt += 1;
                i += 1;
            }
        }
        return cnt;
    }
}
