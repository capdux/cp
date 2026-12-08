// Comprehensive test suite for `packages/bollard` (crates.io/bollard@0.22.0)

const std = @import("std");
import {
    API_DEFAULT_VERSION,
    DEFAULT_SOCKET,
    DEFAULT_TCP_ADDRESS,
    ClientVersion,
    ClientType,
    ClientTypeKind,
    QueryBuilder,
    escapeSegmentAlloc,
    escapeReferenceAlloc,
    encodeQueryComponentAlloc,
    percentDecodeAlloc,
    checkDotSegments,
    BollardErrorKind,
    DockerCredentials,
    DockerCredentialsHeader,
    DockerCredentialsHeaderKind,
    RegistryCredentialEntry,
    Docker,
    LogOutputKind,
    encodeMultiplexedFrameAlloc,
    NewlineLogOutputDecoder,
    StreamFraming,
    JsonLineDecoder,
    parseDockerCliConfig,
    parseContextMeta,
    ListContainersOptionsBuilder,
    CreateContainerOptionsBuilder,
    HostConfigBuilder,
    ContainerCreateBodyBuilder,
    StopContainerOptionsBuilder,
    RemoveContainerOptionsBuilder,
    LogsOptionsBuilder,
    StatsOptionsBuilder,
    buildListContainersRequest,
    buildCreateContainerRequest,
    buildStartContainerRequest,
    buildStopContainerRequest,
    buildRemoveContainerRequest,
    buildLogsRequest,
    buildStatsRequest,
    ListImagesOptionsBuilder,
    BuildImageOptionsBuilder,
    buildListImagesRequest,
    buildTagImageRequest,
    buildRemoveImageRequest,
    NetworkCreateRequest,
    buildCreateNetworkRequest,
    VolumeCreateRequest,
    buildCreateVolumeRequest,
    CreateExecOptions,
    buildCreateExecRequest,
    buildPingRequest,
    buildVersionRequest,
    buildInfoRequest,
    formatByteSizeAlloc,
    parseDockerfile,
    DockerfileInstructionKind,
    PatternMatcher,
    matchPathPattern,
    validatePatternSyntax,
    ProtoWriter,
    ProtoReader,
    WIRE_VARINT,
    WIRE_LEN,
    DiffCopyPacket,
    DiffCopyPacketType,
    encodeDiffCopyPacketAlloc,
    decodeDiffCopyPacketAlloc,
    LlbSourceOp,
    LlbExecOp,
    computeLlbOpDigestAlloc,
    LlbGraph,
    LlbMount,
    LlbCacheSharing,
    LlbMkfileAction,
    BuildProgressTracker,
    StatusVertex,
    TrackedVertexPhase,
    ImageExporterOutput,
    ImageExporterOCIOutputCompression,
    BuildkitDaemonDriver,
    MobyDriver,
} from "../../packages/bollard/src/index";

fn expect(cond: bool, msg: []const u8): !void {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return error.TestAssertionFailed;
    }
}

fn expectStrEq(actual: []const u8, expected: []const u8, msg: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("FAIL ({s}): expected '{s}', got '{s}'\n", .{ msg, expected, actual });
        return error.TestAssertionFailed;
    }
}

