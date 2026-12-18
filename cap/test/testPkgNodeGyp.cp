// cap/test/testPkgNodeGyp.cp — Comprehensive tests for node-gyp@13.1.0
import { test, expect_eq } from "cap:test";
import {
    VERSION,
    LogLevel,
    Logger,
    parseSemver,
    semverGte,
    processRelease,
    findNodeDirectory,
    sha256Hex,
    shouldBypassProxy,
    parsePemCertBlocks,
    PythonSource,
    PythonCandidate,
    PythonFinder,
    VsInstallation,
    VisualStudioFinder,
    majorToVsYear,
    yearToToolset,
    pickBestWindowsSdk,
    GypiConfig,
    createConfigGypi,
    CreateConfigGypiOpts,
    parseConfigGypi,
    buildConfigurePlan,
    planBuild,
    findSolutionFile,
    isValidTarEntry,
    parseShasums256,
    lookupShasum,
    verifyShasum,
    HostPlatform,
    EnvSnapshot,
    resolveDevDir,
    normalizeNodeArch,
    parseGypDefines,
    parseBindingGypTargets,
    parseVsWhereJson,
    Gyp,
    GypCommand,
    NpmConfigEnv,
    CliExitCode,
    runNodeGypCli,
} from "../../packages/node-gyp/src/index.cp";

test("node-gyp semver, processRelease, logger, and proxy helpers", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(VERSION, "13.1.0");

    const v22 = parseSemver("v22.14.0");
    const v20 = parseSemver("20.11.1");
    expect_eq(v22.valid, true);
    expect_eq(v22.major, 22);
    expect_eq(semverGte(v22, v20), true);

    let rel = try processRelease(alloc, "v22.14.0", "", "", "node");
    defer rel.deinit(alloc);
    expect_eq(std.mem.endsWith(u8, rel.tarballUrl, "/v22.14.0/node-v22.14.0-headers.tar.gz"), true);
    expect_eq(std.mem.endsWith(u8, rel.shasumsUrl, "/v22.14.0/SHASUMS256.txt"), true);
    expect_eq(std.mem.endsWith(u8, rel.libUrl64, "/win-x64/node.lib"), true);

    const nd = try findNodeDirectory(alloc, "/usr/local/bin/node", false);
    defer alloc.free(nd);
    expect_eq(nd, "/usr/local");

    let logger = Logger.init();
    defer logger.deinit(alloc);
    logger.setLevel("warn");
    try logger.info(alloc, "test", "ignored");
    try logger.warn(alloc, "test", "kept");
    expect_eq(logger.records.items.len, 1);

    expect_eq(shouldBypassProxy("internal.corp.local", "localhost,.corp.local"), true);
    expect_eq(shouldBypassProxy("nodejs.org", "localhost,.corp.local"), false);

    const pem = "-----BEGIN CERTIFICATE-----\nABC\n-----END CERTIFICATE-----\n";
    let certs = try parsePemCertBlocks(alloc, pem);
    defer certs.deinit(alloc);
    expect_eq(certs.items.len, 1);
});

