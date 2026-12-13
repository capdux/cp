// cap/test/testPkgBollardStubs.cp — Comprehensive test suite for packages/bollard-stubs (crates.io/bollard-stubs@1.41.0)

const std = @import("std");
import {
    DOCKER_API_STUB_VERSION,
    KeyValue,
    JsonBuffer,
    ContainerStateStatusEnum,
    HealthStatusEnum,
    MountTypeEnum,
    RestartPolicyNameEnum,
    NodeState,
    Reachability,
    Address,
    AuthConfig,
    ContainerState,
    ContainerSummaryInner,
    RestartPolicy,
    HostConfig,
    ImageSummary,
    Network,
    ServiceSpec,
    Swarm,
    SystemInfo,
    SystemVersion,
} from "../../packages/bollard-stubs/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn testEnums(): !void {
    assertTrue(std.mem.eql(u8, ContainerStateStatusEnum.RUNNING.asStr(), "running"), "RUNNING asStr");
    assertTrue(ContainerStateStatusEnum.fromStr("exited").? == ContainerStateStatusEnum.EXITED, "EXITED fromStr");
    assertTrue(ContainerStateStatusEnum.fromStr("unknown") == null, "unknown status null");

    assertTrue(std.mem.eql(u8, HealthStatusEnum.HEALTHY.asStr(), "healthy"), "HEALTHY asStr");
    assertTrue(HealthStatusEnum.fromStr("unhealthy").? == HealthStatusEnum.UNHEALTHY, "UNHEALTHY fromStr");

    assertTrue(std.mem.eql(u8, MountTypeEnum.BIND.asStr(), "bind"), "BIND asStr");
    assertTrue(MountTypeEnum.fromStr("tmpfs").? == MountTypeEnum.TMPFS, "TMPFS fromStr");

    assertTrue(std.mem.eql(u8, RestartPolicyNameEnum.UNLESS_STOPPED.asStr(), "unless-stopped"), "unless-stopped asStr");
    assertTrue(RestartPolicyNameEnum.fromStr("always").? == RestartPolicyNameEnum.ALWAYS, "always fromStr");

    assertTrue(std.mem.eql(u8, NodeState.READY.asStr(), "ready"), "NodeState READY");
    assertTrue(std.mem.eql(u8, Reachability.REACHABLE.asStr(), "reachable"), "Reachability REACHABLE");
}

fn testCoreModels(): !void {
    assertTrue(std.mem.eql(u8, DOCKER_API_STUB_VERSION, "1.41.0"), "stub version 1.41.0");

    let addr = Address.default();
    addr.addr = "172.17.0.2";
    addr.prefix_len = 16;
    assertTrue(std.mem.eql(u8, addr.addr.?, "172.17.0.2"), "Address.addr");
    assertTrue(addr.prefix_len.? == 16, "Address.prefix_len");
    assertTrue(Address.fieldCount() == 2, "Address fieldCount");

    let auth = AuthConfig.default();
    auth.username = "builder";
    auth.serveraddress = "ghcr.io";
    assertTrue(std.mem.eql(u8, auth.username.?, "builder"), "AuthConfig.username");

    let state = ContainerState.default();
    state.status = ContainerStateStatusEnum.RUNNING;
    state.running = true;
    state.pid = 4242;
    assertTrue(state.running.?, "ContainerState.running");
    assertTrue(state.pid.? == 4242, "ContainerState.pid");

    let cs = ContainerSummaryInner.default();
    cs.id = "abc123def456";
    cs.image = "alpine:3.19";
    assertTrue(std.mem.eql(u8, cs.id.?, "abc123def456"), "ContainerSummary.id");

    let rp = RestartPolicy.default();
    rp.name = RestartPolicyNameEnum.ON_FAILURE;
    rp.maximum_retry_count = 5;
    assertTrue(rp.maximum_retry_count.? == 5, "RestartPolicy.maximum_retry_count");

    let hc = HostConfig.default();
    hc.privileged = false;
    hc.restart_policy = rp;
    assertTrue(!hc.privileged.?, "HostConfig.privileged");
    assertTrue(hc.restart_policy.?.maximum_retry_count.? == 5, "HostConfig.restart_policy");

    let img = ImageSummary.default();
    img.id = "sha256:deadbeef";
    img.size = 1048576;
    assertTrue(img.size == 1048576, "ImageSummary.size");

    let net = Network.default();
    net.name = "bridge";
    net.driver = "bridge";
    assertTrue(std.mem.eql(u8, net.name.?, "bridge"), "Network.name");

    let svc = ServiceSpec.default();
    svc.name = "web-frontend";
    assertTrue(std.mem.eql(u8, svc.name.?, "web-frontend"), "ServiceSpec.name");

    let sw = Swarm.default();
    sw.id = "swarm-01";
    assertTrue(std.mem.eql(u8, sw.id.?, "swarm-01"), "Swarm.id");

    let info = SystemInfo.default();
    info.ncpu = 96;
    assertTrue(info.ncpu.? == 96, "SystemInfo.ncpu");

    let ver = SystemVersion.default();
    ver.version = "24.0.7";
    ver.api_version = "1.41";
    assertTrue(std.mem.eql(u8, ver.api_version.?, "1.41"), "SystemVersion.api_version");
}

fn testJsonBuffer(alloc: std.mem.Allocator): !void {
    let jb = JsonBuffer.init();
    defer jb.deinit(alloc);
    try jb.beginObject(alloc);
    try jb.writeStringField(alloc, "Addr", "10.0.0.1");
    try jb.writeIntField(alloc, "PrefixLen", 24);
    try jb.writeBoolField(alloc, "Active", true);
    try jb.endObject(alloc);

    const out = try jb.toOwnedSlice(alloc);
    defer alloc.free(out);
    assertTrue(std.mem.eql(u8, out, "{\"Addr\":\"10.0.0.1\",\"PrefixLen\":24,\"Active\":true}"), "JsonBuffer output");

    const kv = KeyValue.init("env", "prod");
    assertTrue(std.mem.eql(u8, kv.key, "env"), "KeyValue key");
    assertTrue(std.mem.eql(u8, kv.value, "prod"), "KeyValue value");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testEnums();
    try testCoreModels();
    try testJsonBuffer(alloc);
    std.debug.print("PASS: testPkgBollardStubs (3/3 test groups passed)\n", .{});
}