fn testClientVersionAndUri(alloc: std.mem.Allocator): !void {
    // ClientVersion parsing & comparison
    const v145 = ClientVersion.parse("1.45") orelse return error.TestAssertionFailed;
    try expect(v145.major_version == 1 and v145.minor_version == 45, "parse 1.45");
    const v147 = ClientVersion.parse("1.47") orelse return error.TestAssertionFailed;
    try expect(v145.isLessThan(v147), "1.45 < 1.47");
    try expect(!v147.isLessThan(v145), "!(1.47 < 1.45)");
    try expect(ClientVersion.parse("bad") == null, "invalid version returns null");

    const fmt_ver = try v145.formatAlloc(alloc);
    defer alloc.free(fmt_ver);
    try expectStrEq(fmt_ver, "1.45", "ClientVersion.formatAlloc");
    try expect(API_DEFAULT_VERSION.major_version == 1 and API_DEFAULT_VERSION.minor_version >= 40, "API_DEFAULT_VERSION");

    // URI escaping & percent decoding
    const seg = try escapeSegmentAlloc(alloc, "my container/v1");
    defer alloc.free(seg);
    try expectStrEq(seg, "my%20container%2Fv1", "escapeSegmentAlloc");

    const ref_s = try escapeReferenceAlloc(alloc, "library/alpine:3.20");
    defer alloc.free(ref_s);
    try expect(std.mem.indexOf(u8, ref_s, "alpine") != null, "escapeReferenceAlloc contains alpine");

    const q = try encodeQueryComponentAlloc(alloc, "a=1&b=hello world");
    defer alloc.free(q);
    try expect(std.mem.indexOf(u8, q, "hello+world") != null, "encodeQueryComponentAlloc space as +");
    const decoded = try percentDecodeAlloc(alloc, seg);
    defer alloc.free(decoded);
    try expectStrEq(decoded, "my container/v1", "percentDecodeAlloc roundtrip");

    // Dot segment traversal guard
    let dot_err = try checkDotSegments(alloc, "/containers/../secrets");
    defer dot_err.deinit(alloc);
    try expect(dot_err.kind != .None, "dot segments rejected");

    let ok_err = try checkDotSegments(alloc, "/containers/json");
    defer ok_err.deinit(alloc);
    try expect(ok_err.kind == .None, "clean path accepted");

    // QueryBuilder
    let qb = QueryBuilder.init();
    defer qb.deinit(alloc);
    try qb.addBool(alloc, "all", true);
    try qb.addInt(alloc, "limit", 10);
    try qb.add(alloc, "name", "web app");
    const qs = try qb.toOwnedSlice(alloc);
    defer alloc.free(qs);
    try expect(std.mem.indexOf(u8, qs, "all=true") != null, "QueryBuilder all=true");
    try expect(std.mem.indexOf(u8, qs, "limit=10") != null, "QueryBuilder limit=10");
}

fn testAuthCredentials(alloc: std.mem.Allocator): !void {
    const creds = DockerCredentials.withUserPass("alice", "s3cr3t", "https://index.docker.io/v1/");
    try expect(!creds.isEmpty(), "credentials not empty");

    const json = try creds.toJsonAlloc(alloc);
    defer alloc.free(json);
    try expect(std.mem.indexOf(u8, json, "\"username\":\"alice\"") != null, "creds json username");
    try expect(std.mem.indexOf(u8, json, "\"password\":\"s3cr3t\"") != null, "creds json password");

    const hdr_val = try creds.encodeHeaderAlloc(alloc);
    defer alloc.free(hdr_val);
    try expect(hdr_val.len > 10, "base64url encoded header non-empty");

    const hdr = DockerCredentialsHeader.fromAuth(creds);
    try expect(hdr.kind == .Auth, "DockerCredentialsHeader.Auth");
    const hname = hdr.headerName() orelse return error.TestAssertionFailed;
    try expectStrEq(hname, "X-Registry-Auth", "X-Registry-Auth header name");

    const entries: [1]RegistryCredentialEntry = [
        RegistryCredentialEntry {
            registry: "ghcr.io",
            credentials: DockerCredentials.withIdentityToken("tok-123", "ghcr.io"),
        },
    ];
    const cfg_hdr = DockerCredentialsHeader.fromConfig(entries[0..]);
    try expect(cfg_hdr.kind == .Config, "DockerCredentialsHeader.Config");
    const cfg_name = cfg_hdr.headerName() orelse return error.TestAssertionFailed;
    try expectStrEq(cfg_name, "X-Registry-Config", "X-Registry-Config header name");
    const cfg_val = (try cfg_hdr.encodeValueAlloc(alloc)) orelse return error.TestAssertionFailed;
    defer alloc.free(cfg_val);
    try expect(cfg_val.len > 10, "config header encoded");
}

