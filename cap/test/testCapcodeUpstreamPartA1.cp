// Origin: Pure-CP Stdlib Test Suite for CapCode Upstream Part A1 (cap:sys/pty, cap:conf/layered, cap:security/ssrf, cap:security/ticket)
// Strict-RAII & `std.testing.allocator` zero-leak regression suite.

const std = @import("std");
import { test, expect_eq, expect_true } from "cap:test";
import { OwnedBytes } from "cap:col";
import { JSON } from "cap:json";
import {
    PtyError,
    PtySize,
    PtySpawnOptions,
    PtyExitStatus,
    PtySession,
} from "cap:sys/pty";
import {
    LayeredConfigError,
    ConfigLayer,
    LayeredValueKind,
    LayeredDiagnosticKind,
    SchemaMigrationRule,
    LayeredConfigOptions,
    LayeredConfig,
    ConfigLayerSource,
} from "cap:conf/layered";
import {
    SsrfError,
    IpClass,
    SsrfPolicyMode,
    Ipv4Addr,
    Ipv4Cidr,
    Ipv6Addr,
    Ipv6Cidr,
    SsrfPolicy,
    SsrfValidator,
    isLoopbackHost,
    isPrivateOrReservedIp,
    classifyHost,
} from "cap:security/ssrf";
import {
    TicketError,
    TicketService,
} from "cap:security/ticket";

fn customV2ToV3MigrationHook(from_ver: u32, to_ver: u32, cfg: *LayeredConfig): void ! LayeredConfigError {
    * = from_ver;
    * = to_ver;
    if (host := cfg.getString("server.host")) {
        if (std.mem.eql(u8, host, "127.0.0.1")) {
            cfg.setBool("server.loopback_detected", true, ConfigLayer.Global)?;
        }
    }
}

test("cap:sys/pty: openMasterOnly, TIOCGWINSZ/TIOCSWINSZ resize, invalid size & closed guard", () => {
    let sess = PtySession.openMasterOnly(100, 30, true)?;
    defer sess.deinit();

    expect_true(sess.isOpen());
    expect_true(sess.masterFd() >= 0);
    expect_true(std.mem.startsWith(u8, sess.slavePath(), "/dev/pts/"));

    const sz0 = sess.querySize()?;
    expect_eq(sz0.cols, @as(u16, 100));
    expect_eq(sz0.rows, @as(u16, 30));

    sess.resize(132, 42)?;
    const sz1 = sess.querySize()?;
    expect_eq(sz1.cols, @as(u16, 132));
    expect_eq(sz1.rows, @as(u16, 42));
    expect_eq(sess.size().cols, @as(u16, 132));
    expect_eq(sess.size().rows, @as(u16, 42));

    let bad_size = false;
    sess.resize(0, 24) catch |e| {
        if (e == PtyError.InvalidSize) bad_size = true;
    };
    expect_true(bad_size);

    sess.terminate();
    expect_true(!sess.isOpen());

    let closed_err = false;
    sess.resize(80, 24) catch |e| {
        if (e == PtyError.Closed) closed_err = true;
    };
    expect_true(closed_err);
});

test("cap:sys/pty: spawn command & interactive shell I/O + waitExit", () => {
    const alloc = std.testing.allocator;

    // 1. Non-interactive command via `/bin/sh -c`
    let cmd_sess = PtySession.spawn(PtySpawnOptions{
        command: "printf 'CAP_PTY_OK_42\\n' && exit 0",
        cols: 80,
        rows: 24,
        nonblocking: true,
    })?;
    defer cmd_sess.deinit();

    expect_true(cmd_sess.childPid() > 0);
    const st = cmd_sess.waitExit();
    expect_true(st.exited);
    expect_eq(st.exit_code, @as(i32, 0));
    expect_eq(st.term_signal, @as(i32, 0));

    let out = OwnedBytes.init(alloc);
    defer out.deinit();
    * = cmd_sess.readAvailable(&out);
    expect_true(std.mem.indexOf(u8, out.asSlice(), "CAP_PTY_OK_42") != null);

    // 2. Interactive shell writeInput -> exit code propagation
    let sh_sess = PtySession.spawnShell(90, 25)?;
    defer sh_sess.deinit();
    sh_sess.writeAll("echo PTY_INTERACTIVE_7; exit 7\n")?;
    const sh_st = sh_sess.waitExit();
    expect_true(sh_st.exited);
    expect_eq(sh_st.exit_code, @as(i32, 7));

    let sh_out = OwnedBytes.init(alloc);
    defer sh_out.deinit();
    * = sh_sess.readAvailable(&sh_out);
    expect_true(std.mem.indexOf(u8, sh_out.asSlice(), "PTY_INTERACTIVE_7") != null);
});

