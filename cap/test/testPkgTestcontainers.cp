// Comprehensive test suite for packages/testcontainers (testcontainers@0.29.2 pure-CP port)

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    ContainerPort, PortMapping, Ports, Mount, MountTmpfsOptions, AccessMode,
    NetworkAttachment, Healthcheck, HealthStatus, LogFrame, LogStream, LoggingConsumer,
    LogWaitStrategy, HttpWaitStrategy, HttpProbeResponse, WaitFor, CmdWaitFor,
    TcConfig, DockerEndpoint, CopyToContainer, CopyToContainerCollection, TarArchiveBuilder,
    ImageReference, ExecCommand, ReuseDirective, ContainerRequest,
    GenericBuildableImage, DockerClient, ContainerRunner, Watchdog,
    LocalComposeOptions, ComposeFileModel, ComposeOrchestrator,
    DockerHostConfig, DockerApiPaths, HostResolver, ReuseEvaluator,
    RyukSession, HttpProbeCodec, sanitizeContainerPath, verifyTarHeaderChecksum,
    ExtendedTarArchive, PipelineRunner, PipelineTrace, PullPolicy,
    ParsedOciImage, RegistryCredential, RegistryAuthStore, ContainerInspectSnapshot,
    wildcardMatch, CompositeWaitStrategy, WaitEvaluationContext,
    stripAnsiCodes, SyncLogReader, RingLogBuffer, DockerCliBuilder,
    jsonExtractString, JsonObjectBuilder, ExecSession, Ipv4Cidr, NetworkDnsTable,
    EphemeralPortAllocator, ParsedDockerfile, expandComposeTemplate, DockerTlsConfig,
    DiagnosticRecorder, EnvMap, LayeredConfigResolver, DockerHttpRequest,
    LocalImageStore, LifecycleStateMachine, VolumeRegistry, HostPortExposer,
    DockerApiVersion, negotiateApiVersion, ImageRequestBuilder, ShellExecHelper,
    parseComposePsNdjson, TestSession, HelloWorldImage, parseDotEnv,
    DockerIgnoreMatcher, CapabilitySet, DockerEventBus, parseMemoryBytes,
    parseDurationMs, OciPlatform, OciImageIndex, ContainerRequestDiff,
    LabelSet, parsePortMappingSpec, ConnectionUriBuilder, ContainerPsTable,
    ContainerTopology, HealthcheckPoller, simulateHealthSequence,
} from "../../packages/testcontainers/src/index.cp";

