// cap/test/testPkgGixTransport.cp — Comprehensive tests for gix-transport@0.63.0
import { test, expect } from "cap:test";
import { parse as parseUrl, Url } from "gix-url";
import { Credentials } from "gix-sec";
import {
    SliceReader,
    ByteBufferWriter,
    StreamingPeekableIter,
    PacketLineRef,
    textToBuf,
    flushToBuf,
    delimToBuf,
} from "gix-packetline";
import {
    Protocol,
    Service,
    WriteMode,
    MessageKind,
    ExtraParam,
    ErrorClass,
    IoErrorKind,
    AuthenticationRequired,
    TransportError,
    TransportErrorKind,
    Capabilities,
    Capability,
    detectHandshakeFromIter,
    V1_STOP_DELIMITERS,
    ExtendedPacketReader,
    RequestWriter,
    CommandCapability,
    AsyncTransportPhase,
    AsyncTransportState,
    ConnectMode,
    VirtualHost,
    parseVirtualHost,
    gitMessageConnect,
    GitConnection,
    ProgramKind,
    SshConnectOptions,
    SshInvocationErrorKind,
    buildClientFeatureCheckCommand,
    SpawnProcessOnDemand,
    sshConnect,
    fileConnect,
    singleQuoteForShell,
    ResolvedTransportKind,
    resolveConnectPlan,
    RedirectAction,
    schemeIsSafe,
    canReuseCredentials,
    reconcileBaseUrl,
    swapTails,
    appendUrl,
    parseWwwAuthenticateHeaders,
    FollowRedirects,
    ProxyAuthMethod,
    SslVersion,
    SslVersionRangeInclusive,
    HttpVersion,
    HttpOptions,
    CurlErrorKind,
    curlIsRetryable,
    PostBodyDataKind,
    HttpHeaderList,
    isValidAuthScheme,
    isValidAuthCredential,
    buildAuthorizationHeader,
    checkContentType,
    HttpRawResponse,
    HttpTransport,
} from "gix-transport";

const std = @import("std");

test("gix-transport: Protocol, Service, WriteMode, MessageKind, and Error classifications", () => {
    expect(Protocol.defaultVersion().eql(Protocol.V2)).toBe(true);
    expect(Protocol.V0.asUsize() == 0).toBe(true);
    expect(Protocol.V1.asUsize() == 1).toBe(true);
    expect(Protocol.V2.asUsize() == 2).toBe(true);
    expect(std.mem.eql(u8, Protocol.V2.asParamStr(), "version=2")).toBe(true);
    expect(Protocol.fromVersionLine("version 2").?.eql(Protocol.V2)).toBe(true);

    expect(std.mem.eql(u8, Service.UploadPack.asStr(), "git-upload-pack")).toBe(true);
    expect(std.mem.eql(u8, Service.UploadPack.asGitSubcommand(), "upload-pack")).toBe(true);
    expect(std.mem.eql(u8, Service.ReceivePack.asStr(), "git-receive-pack")).toBe(true);
    expect(std.mem.eql(u8, Service.ReceivePack.asGitSubcommand(), "receive-pack")).toBe(true);
    expect(Service.fromStr("git-upload-pack").?.eql(Service.UploadPack)).toBe(true);

    expect(WriteMode.defaultMode().isText()).toBe(true);
    expect(WriteMode.Binary.isBinary()).toBe(true);
    expect(PostBodyDataKind.fromWriteMode(WriteMode.Binary).eql(PostBodyDataKind.Unbounded)).toBe(true);
    expect(PostBodyDataKind.fromWriteMode(WriteMode.OneLfTerminatedLinePerWriteCall).eql(PostBodyDataKind.BoundedAndFitsIntoMemory)).toBe(true);

    const mk_flush = MessageKind.flush();
    expect(mk_flush.eql(MessageKind.fromPacketLineRef(PacketLineRef.flush()).?)).toBe(true);
    const mk_delim = MessageKind.delimiter();
    expect(mk_delim.eql(MessageKind.fromPacketLineRef(PacketLineRef.delimiter()).?)).toBe(true);

    const err_unauth = TransportError.authenticationUnsupported();
    expect(err_unauth.isUnsupported()).toBe(true);
    expect(!err_unauth.isCorrupted()).toBe(true);

    const err_ambig = TransportError.ambiguousPath("-arg");
    expect(err_ambig.isValidation()).toBe(true);

    const err_line = TransportError.expectedLine("version");
    expect(err_line.isCorrupted()).toBe(true);

    const err_io_pipe = TransportError.io(.BrokenPipe, "pipe broken");
    expect(!err_io_pipe.canRetry()).toBe(true);
    expect(err_io_pipe.canRetryLenient()).toBe(true);

    const err_io_timeout = TransportError.io(.TimedOut, "timed out");
    expect(err_io_timeout.canRetry()).toBe(true);
    expect(err_io_timeout.canRetryLenient()).toBe(true);

    const err_not_found = TransportError.io(.NotFound, "missing");
    expect(err_not_found.isNotFound()).toBe(true);

    const err_oom = TransportError.io(.OutOfMemory, "oom");
    expect(err_oom.isResourceExhausted()).toBe(true);
});