test("cap:conf/layered: 5-layer precedence merge, deep objects, JSONC & provenance", () => {
    const alloc = std.testing.allocator;
    let cfg = LayeredConfig.init(alloc);
    defer cfg.deinit();

    // Pass layers intentionally out of order to verify strict priority sorting:
    // Global (0) < Project (1) < Directory (2) < Env (3) < Cli (4)
    const docs: [5]ConfigLayerSource = [
        ConfigLayerSource{
            layer: ConfigLayer.Cli,
            content: "{ \"server\": { \"port\": 9443, }, }",
        },
        ConfigLayerSource{
            layer: ConfigLayer.Global,
            content:
                \\{
                \\  // Global defaults with comments & trailing comma
                \\  "server": { "host": "127.0.0.1", "port": 8080, "tls": false, },
                \\  "features": ["a", "b"],
                \\  "ratio": 0.75,
                \\}
            ,
        },
        ConfigLayerSource{
            layer: ConfigLayer.Env,
            content: "{ \"server\": { \"tls\": true } }",
        },
        ConfigLayerSource{
            layer: ConfigLayer.Directory,
            content: "{ \"server\": { \"port\": 8090, \"workers\": 8 } }",
        },
        ConfigLayerSource{
            layer: ConfigLayer.Project,
            content: "/* project override */ { \"server\": { \"port\": 8085, \"workers\": 4 }, \"app\": \"demo\" }",
        },
    ];

    cfg.loadLayers(docs[0..])?;

    // Sibling keys preserved across deep merge
    expect_eq(cfg.getString("server.host") orelse "", "127.0.0.1");
    expect_eq(cfg.getLayer("server.host") orelse ConfigLayer.Cli, ConfigLayer.Global);

    expect_eq(cfg.getInt("server.port") orelse 0, @as(i64, 9443));
    expect_eq(cfg.getLayer("server.port") orelse ConfigLayer.Global, ConfigLayer.Cli);

    expect_eq(cfg.getBool("server.tls") orelse false, true);
    expect_eq(cfg.getLayer("server.tls") orelse ConfigLayer.Global, ConfigLayer.Env);

    expect_eq(cfg.getInt("server.workers") orelse 0, @as(i64, 8));
    expect_eq(cfg.getLayer("server.workers") orelse ConfigLayer.Global, ConfigLayer.Directory);

    expect_eq(cfg.getString("app") orelse "", "demo");
    expect_eq(cfg.getLayer("app") orelse ConfigLayer.Global, ConfigLayer.Project);

    expect_eq(cfg.getKind("features") orelse LayeredValueKind.Null, LayeredValueKind.Array);
    expect_eq(cfg.getRawJson("features") orelse "", "[\"a\",\"b\"]");

    let exported = cfg.toFlatJson(alloc)?;
    defer exported.deinit();
    expect_true(JSON.validate(exported.asSlice()));
});

test("cap:conf/layered: ${ENV}, ${ENV:-default}, {env:VAR}, {file:...} expansion, escaping & cycle guard", () => {
    const alloc = std.testing.allocator;
    let cfg = LayeredConfig.init(alloc);
    defer cfg.deinit();

    cfg.setEnv("API_HOST", "api.example.com")?;
    cfg.setEnv("QUOTED_SECRET", "line1\n\"quoted\"\\slash")?;
    cfg.setVirtualFile("token.txt", "tok-${API_HOST}\n")?;

    const doc =
        \\{
        \\  "endpoint": "https://${API_HOST}/v1",
        \\  "fallback": "${UNSET_VAR:-default-region}",
        \\  "legacy_env": "{env:API_HOST}",
        \\  "token": "{file:token.txt}",
        \\  "escaped": "${QUOTED_SECRET}"
        \\}
    ;
    cfg.applyLayerJsonc(ConfigLayer.Project, doc)?;

    expect_eq(cfg.getString("endpoint") orelse "", "https://api.example.com/v1");
    expect_eq(cfg.getString("fallback") orelse "", "default-region");
    expect_eq(cfg.getString("legacy_env") orelse "", "api.example.com");
    expect_eq(cfg.getString("token") orelse "", "tok-api.example.com");
    expect_eq(cfg.getString("escaped") orelse "", "line1\n\"quoted\"\\slash");

    // Cycle detection across virtual files
    cfg.setVirtualFile("loop_a.txt", "{file:loop_b.txt}")?;
    cfg.setVirtualFile("loop_b.txt", "{file:loop_a.txt}")?;

    let got_cycle = false;
    cfg.applyLayerJsonc(ConfigLayer.Project, "{ \"x\": \"{file:loop_a.txt}\" }") catch |e| {
        if (e == LayeredConfigError.ExpansionCycleDetected) got_cycle = true;
    };
    expect_true(got_cycle);
});