fn testDockerClientAndRequests(alloc: std.mem.Allocator): !void {
    let conn = try Docker.connectWithHttp(alloc, "http://127.0.0.1:2375", 60, API_DEFAULT_VERSION);
    defer conn.docker.deinit(alloc);
    defer conn.err.deinit(alloc);
    try expect(conn.ok and conn.err.kind == .None, "connectWithHttp ok");
    try expect(conn.docker.timeoutSecs() == 60, "timeout 60");

    // Version negotiation
    let neg_err = conn.docker.negotiateVersionFromServer("1.43");
    try expect(neg_err.kind == .None, "negotiate 1.43 ok");
    try expect(conn.docker.clientVersion().minor_version == 43, "negotiated down to 1.43");

    try conn.docker.addCustomHeader(alloc, "X-Trace-Id", "trace-99");

    // Container list & create builders + request builders
    const list_opts = ListContainersOptionsBuilder.init().all(true).limit(25).size(true).build();
    let list_req = try buildListContainersRequest(alloc, &conn.docker, list_opts);
    defer list_req.request.deinit(alloc);
    defer list_req.err.deinit(alloc);
    try expect(list_req.err.kind == .None, "buildListContainersRequest ok");
    try expect(std.mem.indexOf(u8, list_req.request.uri, "/containers/json") != null, "list containers uri");
    try expect(std.mem.indexOf(u8, list_req.request.uri, "all=true") != null, "list containers all=true");

    const create_opts = CreateContainerOptionsBuilder.init().name("cp-nginx").platform("linux/amd64").build();
    const hc = HostConfigBuilder.init().autoRemove(true).privileged(false).networkMode("bridge").build();
    const body = ContainerCreateBodyBuilder.init().image("nginx:alpine").hostname("web01").hostConfig(hc).build();
    let create_req = try buildCreateContainerRequest(alloc, &conn.docker, create_opts, body);
    defer create_req.request.deinit(alloc);
    defer create_req.err.deinit(alloc);
    try expect(create_req.err.kind == .None, "buildCreateContainerRequest ok");
    try expect(std.mem.indexOf(u8, create_req.request.uri, "/containers/create") != null, "create container uri");
    try expect(std.mem.indexOf(u8, create_req.request.body.bytes, "nginx:alpine") != null, "create container body image");

    let start_req = try buildStartContainerRequest(alloc, &conn.docker, "cp-nginx", null);
    defer start_req.request.deinit(alloc);
    defer start_req.err.deinit(alloc);
    try expect(start_req.err.kind == .None, "buildStartContainerRequest ok");

    const stop_opts = StopContainerOptionsBuilder.init().timeout(15).build();
    let stop_req = try buildStopContainerRequest(alloc, &conn.docker, "cp-nginx", stop_opts);
    defer stop_req.request.deinit(alloc);
    defer stop_req.err.deinit(alloc);
    try expect(stop_req.err.kind == .None, "buildStopContainerRequest ok");

    const rm_opts = RemoveContainerOptionsBuilder.init().force(true).volumes(true).build();
    let rm_req = try buildRemoveContainerRequest(alloc, &conn.docker, "cp-nginx", rm_opts);
    defer rm_req.request.deinit(alloc);
    defer rm_req.err.deinit(alloc);
    try expect(rm_req.err.kind == .None, "buildRemoveContainerRequest ok");

    const log_opts = LogsOptionsBuilder.init().stdout(true).stderr(true).timestamps(true).build();
    let log_req = try buildLogsRequest(alloc, &conn.docker, "cp-nginx", log_opts);
    defer log_req.request.deinit(alloc);
    defer log_req.err.deinit(alloc);
    try expect(log_req.err.kind == .None, "buildLogsRequest ok");

    const stat_opts = StatsOptionsBuilder.init().stream(false).oneShot(true).build();
    let stat_req = try buildStatsRequest(alloc, &conn.docker, "cp-nginx", stat_opts);
    defer stat_req.request.deinit(alloc);
    defer stat_req.err.deinit(alloc);
    try expect(stat_req.err.kind == .None, "buildStatsRequest ok");

    // Image / Network / Volume / Exec / System request builders
    const img_list_opts = ListImagesOptionsBuilder.init().all(true).build();
    let img_req = try buildListImagesRequest(alloc, &conn.docker, img_list_opts);
    defer img_req.request.deinit(alloc);
    defer img_req.err.deinit(alloc);
    try expect(img_req.err.kind == .None, "buildListImagesRequest ok");

    const net_create = NetworkCreateRequest { name: "cp-net", driver: "bridge" };
    let net_req = try buildCreateNetworkRequest(alloc, &conn.docker, net_create);
    defer net_req.request.deinit(alloc);
    defer net_req.err.deinit(alloc);
    try expect(net_req.err.kind == .None, "buildCreateNetworkRequest ok");

    const vol_create = VolumeCreateRequest { name: "cp-vol", driver: "local" };
    let vol_req = try buildCreateVolumeRequest(alloc, &conn.docker, vol_create);
    defer vol_req.request.deinit(alloc);
    defer vol_req.err.deinit(alloc);
    try expect(vol_req.err.kind == .None, "buildCreateVolumeRequest ok");

    const exec_cmd: [2][]const u8 = [ "sh", "-c" ];
    const exec_opts = CreateExecOptions { attach_stdout: true, cmd: exec_cmd[0..] };
    let exec_req = try buildCreateExecRequest(alloc, &conn.docker, "cp-nginx", exec_opts);
    defer exec_req.request.deinit(alloc);
    defer exec_req.err.deinit(alloc);
    try expect(exec_req.err.kind == .None, "buildCreateExecRequest ok");

    let ping_req = try buildPingRequest(alloc, &conn.docker);
    defer ping_req.request.deinit(alloc);
    defer ping_req.err.deinit(alloc);
    try expect(ping_req.err.kind == .None, "buildPingRequest ok");

    let ver_req = try buildVersionRequest(alloc, &conn.docker);
    defer ver_req.request.deinit(alloc);
    defer ver_req.err.deinit(alloc);
    try expect(ver_req.err.kind == .None, "buildVersionRequest ok");

    let info_req = try buildInfoRequest(alloc, &conn.docker);
    defer info_req.request.deinit(alloc);
    defer info_req.err.deinit(alloc);
    try expect(info_req.err.kind == .None, "buildInfoRequest ok");

    // Byte formatting helper
    const sz = try formatByteSizeAlloc(alloc, 1048576);
    defer alloc.free(sz);
    try expect(sz.len > 0, "formatByteSizeAlloc non-empty");
}

