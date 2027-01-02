// Extended NATS Server CLI command builder and Apache Pulsar admin helpers (src/nats/mod.rs, pulsar/mod.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ContainerPort, WaitFor, ContainerRequest, ExecCommand,
} from "../../testcontainers/src/index.cp";
import {
    NATS_IMAGE, NATS_TAG, NATS_CLIENT_PORT, NATS_MONITOR_PORT, NATS_CLUSTER_PORT,
    PULSAR_IMAGE, PULSAR_TAG, PULSAR_BROKER_PORT, PULSAR_HTTP_PORT,
} from "./messaging.cp";

/// Comprehensive `nats-server` CLI flag builder (mirrors `NatsServerCmd` in src/nats/mod.rs).
pub struct NatsServerCmd {
    user: ([]const u8)? = null,
    password: ([]const u8)? = null,
    auth_token: ([]const u8)? = null,
    jetstream: bool = false,
    store_dir: ([]const u8)? = null,
    max_payload_bytes: u64? = null,
    http_port: u16? = NATS_MONITOR_PORT,
    cluster_name: ([]const u8)? = null,
    debug: bool = false,
    trace: bool = false,

    pub static fn init(): NatsServerCmd { return NatsServerCmd{}; }
    pub fn withUser(*_, user: []const u8): *NatsServerCmd { _.user = user; return _; }
    pub fn withPassword(*_, pass: []const u8): *NatsServerCmd { _.password = pass; return _; }
    pub fn withAuthToken(*_, tok: []const u8): *NatsServerCmd { _.auth_token = tok; return _; }
    pub fn withJetStream(*_, enabled: bool): *NatsServerCmd { _.jetstream = enabled; return _; }
    pub fn withStoreDir(*_, dir: []const u8): *NatsServerCmd { _.store_dir = dir; return _; }
    pub fn withMaxPayload(*_, bytes: u64): *NatsServerCmd { _.max_payload_bytes = bytes; return _; }
    pub fn withClusterName(*_, name: []const u8): *NatsServerCmd { _.cluster_name = name; return _; }
    pub fn withDebug(*_, enabled: bool): *NatsServerCmd { _.debug = enabled; return _; }
    pub fn withTrace(*_, enabled: bool): *NatsServerCmd { _.trace = enabled; return _; }

    pub fn toRequest(alloc: std.mem.Allocator, tag: []const u8): ContainerRequest! {
        let req = ContainerRequest.init(alloc, NATS_IMAGE, if (tag.len > 0) tag else NATS_TAG)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(NATS_CLIENT_PORT))?;
        let tmp = OwnedBytes.init(alloc);
        if (hp := _.http_port) {
            req.addExposedPort(alloc, ContainerPort.tcp(hp))?;
            tmp.clear();
            tmp.appendFmt("{d}", .{hp})?;
            req.addCmdArg(alloc, "-m")?;
            req.addCmdArg(alloc, tmp.asSlice())?;
        }
        if (_.jetstream) req.addCmdArg(alloc, "-js")?;
        if (sd := _.store_dir) {
            req.addCmdArg(alloc, "-sd")?;
            req.addCmdArg(alloc, sd)?;
        }
        if (u := _.user) {
            req.addCmdArg(alloc, "--user")?;
            req.addCmdArg(alloc, u)?;
        }
        if (p := _.password) {
            req.addCmdArg(alloc, "--pass")?;
            req.addCmdArg(alloc, p)?;
        }
        if (tok := _.auth_token) {
            req.addCmdArg(alloc, "--auth")?;
            req.addCmdArg(alloc, tok)?;
        }
        if (mp := _.max_payload_bytes) {
            tmp.clear();
            tmp.appendFmt("{d}", .{mp})?;
            req.addCmdArg(alloc, "--max_payload")?;
            req.addCmdArg(alloc, tmp.asSlice())?;
        }
        if (cn := _.cluster_name) {
            req.addExposedPort(alloc, ContainerPort.tcp(NATS_CLUSTER_PORT))?;
            req.addCmdArg(alloc, "--cluster_name")?;
            req.addCmdArg(alloc, cn)?;
        }
        if (_.debug) req.addCmdArg(alloc, "-D")?;
        if (_.trace) req.addCmdArg(alloc, "-T")?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Server is ready")?)?;
        return req;
    }
}

/// Apache Pulsar admin CLI command builder for provisioning tenants, namespaces, and topics.
pub struct PulsarAdminHelper {
    pub static fn createTenantExec(alloc: std.mem.Allocator, tenant: []const u8): ExecCommand! {
        const argv: [4][]const u8 = ["bin/pulsar-admin", "tenants", "create", tenant];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createNamespaceExec(alloc: std.mem.Allocator, tenant: []const u8, namespace: []const u8): ExecCommand! {
        let full = OwnedBytes.init(alloc);
        full.appendFmt("{s}/{s}", .{ tenant, namespace })?;
        const argv: [4][]const u8 = ["bin/pulsar-admin", "namespaces", "create", full.asSlice()];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createPartitionedTopicExec(alloc: std.mem.Allocator, topic: []const u8, partitions: u32): ExecCommand! {
        let ps = OwnedBytes.init(alloc);
        ps.appendFmt("{d}", .{partitions})?;
        const argv: [6][]const u8 = ["bin/pulsar-admin", "topics", "create-partitioned-topic", topic, "-p", ps.asSlice()];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn brokerUrl(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "pulsar://{s}:{d}", .{ host, mapped_port });
    }

    pub static fn adminHttpUrl(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }
}