test("cap:conf/layered: schema version migration rules & programmatic hooks (v1 -> v3)", () => {
    const alloc = std.testing.allocator;
    let cfg = LayeredConfig.initWithOptions(alloc, LayeredConfigOptions{
        target_schema_version: 3,
    });
    defer cfg.deinit();

    cfg.addMigrationRule(SchemaMigrationRule.renameKey(1, 2, "legacy_host", "server.host"))?;
    cfg.addMigrationRule(SchemaMigrationRule.renameKey(1, 2, "old_timeout", "server.timeout_ms"))?;
    cfg.addMigrationRule(SchemaMigrationRule.removeDeprecated(1, 2, "obsolete_flag"))?;
    cfg.addMigrationRule(SchemaMigrationRule.setDefault(2, 3, "server.max_conns", "128"))?;
    cfg.addMigrationHook(2, 3, customV2ToV3MigrationHook)?;

    const docs: [1]ConfigLayerSource = [
        ConfigLayerSource{
            layer: ConfigLayer.Project,
            content:
                \\{
                \\  "$schemaVersion": 1,
                \\  "legacy_host": "127.0.0.1",
                \\  "old_timeout": 5000,
                \\  "server": { "timeout_ms": 9000 },
                \\  "obsolete_flag": true
                \\}
            ,
        },
    ];
    cfg.loadLayers(docs[0..])?;

    expect_eq(cfg.schemaVersion(), @as(u32, 3));
    expect_eq(cfg.getString("server.host") orelse "", "127.0.0.1");
    expect_true(!cfg.hasKey("legacy_host"));
    // Conflict retained native `server.timeout_ms = 9000` over `old_timeout = 5000`
    expect_eq(cfg.getInt("server.timeout_ms") orelse 0, @as(i64, 9000));
    expect_true(!cfg.hasKey("old_timeout"));
    expect_true(!cfg.hasKey("obsolete_flag"));
    expect_eq(cfg.getInt("server.max_conns") orelse 0, @as(i64, 128));
    expect_eq(cfg.getBool("server.loopback_detected") orelse false, true);

    let saw_conflict = false;
    let saw_deprecated = false;
    for (d of cfg.diagnosticsSlice()) {
        if (d.kind == LayeredDiagnosticKind.Conflict) saw_conflict = true;
        if (d.kind == LayeredDiagnosticKind.Deprecated) saw_deprecated = true;
    }
    expect_true(saw_conflict);
    expect_true(saw_deprecated);
});