test("gix-transport: Capabilities V1/V2 parsing and version detection", () => {
    const alloc = std.testing.allocator;

    // V1 capabilities after NUL byte
    const v1_line = "0000000000000000000000000000000000000000 capabilities^{}\x00multi_ack thin-pack side-band-64k agent=git/2.40.0";
    let v1_res = Capabilities.fromBytes(alloc, v1_line);
    expect(v1_res.ok).toBe(true);
    defer v1_res.capabilities.deinit(alloc);
    expect(v1_res.delimiter_pos == 56).toBe(true);
    expect(v1_res.capabilities.contains("multi_ack")).toBe(true);
    expect(v1_res.capabilities.contains("side-band-64k")).toBe(true);
    expect(!v1_res.capabilities.contains("nonexistent")).toBe(true);
    const agent_cap = v1_res.capabilities.capability("agent").?;
    expect(std.mem.eql(u8, agent_cap.value().?, "git/2.40.0")).toBe(true);

    // V2 capabilities from lines
    const v2_lines = "version 2\nagent=git/2.42.0\nls-refs=unborn\nfetch=shallow filter wait-for-done\n";
    let v2_res = Capabilities.fromLines(alloc, v2_lines);
    expect(v2_res.ok).toBe(true);
    defer v2_res.capabilities.deinit(alloc);
    expect(v2_res.capabilities.contains("ls-refs")).toBe(true);
    const fetch_cap = v2_res.capabilities.capability("fetch").?;
    expect(fetch_cap.supports("shallow").?).toBe(true);
    expect(fetch_cap.supports("filter").?).toBe(true);
    expect(!fetch_cap.supports("ref-in-want").?).toBe(true);

    // Unsupported version 3 rejected
    const bad_v3 = Capabilities.fromLines(alloc, "version 3\nagent=foo\n");
    expect(!bad_v3.ok).toBe(true);
    expect(bad_v3.err.isUnsupported()).toBe(true);

    // Default V0 minimal capabilities
    let v0_caps = Capabilities.defaultMinimal(alloc);
    defer v0_caps.deinit(alloc);
    expect(v0_caps.contains("multi_ack_detailed")).toBe(true);
    expect(v0_caps.contains("side-band-64k")).toBe(true);
});

