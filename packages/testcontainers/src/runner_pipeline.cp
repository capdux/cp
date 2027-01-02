// Full container startup/pull/reuse/copy/wait/rollback pipeline (src/runners/async_runner.rs, sync_runner.rs).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerRequest, ReuseDirective } from "./image.cp";
import { DockerClient } from "./client.cp";
import { Container, RawContainer, Watchdog } from "./container.cp";
import { ReuseEvaluator } from "./reuse.cp";
import { HttpProbeResponse } from "./wait.cp";
import { TarArchiveBuilder } from "./copy.cp";

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Image pull policy controlling when `PipelineRunner` pulls images from a registry.
pub enum PullPolicy: u8 {
    Always,
    IfMissing,
    Never,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Always => "always",
            .IfMissing => "if_missing",
            .Never => "never",
        };
    }
}

/// Recorded phase within a container startup pipeline run (for diagnostics & auditing).
pub enum PipelinePhase: u8 {
    PullImage,
    ReuseLookup,
    CreateNetwork,
    CreateContainer,
    CopyToContainer,
    StartContainer,
    WaitForReady,
    CleanupOnFailure,
}

/// Trace of phases executed during a single `PipelineRunner.run` invocation.
pub struct PipelineTrace {
    phases: ManagedVec<PipelinePhase> = ManagedVec<PipelinePhase>.init(std.heap.page_allocator),
    reused_existing: bool = false,
    pulled_image: bool = false,
    copied_files: usize = 0,

    pub static fn init(): PipelineTrace { return PipelineTrace{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.phases.deinit();
    }

    pub fn record(*_, alloc: std.mem.Allocator, phase: PipelinePhase): !void {
        if (_.phases.buf.len == 0) _.phases.alloc = alloc;
        _.phases.push(phase)?;
    }

    pub fn phaseCount(): usize {
        return _.phases.items.len;
    }
}

/// End-to-end container startup pipeline orchestrating image pull policy,
/// container reuse lookup, tar copy-to-container staging, start, wait-for
/// evaluation, watchdog registration, and automatic rollback on failure.
pub struct PipelineRunner {
    client: *DockerClient,
    watchdog: *Watchdog,
    reuse_eval: ReuseEvaluator = ReuseEvaluator.init(),
    pull_policy: PullPolicy = .IfMissing,

    pub static fn init(client: *DockerClient, watchdog: *Watchdog, pull_policy: PullPolicy): PipelineRunner {
        return PipelineRunner{
            client: client,
            watchdog: watchdog,
            pull_policy: pull_policy,
        };
    }

    /// Execute the complete container lifecycle startup pipeline.
    pub fn startWithTrace(
        *_,
        alloc: std.mem.Allocator,
        req: *ContainerRequest,
        http_probe: HttpProbeResponse?,
        trace: *PipelineTrace,
    ): Container! {
        const full_img = req.image.formatFull(alloc)?;
        defer freeBytes(alloc, full_img);

        // 1. Check reuse cache if enabled
        if (req.reuse != .Never) {
            trace.record(alloc, .ReuseLookup)?;
            let lookup = _.reuse_eval.findReusable(alloc, _.client, req)?;
            defer lookup.deinit(alloc);
            if (lookup.found) {
                if (existing_id := lookup.container_id) {
                    trace.reused_existing = true;
                    return Container{
                        raw: RawContainer.init(alloc, existing_id, full_img, _.client, true)?,
                    };
                }
            }
        }

        // 2. Apply pull policy
        switch (_.pull_policy) {
            .Always => {
                trace.record(alloc, .PullImage)?;
                _.client.pullImage(alloc, full_img)?;
                trace.pulled_image = true;
            },
            .IfMissing => {
                if (!_.client.hasImage(full_img)) {
                    trace.record(alloc, .PullImage)?;
                    _.client.pullImage(alloc, full_img)?;
                    trace.pulled_image = true;
                }
            },
            .Never => {
                if (!_.client.hasImage(full_img)) return TcErr.ClientError;
            },
        }

        // 3. Ensure requested network
        if (net_name := req.network) {
            trace.record(alloc, .CreateNetwork)?;
            * = _.client.ensureNetwork(alloc, net_name)?;
        }

        // 4. Stamp reuse hash label & create container
        * = ReuseEvaluator.stampReuseLabel(alloc, req)?;
        trace.record(alloc, .CreateContainer)?;
        const cid = _.client.createContainer(alloc, req)?;
        defer freeBytes(alloc, cid);

        // 5. Stage any copy-to-container files into tar payload
        if (req.copy_to_sources.items.len > 0) {
            trace.record(alloc, .CopyToContainer)?;
            let tar = TarArchiveBuilder.init();
            defer tar.deinit(alloc);
            for (item of req.copy_to_sources.items) {
                if (item.source.kind == .Data) {
                    tar.addFile(alloc, item.target.target_path, item.source.bytes, item.target.mode)?;
                    trace.copied_files += 1;
                }
            }
            const archive = tar.finish(alloc)?;
            freeBytes(alloc, archive);
        }

        // 6. Start container
        trace.record(alloc, .StartContainer)?;
        _.client.startContainer(cid)?;

        // 7. Evaluate wait strategies; roll back container on failure
        if (req.wait_for.items.len > 0) {
            trace.record(alloc, .WaitForReady)?;
            for (cond of req.wait_for.items) {
                const ok = _.client.checkWaitCondition(cid, cond, http_probe)?;
                if (!ok) {
                    trace.record(alloc, .CleanupOnFailure)?;
                    _.client.stopContainer(cid) catch {};
                    _.client.removeContainer(alloc, cid) catch {};
                    return TcErr.WaitTimeout;
                }
            }
        }

        // 8. Register with watchdog unless keep/reuse
        const keep = req.reuse != .Never || _.client.config.command == .Keep;
        if (!keep) {
            _.watchdog.register(alloc, cid)?;
        }

        return Container{
            raw: RawContainer.init(alloc, cid, full_img, _.client, keep)?,
        };
    }
}
