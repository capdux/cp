// Compose multi-service readiness coordinator and dependency health checker.

const std = @import("std");
import { strEq } from "cap:ascii";
import { WaitFor, HttpProbeResponse } from "./wait.cp";
import { ComposeStack } from "./compose.cp";

pub struct ServiceWaitSpec {
    service_name: []u8 = [],
    wait_for: WaitFor = WaitFor.nothing(),

    pub static fn init(alloc: std.mem.Allocator, service_name: []const u8, wait_for: WaitFor): ServiceWaitSpec! {
        return ServiceWaitSpec{
            service_name: alloc.dupe(u8, service_name)?,
            wait_for: wait_for,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.service_name.len > 0) alloc.free(_.service_name);
        _.wait_for.deinit(alloc);
    }
}

pub struct ComposeReadinessReport {
    total_checks: usize = 0,
    ready_checks: usize = 0,
    all_ready: bool = false,
}

/// Evaluates readiness strategies across all services in a running `ComposeStack`.
pub struct ComposeReadinessChecker {
    specs: std.ArrayList(ServiceWaitSpec) = std.ArrayList(ServiceWaitSpec).empty,

    pub static fn init(): ComposeReadinessChecker { return ComposeReadinessChecker{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.specs.items) s.deinit(alloc);
        _.specs.deinit(alloc);
    }

    pub fn addWait(*_, alloc: std.mem.Allocator, service_name: []const u8, wait_for: WaitFor): !void {
        _.specs.append(alloc, ServiceWaitSpec.init(alloc, service_name, wait_for)?)?;
    }

    pub fn checkAll(stack: *const ComposeStack, http_probe: HttpProbeResponse?): ComposeReadinessReport! {
        let rep = ComposeReadinessReport{ total_checks: _.specs.items.len };
        for (spec of _.specs.items) {
            const cid = stack.serviceContainerId(spec.service_name) orelse continue;
            const ok = stack.client.checkWaitCondition(cid, spec.wait_for, http_probe)?;
            if (ok) rep.ready_checks += 1;
        }
        rep.all_ready = (rep.ready_checks == rep.total_checks);
        return rep;
    }

    pub fn count(): usize { return _.specs.items.len; }
}