test("gix-transport: git daemon connect message framing and GitConnection V2 handshake", () => {
    const alloc = std.testing.allocator;

    let m1 = gitMessageConnect(alloc, Service.UploadPack, Protocol.V1, "hello/world", null, &.{});
    expect(m1.ok).toBe(true);
    defer m1.deinit(alloc);
    expect(std.mem.eql(u8, m1.bytes, "git-upload-pack hello/world\x00")).toBe(true);

    let m2 = gitMessageConnect(alloc, Service.UploadPack, Protocol.V2, "hello\\world", null, &.{});
    expect(m2.ok).toBe(true);
    defer m2.deinit(alloc);
    expect(std.mem.eql(u8, m2.bytes, "git-upload-pack hello\\world\x00\x00version=2\x00")).toBe(true);

    const extras: [2]ExtraParam = [
        ExtraParam.keyValue("key", "value"),
        ExtraParam.keyOnly("value-only"),
    ];
    let m3 = gitMessageConnect(alloc, Service.UploadPack, Protocol.V2, "/path/project.git", null, &extras);
    expect(m3.ok).toBe(true);
    defer m3.deinit(alloc);
    expect(std.mem.eql(u8, m3.bytes, "git-upload-pack /path/project.git\x00\x00version=2\x00key=value\x00value-only\x00")).toBe(true);

    const vh = VirtualHost.borrowed("example.org", 9418);
    let m4 = gitMessageConnect(alloc, Service.UploadPack, Protocol.V1, "repo.git", vh, &.{});
    expect(m4.ok).toBe(true);
    defer m4.deinit(alloc);
    expect(std.mem.eql(u8, m4.bytes, "git-upload-pack repo.git\x00host=example.org:9418\x00")).toBe(true);

    // Forbidden NUL/LF rejected
    let bad_path = gitMessageConnect(alloc, Service.UploadPack, Protocol.V1, "bad\npath", null, &.{});
    expect(!bad_path.ok).toBe(true);

    // Virtual host parsing
    let parsed_vh = parseVirtualHost(alloc, "git.example.com:9999");
    expect(parsed_vh.ok).toBe(true);
    defer parsed_vh.vhost.deinit(alloc);
    expect(std.mem.eql(u8, parsed_vh.vhost.host, "git.example.com")).toBe(true);
    expect(parsed_vh.vhost.port.? == 9999).toBe(true);

    // Full in-memory V2 handshake via GitConnection
    let server_wire = std.ArrayListUnmanaged(u8).empty;
    defer server_wire.deinit(alloc);
    let pbuf: [256]u8 = undefined;
    const l1 = textToBuf("version 2", &pbuf) catch unreachable;
    server_wire.appendSlice(alloc, l1) catch unreachable;
    const l2 = textToBuf("agent=git/2.44.0", &pbuf) catch unreachable;
    server_wire.appendSlice(alloc, l2) catch unreachable;
    const l3 = textToBuf("ls-refs=unborn", &pbuf) catch unreachable;
    server_wire.appendSlice(alloc, l3) catch unreachable;
    const fl = flushToBuf(&pbuf) catch unreachable;
    server_wire.appendSlice(alloc, fl) catch unreachable;

    let out_writer = ByteBufferWriter.init(alloc);
    defer out_writer.deinit();

    let conn = GitConnection(SliceReader, *ByteBufferWriter).init(
        alloc,
        SliceReader.init(server_wire.items),
        &out_writer,
        Protocol.V2,
        "/repo.git",
        null,
        ConnectMode.Daemon,
        false,
    ).?;
    defer conn.deinit();

    let hs = conn.handshake(Service.UploadPack, &.{});
    expect(hs.ok).toBe(true);
    defer hs.deinit(alloc);
    expect(hs.response.actual_protocol.eql(Protocol.V2)).toBe(true);
    expect(hs.response.capabilities.contains("ls-refs")).toBe(true);
    expect(hs.response.refs == null).toBe(true);
    expect(out_writer.asSlice().len > 0).toBe(true);

    // AsyncTransportState lifecycle
    let astate = AsyncTransportState.init(Protocol.V2, true, false);
    expect(!astate.beginRequest().ok).toBe(true);
    astate.beginHandshake(Service.UploadPack);
    astate.completeHandshake(Protocol.V2);
    expect(astate.beginRequest().ok).toBe(true);
    astate.beginResponse();
    astate.finishResponse();
    expect(astate.phase == AsyncTransportPhase.Ready).toBe(true);
});