fn testStreamDecodersAndContext(alloc: std.mem.Allocator): !void {
    // Multiplexed Docker log frame encode & decode
    const frame1 = try encodeMultiplexedFrameAlloc(alloc, .StdOut, "hello stdout\n");
    defer alloc.free(frame1);
    const frame2 = try encodeMultiplexedFrameAlloc(alloc, .StdErr, "warn stderr\n");
    defer alloc.free(frame2);

    let log_buf = std.ArrayList(u8).empty;
    defer log_buf.deinit(alloc);
    try log_buf.appendSlice(alloc, frame1);
    try log_buf.appendSlice(alloc, frame2);

    let log_dec = NewlineLogOutputDecoder.init(.Multiplexed, false);
    let r1 = try log_dec.decode(alloc, &log_buf);
    try expect(r1.has_item and r1.err.kind == .None, "decode frame1 ok");
    defer r1.item.deinit(alloc);
    try expect(r1.item.isStdOut(), "frame1 is StdOut");
    try expectStrEq(r1.item.asBytes(), "hello stdout\n", "frame1 message");

    let r2 = try log_dec.decode(alloc, &log_buf);
    try expect(r2.has_item and r2.err.kind == .None, "decode frame2 ok");
    defer r2.item.deinit(alloc);
    try expect(r2.item.isStdErr(), "frame2 is StdErr");
    try expectStrEq(r2.item.asBytes(), "warn stderr\n", "frame2 message");

    // JSON line stream decoder
    let jbuf = std.ArrayList(u8).empty;
    defer jbuf.deinit(alloc);
    try jbuf.appendSlice(alloc, "{\"status\":\"Pulling\"}\r\n{\"status\":\"Done\"}\n");
    let jdec = JsonLineDecoder.init();
    let jr1 = try jdec.decode(alloc, &jbuf);
    try expect(jr1.has_item and jr1.err.kind == .None, "JsonLineDecoder 1 ok");
    defer alloc.free(jr1.json_slice);
    let jr2 = try jdec.decode(alloc, &jbuf);
    try expect(jr2.has_item and jr2.err.kind == .None, "JsonLineDecoder 2 ok");
    defer alloc.free(jr2.json_slice);

    // Docker CLI config & context metadata parsing
    let cli_cfg = try parseDockerCliConfig(alloc, "{\"currentContext\":\"colima\"}");
    defer cli_cfg.deinit(alloc);
    try expect(cli_cfg.current_context != null, "parsed currentContext");
    try expectStrEq(cli_cfg.current_context.?, "colima", "currentContext == colima");

    let ctx_meta_opt = try parseContextMeta(alloc, "{\"Name\":\"colima\",\"Endpoints\":{\"docker\":{\"Host\":\"unix:///tmp/colima.sock\"}}}");
    try expect(ctx_meta_opt != null, "parsed context meta");
    let ctx_meta = ctx_meta_opt.?;
    defer ctx_meta.deinit(alloc);
    try expect(ctx_meta.docker_host != null, "parsed docker_host");
    try expectStrEq(ctx_meta.docker_host.?, "unix:///tmp/colima.sock", "docker_host match");
}