test("cap:security/ssrf: loopback, private/metadata/IPv6 CIDR classification & anti-smuggling URL validation", () => {
    const alloc = std.testing.allocator;

    // 1. Loopback checks
    expect_true(isLoopbackHost("localhost"));
    expect_true(isLoopbackHost("LOCALHOST"));
    expect_true(isLoopbackHost("127.0.0.1"));
    expect_true(isLoopbackHost("127.255.0.42"));
    expect_true(isLoopbackHost("::1"));
    expect_true(isLoopbackHost("[::1]"));
    expect_true(isLoopbackHost("0:0:0:0:0:0:0:1"));
    expect_true(isLoopbackHost("::ffff:127.0.0.1"));

    expect_true(!isLoopbackHost("169.254.169.254"));
    expect_true(!isLoopbackHost("10.0.0.1"));
    expect_true(!isLoopbackHost("0.0.0.0"));
    expect_true(!isLoopbackHost("0177.0.0.1"));
    expect_true(!isLoopbackHost("127.1"));
    expect_true(!isLoopbackHost("2130706433"));
    expect_true(!isLoopbackHost("evil@127.0.0.1"));
    expect_true(!isLoopbackHost("example.com"));

    // 2. IP & CIDR classification
    expect_eq(classifyHost("169.254.169.254")?, IpClass.Metadata);
    expect_eq(classifyHost("::ffff:169.254.169.254")?, IpClass.Metadata);
    expect_eq(classifyHost("fd00:ec2::254")?, IpClass.Metadata);
    expect_eq(classifyHost("metadata.google.internal")?, IpClass.Metadata);
    expect_eq(classifyHost("10.20.30.40")?, IpClass.Private);
    expect_eq(classifyHost("172.16.5.1")?, IpClass.Private);
    expect_eq(classifyHost("192.168.1.10")?, IpClass.Private);
    expect_eq(classifyHost("100.64.0.1")?, IpClass.Private);
    expect_eq(classifyHost("fc00::1")?, IpClass.Private);
    expect_eq(classifyHost("fe80::1")?, IpClass.LinkLocal);
    expect_eq(classifyHost("8.8.8.8")?, IpClass.Public);
    expect_eq(classifyHost("api.github.com")?, IpClass.Hostname);
    expect_true(isPrivateOrReservedIp("192.168.0.1"));
    expect_true(!isPrivateOrReservedIp("8.8.8.8"));

    // 3. CIDR parser containment
    const v4_cidr = Ipv4Cidr.parse("10.20.0.0/16").?;
    expect_true(v4_cidr.contains(Ipv4Addr.parseStrict("10.20.255.1").?));
    expect_true(!v4_cidr.contains(Ipv4Addr.parseStrict("10.21.0.1").?));

    const v6_cidr = Ipv6Cidr.parse("2001:db8::/32").?;
    expect_true(v6_cidr.contains(Ipv6Addr.parse("2001:db8:abcd::1").?));
    expect_true(!v6_cidr.contains(Ipv6Addr.parse("2001:db9::1").?));

    // 4. Policy URL validation
    const out_pol = SsrfPolicy.strictOutbound();
    const ok_url = out_pol.validateUrl("https://api.example.com:8443/v1/items")?;
    expect_eq(ok_url.schemeSlice(), "https");
    expect_eq(ok_url.hostSlice(), "api.example.com");
    expect_eq(ok_url.port, @as(u16, 8443));
    expect_eq(ok_url.ip_class, IpClass.Hostname);

    let blocked_meta = false;
    * = out_pol.validateUrl("http://169.254.169.254/latest/meta-data/") catch |e| blk: {
        if (e == SsrfError.MetadataBlocked) blocked_meta = true;
        break :blk ok_url;
    };
    expect_true(blocked_meta);

    let blocked_userinfo = false;
    * = out_pol.validateUrl("https://admin:pass@api.example.com/") catch |e| blk: {
        if (e == SsrfError.UserinfoNotAllowed) blocked_userinfo = true;
        break :blk ok_url;
    };
    expect_true(blocked_userinfo);

    const lb_pol = SsrfPolicy.loopbackOnly();
    const lb_url = lb_pol.validateUrl("http://[::1]:5173/preview")?;
    expect_eq(lb_url.port, @as(u16, 5173));
    expect_eq(lb_url.ip_class, IpClass.Loopback);

    // 5. Custom CIDR allowlist & denylist in `SsrfValidator`
    let validator = SsrfValidator.init(alloc, SsrfPolicy.strictOutbound());
    defer validator.deinit();
    validator.addAllowedIpv4Cidr("10.20.0.0/16")?;
    validator.addDeniedIpv4Cidr("8.8.8.0/24")?;

    expect_eq(validator.validateHost("10.20.1.5")?, IpClass.Private);
    let denied_pub = false;
    * = validator.validateHost("8.8.8.8") catch |e| blk: {
        if (e == SsrfError.HostDenied) denied_pub = true;
        break :blk IpClass.Public;
    };
    expect_true(denied_pub);
});