fn assertEq(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Ports & Mounts & Healthcheck
    const cp = ContainerPort.parse("5432/tcp")?;
    assertEq(cp.asU16() == 5432 && cp.isTcp(), "ContainerPort parse");
    const pm = parsePortMappingSpec("127.0.0.1:15432:5432/tcp")?;
    assertEq(pm.host_port == 15432 && pm.container_port.asU16() == 5432, "parsePortMappingSpec");

    let mount = Mount.tmpfsMount(alloc, "/tmp/data")?;
    defer mount.deinit(alloc);
    * = mount.withTmpfsOptions(MountTmpfsOptions{ size_bytes: 64 * 1024 * 1024 });
    mount.validate()?;

    let hc = Healthcheck.cmdShell(alloc, "pg_isready -U postgres")?;
    defer hc.deinit(alloc);
    * = hc.withIntervalMs(500).withRetries(3).withStartPeriodMs(1000);
    let poller = HealthcheckPoller.fromHealthcheck(&hc, 10_000);
    const codes: [3]i64 = [1, 1, 0];
    assertEq(simulateHealthSequence(&poller, &codes) == .Healthy, "healthcheck start period + healthy");

    // 2. Docker multiplexed LogFrame + ANSI stripping + LogWaitStrategy
    let frame1 = LogFrame.stdout(alloc, "\x1b[32mREADY\x1b[0m on port 8080\n")?;
    defer frame1.deinit(alloc);
    let wire_buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer wire_buf.deinit(alloc);
    frame1.encodeDockerFrame(&wire_buf, alloc)?;
    let decoded_stream = LogFrame.decodeDockerStream(alloc, wire_buf.items)?;
    defer decoded_stream.deinit(alloc);
    assertEq(decoded_stream.len() == 1, "decoded 1 docker log frame");
    const stripped = stripAnsiCodes(alloc, decoded_stream.frames.items[0].payload)?;
    defer alloc.free(stripped);
    assertEq(strEq(stripped, "READY on port 8080\n"), "ANSI stripped");
    assertEq(wildcardMatch("READY*8080", "READY on port 8080"), "wildcardMatch");

    // 3. Tar archive build/extract + checksum + path traversal guard
    let tar = TarArchiveBuilder.init();
    defer tar.deinit(alloc);
    tar.addFile(alloc, "/etc/app/config.toml", "port = 8080\n", 0o644)?;
    const tar_bytes = tar.finish(alloc)?;
    defer alloc.free(tar_bytes);
    assertEq(verifyTarHeaderChecksum(tar_bytes), "tar header checksum valid");
    let extracted = TarArchiveBuilder.extractAll(alloc, tar_bytes)?;
    defer {
        for (*e of extracted.items) e.deinit(alloc);
        extracted.deinit(alloc);
    }
    assertEq(extracted.items.len == 1 && strEq(extracted.items[0].path, "etc/app/config.toml"), "tar extract path");
    const clean = sanitizeContainerPath(alloc, "///etc/./app//cfg.json")?;
    defer alloc.free(clean);
    assertEq(strEq(clean, "etc/app/cfg.json"), "sanitizeContainerPath");

    // 4. ContainerRequest + PipelineRunner + Reuse + Watchdog + ConnectionUriBuilder
    let client = DockerClient.defaultClient(alloc)?;
    defer client.deinit(alloc);
    let watchdog = Watchdog.init();
    defer watchdog.deinit(alloc);
    let runner = PipelineRunner.init(&client, &watchdog, .IfMissing);

    let builder = ImageRequestBuilder.init(alloc, "postgres", "16-alpine")?;
    * = builder.withEnvVar("POSTGRES_PASSWORD", "secret")?;
    * = builder.withExposedPort(ContainerPort.tcp(5432))?;
    * = builder.withReuse(.CurrentSession);
    let req = builder.build();
    defer req.deinit(alloc);

    let trace1 = PipelineTrace.init();
    defer trace1.deinit(alloc);
    let c1 = runner.startWithTrace(alloc, &req, null, &trace1)?;
    defer c1.deinit(alloc);
    assertEq(c1.isRunning()?, "container c1 running");
    assertEq(!trace1.reused_existing, "first run not reused");

    let uri_b = ConnectionUriBuilder.fromContainer(alloc, "postgres", &c1, ContainerPort.tcp(5432))?;
    defer uri_b.deinit(alloc);
    uri_b.setCredentials(alloc, "postgres", "secret")?;
    uri_b.setPath(alloc, "testdb")?;
    const uri = uri_b.build(alloc)?;
    defer alloc.free(uri);
    assertEq(std.mem.indexOf(u8, uri, "postgres://postgres:secret@127.0.0.1:") != null, "connection URI");

    // Second run with same request hits reuse cache!
    let trace2 = PipelineTrace.init();
    defer trace2.deinit(alloc);
    let c2 = runner.startWithTrace(alloc, &req, null, &trace2)?;
    defer c2.deinit(alloc);
    assertEq(trace2.reused_existing && strEq(c1.id(), c2.id()), "reuse cache hit");

    // 5. Docker Compose YAML parsing + topological sort + orchestrator
    const compose_yaml =
        \\services:
        \\  app:
        \\    image: myorg/app:${APP_TAG:-1.0}
        \\    ports:
        \\      - "8080:80"
        \\    depends_on:
        \\      - db
        \\  db:
        \\    image: postgres:16-alpine
        \\    ports:
        \\      - "5432"
        \\
    ;
    let orch = ComposeOrchestrator.init(&client);
    let stack = orch.upFromYaml(alloc, "myproj", compose_yaml, [])?;
    defer stack.deinit(alloc);
    assertEq(stack.serviceCount() == 2, "compose started 2 services");
    assertEq(stack.serviceHostPort(alloc, "app", ContainerPort.tcp(80))? == 8080, "compose mapped port 8080");

    // 6. OCI Image parsing, HTTP probe codec, Dockerfile parser, .dockerignore, quotas
    let oci = ParsedOciImage.parse(alloc, "postgres:16-alpine")?;
    defer oci.deinit(alloc);
    assertEq(strEq(oci.registry, "docker.io") && strEq(oci.repository, "library/postgres"), "OCI canonical");

    let http_resp = HttpProbeCodec.decodeResponse(alloc, "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n\r\nhealthy")?;
    defer http_resp.deinit(alloc);
    assertEq(http_resp.status_code == 200 && strEq(http_resp.body, "healthy"), "HTTP probe decode");

    let df = ParsedDockerfile.parse(alloc, "FROM rust:1.80 AS builder\nWORKDIR /app\nEXPOSE 8080/tcp\nFROM debian:bookworm-slim\n")?;
    defer df.deinit(alloc);
    assertEq(df.stageCount() == 2 && df.findStageByAlias("builder").? == 0, "multi-stage Dockerfile");

    let ign = DockerIgnoreMatcher.parse(alloc, "target/\n*.log\n!important.log\n")?;
    defer ign.deinit(alloc);
    assertEq(ign.shouldIgnore("debug.log", false), "dockerignore *.log");
    assertEq(!ign.shouldIgnore("important.log", false), "dockerignore !important.log");

    assertEq(parseMemoryBytes("512m")? == 512 * 1024 * 1024, "parseMemoryBytes 512m");
    assertEq(parseDurationMs("30s")? == 30_000, "parseDurationMs 30s");

    // 7. Ryuk protocol & HostResolver & Capabilities & API negotiation
    let ryuk = RyukSession.init(alloc, "sess-42")?;
    defer ryuk.deinit(alloc);
    const ryuk_line = ryuk.encodeRegistrationLine(alloc)?;
    defer alloc.free(ryuk_line);
    assertEq(std.mem.indexOf(u8, ryuk_line, "org.testcontainers.sessionId") != null, "ryuk filter encoded");
    assertEq(ryuk.recordAck("ACK\n"), "ryuk ACK");

    const api_ver = negotiateApiVersion(
        DockerApiVersion.parse("1.44")?,
        DockerApiVersion.parse("1.47")?,
        DockerApiVersion.parse("1.24")?,
    )?;
    assertEq(api_ver.major == 1 && api_ver.minor == 44, "API negotiation");

    let caps = CapabilitySet.dockerDefault(alloc)?;
    defer caps.deinit(alloc);
    caps.add(alloc, "CAP_SYS_PTRACE")?;
    assertEq(caps.has("SYS_PTRACE"), "cap add");

    std.debug.print("PASS: testPkgTestcontainers (all assertions passed)\n", .{});
}