test("gix-transport: SSH ProgramKind, SpawnProcessOnDemand, and connect plan dispatch", () => {
    const alloc = std.testing.allocator;

    expect(ProgramKind.fromCommand("/usr/bin/ssh") == ProgramKind.Ssh).toBe(true);
    expect(ProgramKind.fromCommand("C:\\Program Files\\PuTTY\\plink.exe") == ProgramKind.Plink).toBe(true);
    expect(ProgramKind.fromCommand("TortoisePlink.exe") == ProgramKind.TortoisePlink).toBe(true);
    expect(ProgramKind.fromCommand("my-custom-ssh") == ProgramKind.Simple).toBe(true);

    // Stderr line classification
    const perm_err = ProgramKind.Ssh.lineToErr("git@github.com: Permission denied (publickey).");
    expect(perm_err.matched && perm_err.io_kind == IoErrorKind.PermissionDenied).toBe(true);
    const dns_err = ProgramKind.Ssh.lineToErr("ssh: Could not resolve hostname example.invalid");
    expect(dns_err.matched && dns_err.io_kind == IoErrorKind.ConnectionRefused).toBe(true);

    // SSH invocation preparation
    const ssh_url = parseUrl(alloc, "ssh://git@example.com:2222/org/repo.git") catch unreachable;
    let inv = ProgramKind.Ssh.prepareInvocation(alloc, "ssh", ssh_url, Protocol.V2, false);
    expect(inv.ok).toBe(true);
    defer inv.deinit(alloc);
    expect(inv.command.hasArg("-o")).toBe(true);
    expect(inv.command.hasArg("SendEnv=GIT_PROTOCOL")).toBe(true);
    expect(inv.command.hasArg("-p2222")).toBe(true);
    expect(inv.command.hasArg("git@example.com")).toBe(true);
    expect(std.mem.eql(u8, inv.command.getEnv("GIT_PROTOCOL").?, "version=2")).toBe(true);

    // Simple SSH rejects explicit port
    let simple_inv = ProgramKind.Simple.prepareInvocation(alloc, "my-ssh", ssh_url, Protocol.V2, false);
    expect(!simple_inv.ok).toBe(true);
    defer simple_inv.deinit(alloc);
    expect(simple_inv.err.kind == SshInvocationErrorKind.Unsupported).toBe(true);

    // SpawnProcessOnDemand local + ambiguous path check
    let local_bad = fileConnect(alloc, "-leading-dash.git", Protocol.V2, false).?;
    defer local_bad.deinit(alloc);
    let bad_cmd = local_bad.prepareCommand(alloc, Service.UploadPack);
    expect(!bad_cmd.ok).toBe(true);
    defer bad_cmd.deinit(alloc);
    expect(bad_cmd.err.kind == TransportErrorKind.AmbiguousPath).toBe(true);
    expect(bad_cmd.err.isValidation()).toBe(true);

    let local_ok = fileConnect(alloc, "/tmp/repo.git", Protocol.V2, false).?;
    defer local_ok.deinit(alloc);
    let ok_cmd = local_ok.prepareCommand(alloc, Service.UploadPack);
    expect(ok_cmd.ok).toBe(true);
    defer ok_cmd.deinit(alloc);
    expect(std.mem.eql(u8, ok_cmd.command.program, "git-upload-pack")).toBe(true);
    expect(ok_cmd.command.hasArg("/tmp/repo.git")).toBe(true);

    // Connect plan dispatch
    const plan_https = resolveConnectPlan(alloc, "https://github.com/gitoxide/gitoxide.git");
    expect(plan_https.ok && plan_https.kind == ResolvedTransportKind.Https).toBe(true);
    const plan_git = resolveConnectPlan(alloc, "git://example.com/repo.git");
    expect(plan_git.ok && plan_git.kind == ResolvedTransportKind.GitDaemon).toBe(true);
    const plan_bad_git = resolveConnectPlan(alloc, "git://user@example.com/repo.git");
    expect(!plan_bad_git.ok && plan_bad_git.err.isValidation()).toBe(true);
});