test("cap:security/ticket: HMAC-SHA256 one-time tickets, TTL, scope, anti-replay, grace & immediate rotation", () => {
    const alloc = std.testing.allocator;
    let svc = TicketService.init(alloc, "super-secret-key-v1", 60_000)?;
    defer svc.deinit();

    const now: i64 = 1_700_000_000_000;
    let issued = svc.issue("worker-alpha", "/workspace/app/main.cp", "file:read", now, 30_000)?;
    defer issued.deinit();

    expect_eq(issued.key_id, @as(u32, 1));
    expect_eq(issued.expires_at_ms, now + 30_000);
    expect_eq(issued.scopeSlice(), "file:read");

    // Wrong scope rejected before consumption
    let got_scope_err = false;
    * = svc.verifyAndConsume(issued.tokenSlice(), "worker-alpha", "/workspace/app/main.cp", "file:write", now + 1000) catch |e| blk: {
        if (e == TicketError.ScopeMismatch) got_scope_err = true;
        break :blk .{};
    };
    expect_true(got_scope_err);

    // Wrong resource rejected (MAC mismatch)
    let got_tamper_err = false;
    * = svc.verifyAndConsume(issued.tokenSlice(), "worker-alpha", "/etc/passwd", "file:read", now + 1000) catch |e| blk: {
        if (e == TicketError.TicketInvalid) got_tamper_err = true;
        break :blk .{};
    };
    expect_true(got_tamper_err);

    // Valid first consumption succeeds
    const verified = svc.verifyAndConsume(issued.tokenSlice(), "worker-alpha", "/workspace/app/main.cp", "file:read", now + 1000)?;
    expect_eq(verified.key_id, @as(u32, 1));
    expect_eq(verified.scopeSlice(), "file:read");
    expect_eq(svc.consumedCount(), @as(usize, 1));

    // Replay blocked
    let got_replay = false;
    * = svc.verifyAndConsume(issued.tokenSlice(), "worker-alpha", "/workspace/app/main.cp", "file:read", now + 2000) catch |e| blk: {
        if (e == TicketError.ReplayDetected) got_replay = true;
        break :blk .{};
    };
    expect_true(got_replay);

    // Expiry check + graceful key rotation
    let t2 = svc.issue("worker-alpha", "/workspace/b.cp", "file:list", now, 5_000)?;
    defer t2.deinit();

    let got_expired = false;
    * = svc.verifyAndConsume(t2.tokenSlice(), "worker-alpha", "/workspace/b.cp", "file:list", now + 5_000) catch |e| blk: {
        if (e == TicketError.TicketExpired) got_expired = true;
        break :blk .{};
    };
    expect_true(got_expired);

    // Graceful rotation retains kid=1 for verify while minting kid=2
    let t_grace = svc.issue("worker-beta", "/workspace/c.cp", "file:read", now, 60_000)?;
    defer t_grace.deinit();

    svc.rotateSecretWithGrace("super-secret-key-v2")?;
    expect_eq(svc.activeKeyId(), @as(u32, 2));
    expect_true(svc.hasPreviousKey());

    const v_grace = svc.verifyReusable(t_grace.tokenSlice(), "worker-beta", "/workspace/c.cp", "file:read", now + 1000)?;
    expect_eq(v_grace.key_id, @as(u32, 1));

    let t_v2 = svc.issue("worker-beta", "/workspace/c.cp", "file:read", now, 60_000)?;
    defer t_v2.deinit();
    expect_eq(t_v2.key_id, @as(u32, 2));
    const v_new = svc.verifyAndConsume(t_v2.tokenSlice(), "worker-beta", "/workspace/c.cp", "file:read", now + 1000)?;
    expect_eq(v_new.key_id, @as(u32, 2));

    // Revoking previous key invalidates kid=1 immediately
    svc.revokePreviousKey();
    expect_true(!svc.hasPreviousKey());
    let got_revoked = false;
    * = svc.verifyReusable(t_grace.tokenSlice(), "worker-beta", "/workspace/c.cp", "file:read", now + 1000) catch |e| blk: {
        if (e == TicketError.KeyRevoked) got_revoked = true;
        break :blk .{};
    };
    expect_true(got_revoked);

    // Immediate rotation revokes kid=2 as well
    svc.rotateSecret("super-secret-key-v3")?;
    expect_eq(svc.activeKeyId(), @as(u32, 3));
    expect_true(!svc.hasPreviousKey());

    // Prune expired consumed nonces
    const pruned = svc.pruneExpiredConsumed(now + 40_000);
    expect_eq(pruned, @as(usize, 1));
    expect_eq(svc.consumedCount(), @as(usize, 1));
    const pruned_all = svc.pruneExpiredConsumed(now + 100_000);
    expect_eq(pruned_all, @as(usize, 1));
    expect_eq(svc.consumedCount(), @as(usize, 0));
});