fn testBuildkitGrpcSubsystems(alloc: std.mem.Allocator): !void {
    // 1. Dockerfile parser
    const df_src =
        "FROM rust:1.82 AS builder\n" ++
        "WORKDIR /app\n" ++
        "COPY . .\n" ++
        "RUN cargo build --release\n" ++
        "FROM debian:bookworm-slim AS runtime\n" ++
        "COPY --from=builder /app/target/release/app /usr/local/bin/app\n" ++
        "ENTRYPOINT [\"/usr/local/bin/app\"]\n";
    let parsed = try parseDockerfile(alloc, df_src);
    defer parsed.deinit(alloc);
    try expect(parsed.stages.items.len == 2, "2 Dockerfile stages");
    try expect(parsed.instructions.items.len == 7, "7 Dockerfile instructions");
    try expectStrEq(parsed.stages.items[0].alias.?, "builder", "stage 0 alias");
    try expectStrEq(parsed.stages.items[1].alias.?, "runtime", "stage 1 alias");

    // 2. .dockerignore PatternMatcher
    try expect(validatePatternSyntax("**/*.log"), "valid pattern syntax");
    try expect(matchPathPattern("src/*.rs", "src/main.rs"), "matchPathPattern glob");
    let pm_res = try PatternMatcher.fromDockerignoreText(alloc, "target\n*.log\n!important.log\n");
    defer pm_res.matcher.deinit(alloc);
    try expect(pm_res.ok and pm_res.has_matcher, "PatternMatcher compiled ok");
    try expect(pm_res.matcher.matchesOrParent("target/debug/app"), "target ignored");
    try expect(pm_res.matcher.matchesOrParent("debug.log"), "*.log ignored");
    try expect(!pm_res.matcher.matchesOrParent("important.log"), "!important.log un-ignored");
    try expect(!pm_res.matcher.matchesOrParent("src/lib.rs"), "src/lib.rs not ignored");

    // 3. Protobuf wire encoder / decoder + DiffCopyPacket roundtrip
    let pw = ProtoWriter.init();
    defer pw.deinit(alloc);
    try pw.writeU32Field(alloc, 1, 42);
    try pw.writeStringField(alloc, 2, "bollard-grpc");
    const wire = try pw.toOwnedSlice(alloc);
    defer alloc.free(wire);
    let pr = ProtoReader.init(wire);
    const t1 = pr.readTag() orelse return error.TestAssertionFailed;
    try expect(t1.field_num == 1 and t1.wire_type == WIRE_VARINT, "proto tag 1");
    const v1 = pr.readVarint() orelse return error.TestAssertionFailed;
    try expect(v1 == 42, "proto val 1 == 42");
    const t2 = pr.readTag() orelse return error.TestAssertionFailed;
    try expect(t2.field_num == 2 and t2.wire_type == WIRE_LEN, "proto tag 2");
    const v2 = pr.readBytes() orelse return error.TestAssertionFailed;
    try expectStrEq(v2, "bollard-grpc", "proto val 2");

    const pkt_payload = try alloc.dupe(u8, "chunk-bytes");
    defer alloc.free(pkt_payload);
    const pkt = DiffCopyPacket {
        packet_type: .PacketData,
        id: 7,
        data: pkt_payload,
    };
    const enc_pkt = try encodeDiffCopyPacketAlloc(alloc, &pkt);
    defer alloc.free(enc_pkt);
    const dec_pkt_opt = try decodeDiffCopyPacketAlloc(alloc, enc_pkt);
    try expect(dec_pkt_opt != null, "decodeDiffCopyPacketAlloc non-null");
    let dec_pkt = dec_pkt_opt.?;
    defer dec_pkt.deinit(alloc);
    try expect(dec_pkt.packet_type == .PacketData and dec_pkt.id == 7, "DiffCopyPacket type & id");
    try expectStrEq(dec_pkt.data, "chunk-bytes", "DiffCopyPacket payload");

    // 4. LLB Graph + SHA256 Op Digest
    let graph = LlbGraph.init();
    defer graph.deinit(alloc);
    const base_idx = try graph.addImageSource(alloc, "alpine:3.20", null);
    const mk_idx = try graph.addMkfile(alloc, base_idx, LlbMkfileAction {
        path: "/etc/motd",
        mode: 0o644,
        data: "hello cp\n",
    });
    try expect(graph.nodeCount() == 2, "LLB graph has 2 nodes");
    const dig = graph.nodeDigest(mk_idx) orelse return error.TestAssertionFailed;
    try expect(std.mem.startsWith(u8, dig, "sha256:"), "LLB digest starts with sha256:");
    let def = try graph.marshalAlloc(alloc);
    defer def.deinit(alloc);
    try expect(def.opCount() >= 2, "LLB marshaled definition has >=2 ops");

    const src_op = LlbSourceOp.dockerImage("alpine:3.20");
    const op_bytes = try src_op.encodeOpAlloc(alloc);
    defer alloc.free(op_bytes);
    const op_dig = try computeLlbOpDigestAlloc(alloc, op_bytes);
    defer alloc.free(op_dig);
    try expect(std.mem.startsWith(u8, op_dig, "sha256:"), "computeLlbOpDigestAlloc sha256 prefix");

    // 5. BuildProgressTracker
    let tracker = BuildProgressTracker.init();
    defer tracker.deinit(alloc);
    const vtx = StatusVertex {
        digest: "sha256:abc123",
        name: "[stage-0 1/2] FROM alpine:3.20",
        started_unix_ns: 1000000000,
        completed_unix_ns: 1450000000,
        cached: true,
    };
    * = try tracker.applyVertex(alloc, vtx);
    const summary = tracker.summarize();
    try expect(summary.total_steps == 1 and summary.cached_steps == 1 and summary.succeeded(), "BuildProgressTracker summary");
    const plain = try tracker.renderPlainAlloc(alloc);
    defer alloc.free(plain);
    try expect(std.mem.indexOf(u8, plain, "CACHED") != null, "renderPlainAlloc shows CACHED");

    // 6. Export & Driver types
    let out = ImageExporterOutput.init("out.tar");
    defer out.deinit(alloc);
    out.setOciMediatypes(true);
    try out.addAnnotation(alloc, "org.opencontainers.image.title", "demo");
    let bkd_res = try BuildkitDaemonDriver.init(alloc, "unix:///run/buildkit/buildkitd.sock");
    defer bkd_res.driver.deinit(alloc);
    try expect(bkd_res.ok, "BuildkitDaemonDriver unix ok");
    let moby_conn = try Docker.connectWithHttp(alloc, "http://127.0.0.1:2375", 30, API_DEFAULT_VERSION);
    defer moby_conn.docker.deinit(alloc);
    defer moby_conn.err.deinit(alloc);
    const moby = MobyDriver.init(&moby_conn.docker);
    try expect(moby.docker.timeoutSecs() == 30, "MobyDriver wraps docker");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    try testClientVersionAndUri(alloc);
    try testAuthCredentials(alloc);
    try testDockerClientAndRequests(alloc);
    try testStreamDecodersAndContext(alloc);
    try testBuildkitGrpcSubsystems(alloc);

    std.debug.print("testPkgBollard: ALL TESTS PASSED!\n", .{});
}