test("node-gyp PythonFinder and VisualStudioFinder", () => {
    const alloc = std.heap.page_allocator;
    let logger = Logger.init();
    defer logger.deinit(alloc);

    let pf = PythonFinder.init("", "/usr/bin/python3", false);
    defer pf.deinit(alloc);

    let cands: std.ArrayListUnmanaged(PythonCandidate) = .empty;
    defer cands.deinit(alloc);
    try cands.append(alloc, PythonCandidate{ path: "/usr/bin/python2", versionStr: "2.7.18", source: PythonSource.PathLookup });
    try cands.append(alloc, PythonCandidate{ path: "/usr/bin/python3", versionStr: "3.11.6", source: PythonSource.EnvVar });

    let pres = try pf.findPython(alloc, *logger, cands.items);
    defer pres.deinit(alloc);
    expect_eq(pres.found, true);
    expect_eq(pres.pythonPath, "/usr/bin/python3");
    expect_eq(pres.version.minor, 11);

    expect_eq(majorToVsYear(17), 2022);
    expect_eq(yearToToolset(2022), "v143");

    let sdks: std.ArrayListUnmanaged(string) = .empty;
    defer sdks.deinit(alloc);
    try sdks.append(alloc, "10.0.17763.0");
    try sdks.append(alloc, "10.0.22621.0");
    const bestSdk = pickBestWindowsSdk(sdks.items);
    expect_eq(bestSdk != null, true);
    expect_eq(bestSdk.?, "10.0.22621.0");

    const vsJson = "[{\"installationPath\": \"C:\\\\VS2022\", \"installationVersion\": \"17.10.3\", \"hasVcTools\": true, \"hasMsBuild\": true}]";
    let vsList = try parseVsWhereJson(alloc, vsJson, false);
    defer {
        let i: usize = 0;
        while (i < vsList.items.len) {
            if (vsList.items[i].msBuild.len > 0) alloc.free(vsList.items[i].msBuild);
            i += 1;
        }
        vsList.deinit(alloc);
    }
    expect_eq(vsList.items.len, 1);

    let vsf = VisualStudioFinder.init("v22.14.0", "", "");
    defer vsf.deinit(alloc);
    const chosen = vsf.findVisualStudio(alloc, *logger, vsList.items);
    expect_eq(chosen != null, true);
    expect_eq(chosen.?.versionYear, 2022);
    expect_eq(chosen.?.toolset, "v143");
});

test("node-gyp config.gypi, build plan, binding.gyp, shasums, and CLI runner", () => {
    const alloc = std.heap.page_allocator;
    let cfg = try createConfigGypi(alloc, CreateConfigGypiOpts{
        nodeDir: "/home/dev/.cache/node-gyp/22.14.0",
        targetArch: "x64",
        hostArch: "x64",
        debug: true,
        pythonPath: "/usr/bin/python3",
    });
    defer cfg.deinit(alloc);

    const gypiText = try cfg.serialize(alloc);
    defer alloc.free(gypiText);
    let reparsed = try parseConfigGypi(alloc, gypiText);
    defer reparsed.deinit(alloc);
    const td = reparsed.getTargetDefault("default_configuration");
    expect_eq(td != null, true);
    expect_eq(td.?.strVal, "Debug");

    let emptyExtra: std.ArrayListUnmanaged(string) = .empty;
    defer emptyExtra.deinit(alloc);
    let bplan = try planBuild(alloc, *reparsed, false, false, false, 4, "", "", emptyExtra.items);
    defer bplan.deinit(alloc);
    expect_eq(bplan.command, "make");
    expect_eq(bplan.buildType, "Debug");

    expect_eq(isValidTarEntry("node-v22.14.0/include/node/node.h"), true);
    expect_eq(isValidTarEntry("../etc/passwd"), false);

    const digest = sha256Hex("hello");
    expect_eq(verifyShasum("hello", &digest), true);

    const bindingText = "{\n  \"targets\": [\n    {\n      \"target_name\": \"addon\",\n      \"sources\": [ \"src/addon.cc\", \"src/util.cc\" ]\n    }\n  ]\n}\n";
    let targets = try parseBindingGypTargets(alloc, bindingText);
    defer {
        let i: usize = 0;
        while (i < targets.items.len) {
            targets.items[i].deinit(alloc);
            i += 1;
        }
        targets.deinit(alloc);
    }
    expect_eq(targets.items.len, 1);
    expect_eq(targets.items[0].targetName, "addon");
    expect_eq(targets.items[0].sources.items.len, 2);

    let argv: std.ArrayListUnmanaged(string) = .empty;
    defer argv.deinit(alloc);
    try argv.append(alloc, "rebuild");
    try argv.append(alloc, "--debug");
    try argv.append(alloc, "--arch=arm64");

    const env = EnvSnapshot{ home: "/home/dev" };
    let res = try runNodeGypCli(alloc, argv.items, HostPlatform.Linux, env, NpmConfigEnv{}, "v22.14.0");
    defer res.deinit(alloc);
    expect_eq(res.exitCode == CliExitCode.Ok, true);
    expect_eq(res.commandsExecuted, 1);
    expect_eq(std.mem.indexOf(u8, res.output, "rebuild->configure") != null, true);
    expect_eq(res.devDir, "/home/dev/.cache/node-gyp");
    expect_eq(normalizeNodeArch("aarch64"), "arm64");
});