test("gix-transport: HTTP redirects, credential policy, auth headers, and smart-HTTP handshake", () => {
    const alloc = std.testing.allocator;

    // Redirect policy
    expect(RedirectAction.fromRequest(true, false).eql(RedirectAction.Follow)).toBe(true);
    expect(RedirectAction.fromRequest(true, true).eql(RedirectAction.RejectConfiguredHeaders)).toBe(true);
    expect(RedirectAction.fromRequest(false, false).eql(RedirectAction.Stop)).toBe(true);

    expect(schemeIsSafe(alloc, "https://example.com/b", "http://example.com/a")).toBe(true);
    expect(!schemeIsSafe(alloc, "http://example.com/b", "https://example.com/a")).toBe(true);
    expect(!schemeIsSafe(alloc, "ftp://example.com/b", "https://example.com/a")).toBe(true);

    expect(canReuseCredentials(alloc, "https://original/b", "https://original/a")).toBe(true);
    expect(canReuseCredentials(alloc, "https://original/b", "http://original/a")).toBe(true);
    expect(canReuseCredentials(alloc, "https://original:8080/b", "http://original:8080/a")).toBe(true);
    expect(!canReuseCredentials(alloc, "http://original/b", "https://original/a")).toBe(true);
    expect(!canReuseCredentials(alloc, "https://other.org/b", "https://original/a")).toBe(true);
    expect(!canReuseCredentials(alloc, "https://original:444/b", "https://original/a")).toBe(true);

    let base_res = reconcileBaseUrl(
        alloc,
        "https://redirected.org/b/info/refs?service=git-upload-pack",
        "https://original/a",
        "https://original/a/info/refs?service=git-upload-pack",
    );
    expect(base_res.ok).toBe(true);
    defer base_res.deinit(alloc);
    expect(std.mem.eql(u8, base_res.base_url, "https://redirected.org/b")).toBe(true);

    const swapped = swapTails(alloc, "https://redirected.org/b", "https://original/a", "https://original/a/info/refs").?;
    defer alloc.free(swapped);
    expect(std.mem.eql(u8, swapped, "https://redirected.org/b/info/refs")).toBe(true);

    // WWW-Authenticate header parsing
    let auth_req = parseWwwAuthenticateHeaders(alloc, "HTTP/1.1 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"Git\"\r\nWWW-Authenticate: Bearer\r\n");
    defer auth_req.deinit(alloc);
    expect(auth_req.len() == 2).toBe(true);
    expect(std.mem.eql(u8, auth_req.get(0).?, "Basic realm=\"Git\"")).toBe(true);
    expect(auth_req.classification() == ErrorClass.Unauthenticated).toBe(true);

    // Authorization header generation and cleartext refusal
    const creds = Credentials.usernamePassword("alice", "secret", null);
    let ref_http = buildAuthorizationHeader(alloc, "http://example.com/repo.git", creds, false);
    expect(!ref_http.ok).toBe(true);
    expect(ref_http.err.kind == TransportErrorKind.AuthenticationRefused).toBe(true);

    let ok_https = buildAuthorizationHeader(alloc, "https://example.com/repo.git", creds, false);
    expect(ok_https.ok).toBe(true);
    defer ok_https.deinit(alloc);
    expect(std.mem.eql(u8, ok_https.header.?, "Authorization: Basic YWxpY2U6c2VjcmV0")).toBe(true);

    // Smart HTTP handshake with `# service=git-upload-pack` + V2 capabilities
    const url = parseUrl(alloc, "https://example.com/org/repo.git") catch unreachable;
    let http_tr = HttpTransport.init(alloc, url, Protocol.V2, false).?;
    defer http_tr.deinit();
    expect(!http_tr.connectionPersistsAcrossMultipleRequests()).toBe(true);

    const hs_url = http_tr.buildHandshakeUrl(Service.UploadPack).?;
    defer alloc.free(hs_url);
    expect(std.mem.eql(u8, hs_url, "https://example.com/org/repo.git/info/refs?service=git-upload-pack")).toBe(true);

    let wire = std.ArrayListUnmanaged(u8).empty;
    defer wire.deinit(alloc);
    let pb: [256]u8 = undefined;
    wire.appendSlice(alloc, textToBuf("# service=git-upload-pack", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, flushToBuf(&pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, textToBuf("version 2", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, textToBuf("agent=git/2.45.0", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, textToBuf("fetch=shallow filter", &pb) catch unreachable) catch unreachable;
    wire.appendSlice(alloc, flushToBuf(&pb) catch unreachable) catch unreachable;

    let hs_res = http_tr.processHandshakeResponse(Service.UploadPack, HttpRawResponse {
        status_code: 200,
        headers: "Content-Type: application/x-git-upload-pack-advertisement\r\n",
        body: wire.items,
        redirected_base_url: null,
    });
    expect(hs_res.ok).toBe(true);
    defer hs_res.deinit(alloc);
    expect(hs_res.actual_protocol.eql(Protocol.V2)).toBe(true);
    expect(hs_res.capabilities.contains("fetch")).toBe(true);

    // Dumb HTTP rejected
    const dumb = checkContentType(alloc, Service.UploadPack, "advertisement", "Content-Type: text/plain\r\n");
    expect(!dumb.ok && dumb.err.isUnsupported()).toBe(true);

    // SSL version range normalization & curl retryable helper
    const ssl_range = SslVersionRangeInclusive.init(SslVersion.TlsV1_3, SslVersion.TlsV1_2).minMax();
    expect(ssl_range.min.eql(SslVersion.TlsV1_2) && ssl_range.max.eql(SslVersion.TlsV1_3)).toBe(true);
    expect(curlIsRetryable(CurlErrorKind.OperationTimedout)).toBe(true);
    expect(!curlIsRetryable(CurlErrorKind.SslCertProblem)).toBe(true);
});
