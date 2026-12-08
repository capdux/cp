// cap/test/testPkgNpm.cp — Comprehensive unit tests for `npm@12.2.3` pure CP port.
const std = @import("std");
import { expect } from "cap:test";
import {
    NPM_VERSION,
    DEFAULT_REGISTRY,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    PackageManifest,
    CommandContext,
    LogLevel,
    parseLogLevel,
    shouldLog,
    NpmError,
    NpmErrorCode,
    formatErrorMessage,
    redactSensitive,
    isConflictJson,
    exitCodeForError,
    parseSemVer,
    compareSemVer,
    incSemVer,
    satisfies,
    maxSatisfying,
    minSatisfying,
    rangesIntersect,
    validatePackageName,
    isValidTagName,
    parsePackageSpec,
    toPurl,
    NpmConfig,
    parseNpmrc,
    serializeNpmrc,
    applyNpmConfigEnv,
    parseCliFlags,
    Packument,
    buildTarballUrl,
    buildSearchUrl,
    computeSha512Sri,
    computeSha1Hex,
    isValidSri,
    ArboristTree,
    computeTreeDiff,
    explainDep,
    validateLockfile,
    checkPlatformCompat,
    planScriptExecution,
    buildScriptEnv,
    AllowScriptsPolicy,
    auditAllowScripts,
    WorkspaceInfo,
    WorkspaceSet,
    matchWorkspaceGlob,
    filterWorkspaces,
    topologicalSortWorkspaces,
    Advisory,
    evaluateAudit,
    formatAuditSummary,
    cvssScoreToSeverity,
    meetsAuditLevel,
    verifyTreeSignatures,
    IgnoreRuleSet,
    PackFileEntry,
    resolvePackFiles,
    formatTarballName,
    generateSbom,
    formatCycloneDxJson,
    formatSpdxJson,
    executeQuery,
    formatQueryJson,
    formatBytes,
    isValidUuid,
    validateNodeEngine,
    checkUpdateNotifier,
    lockfileFromTree,
    treeFromLockfile,
    serializeLockfileJson,
    detectLockfileVersionFromJson,
    DisplayLogger,
    TableBuilder,
    OverrideSet,
    applyOverridesToTree,
    parsePackageJson,
    serializePackageJson,
    CacheStore,
    buildCacheIndexPath,
    RegistryCatalog,
    CatalogEntry,
    ResolveOptions,
    buildIdealTreeFromCatalog,
    computeBuildOrder,
    DiffOptions,
    computeUnifiedDiff,
    formatUnifiedDiff,
    parseNpxArgs,
    resolveNpxBin,
    buildNodeModulesPath,
    searchHelpCatalog,
    formatDetailedHelpDoc,
    collectFundingReport,
    formatFundingReportTree,
    isValidOtpCode,
    parseCidrBlock,
    validateCidrList,
    formatNpmrcAuthTokenLine,
    collectInstalledShallow,
    detectDuplicateInstallations,
    collectLicenseInventory,
    meetsMinReleaseAge,
    checkDependencyFetchPolicy,
    preflightStrictAllowScripts,
    validatePackageLicense,
    correctSpdxLicenseId,
    TAR_BLOCK_SIZE,
    TarHeader,
    buildUstarHeader,
    parseUstarHeader,
    isSafeTarExtractPath,
    RetryConfig,
    computeRetryDelayMs,
    shouldBypassProxy,
    resolveProxyForUrl,
    planWorkspaceCommand,
    linkWorkspacesIntoTree,
    validateManifestForPublish,
    ExportsMap,
    ExportCondition,
    analyzePeerDependencies,
    derefCommand,
    levenshteinDistance,
    didYouMean,
    COMMANDS,
    ALIASES,
    NpmCli,
} from "npm";

fn testSection1() {
    // 1. CLI command registry, alias resolution, camelCase, abbrev & Levenshtein did-you-mean
        expect(std.mem.eql(u8, NPM_VERSION, "12.2.3"));
        expect(COMMANDS.len == 68);
        expect(ALIASES.len == 55);

        expect(std.mem.eql(u8, derefCommand("i").?, "install"));
        expect(std.mem.eql(u8, derefCommand("isntall").?, "install"));
        expect(std.mem.eql(u8, derefCommand("why").?, "explain"));
        expect(std.mem.eql(u8, derefCommand("clean-install").?, "ci"));
        expect(std.mem.eql(u8, derefCommand("installTest").?, "install-test"));
        expect(std.mem.eql(u8, derefCommand("dist-tags").?, "dist-tag"));
        expect(std.mem.eql(u8, derefCommand("whoam").?, "whoami"));
        expect(derefCommand("nonexistent-xyz") == null);

        expect(levenshteinDistance("instal", "install") == 1);
        expect(levenshteinDistance("publsih", "publish") == 2);

        let m = PackageManifest.init("demo", "1.0.0");
        * = m.addScript("build", "tsc");
        * = m.addBin("mytool", "bin/mytool.js");
        let dym = HugeStr{};
        const n_sug = didYouMean(m, "publsih", &dym);
        expect(n_sug >= 1);
        expect(dym.contains("npm publish"));
}

fn testSection2() {
    // 2. Config defaults, .npmrc parsing, env vars, CLI flags, scoped registry & redaction
        let cfg = NpmConfig.init();
        expect(std.mem.eql(u8, cfg.get("registry").?, DEFAULT_REGISTRY));
        expect(cfg.getBool("audit"));
        expect(cfg.getInt("lockfile-version", 0) == 3);

        const rc =
            "# comment\n" ++
            "@myorg:registry = https://npm.pkg.github.com/\n" ++
            "//npm.pkg.github.com/:_authToken = npm_secretToken123456\n" ++
            "save-exact = true\n";
        const loaded = parseNpmrc(rc, .project_loc, &cfg);
        expect(loaded == 3);
        expect(std.mem.eql(u8, cfg.getRegistryForScope("@myorg"), "https://npm.pkg.github.com/"));
        expect(std.mem.eql(u8, cfg.getAuthTokenForRegistry("https://npm.pkg.github.com/").?, "npm_secretToken123456"));

        let ser = HugeStr{};
        serializeNpmrc(cfg, false, &ser);
        expect(ser.contains("(protected)"));
        expect(!ser.contains("npm_secretToken123456"));

        expect(applyNpmConfigEnv("npm_config_loglevel", "verbose", &cfg));
        expect(cfg.getLogLevel() == .verbose);
        expect(shouldLog(.verbose, .info));
        expect(!shouldLog(.silent, .err));

        const argv: [6][]const u8 = .{ "install", "lodash", "-D", "--no-audit", "--workspace=pkg-a", "--" };
        const parsed = parseCliFlags(&argv, &cfg);
        expect(parsed.positional_count == 2);
        expect(cfg.getBool("save-dev"));
        expect(!cfg.getBool("audit"));
        expect(parsed.workspace_count == 1);
}

fn testSection3() {
    // 3. SemVer 2.0 & Range evaluator
        const v1 = parseSemVer("1.2.3").?;
        const v2 = parseSemVer("1.2.4-alpha.1").?;
        const v3 = parseSemVer("1.2.4").?;
        expect(compareSemVer(v1, v2) == -1);
        expect(compareSemVer(v2, v3) == -1);

        let bumped = incSemVer(v1, .minor, "");
        let vbuf = SmallStr{};
        bumped.format(&vbuf);
        expect(vbuf.eql("1.3.0"));

        expect(satisfies("4.17.21", "^4.17.0"));
        expect(!satisfies("5.0.0", "^4.17.0"));
        expect(satisfies("1.2.9", "~1.2.3"));
        expect(!satisfies("1.3.0", "~1.2.3"));
        expect(satisfies("22.12.0", "^20.17.0 || >=22.9.0"));
        expect(satisfies("1.5.0", "1.0.0 - 2.0.0"));

        const vers: [4][]const u8 = .{ "1.0.0", "1.4.2", "1.9.0", "2.0.0" };
        expect(std.mem.eql(u8, maxSatisfying(&vers, "^1.0.0").?, "1.9.0"));
        expect(std.mem.eql(u8, minSatisfying(&vers, "^1.0.0").?, "1.0.0"));
        expect(rangesIntersect("^1.2.0", ">=1.5.0 <2.0.0"));
        expect(!rangesIntersect("^1.0.0", "^2.0.0"));
}

fn testSection4() {
    // 4. Package Spec parsing, Name validation, PURL & Registry URLs
        expect(validatePackageName("@npmcli/arborist").valid_for_new_packages);
        expect(!validatePackageName(".hidden").valid_for_old_packages);
        expect(!validatePackageName("http").valid_for_new_packages);
        expect(isValidTagName("next"));
        expect(!isValidTagName("1.2.3"));

        const s1 = parsePackageSpec("lodash@^4.17.21");
        expect(s1.valid and s1.spec_type == .range and s1.name.eql("lodash"));

        const s2 = parsePackageSpec("my-lodash@npm:lodash@4.17.21");
        expect(s2.valid and s2.is_alias and s2.alias_target_name.eql("lodash"));

        const s3 = parsePackageSpec("github:npm/cli#v12.2.3");
        expect(s3.valid and s3.spec_type == .git and s3.git_committish.eql("v12.2.3"));

        const s4 = parsePackageSpec("./local-pkg.tgz");
        expect(s4.valid and s4.spec_type == .file);

        let purl = LongStr{};
        toPurl("@scope/pkg", "2.1.0", &purl);
        expect(purl.eql("pkg:npm/%40scope/pkg@2.1.0"));

        let turl = LongStr{};
        buildTarballUrl(DEFAULT_REGISTRY, "@scope/pkg", "2.1.0", &turl);
        expect(turl.eql("https://registry.npmjs.org/@scope/pkg/-/pkg-2.1.0.tgz"));

        let sri = MedStr{};
        computeSha512Sri("hello npm", &sri);
        expect(isValidSri(sri.slice()));

        let sha1 = SmallStr{};
        computeSha1Hex("hello npm", &sha1);
        expect(sha1.len == 40);
}

fn testSection5() {
    // 5. Errors, Redaction, Lockfile, Arborist, Audit, SBOM, Query & Overrides
        let red = HugeStr{};
        redactSensitive("Auth: Bearer secret123 and npm_abcdef123456 https://alice:hunter2@reg.local/", &red);
        expect(!red.contains("secret123"));
        expect(!red.contains("abcdef123456"));
        expect(!red.contains("hunter2"));
        expect(isConflictJson("<<<<<<< HEAD\n{}\n=======\n{}\n>>>>>>> branch\n"));
        expect(exitCodeForError(.ENOENT, 0) == 254);

        const e = NpmError.forCommand(.ENOLOCK, "ci", "lockfile missing");
        const rep = formatErrorMessage(e, "/root/.npm");
        expect(rep.code.eql("ENOLOCK"));
        expect(rep.suggestion.contains("--package-lock-only"));

        let manifest = PackageManifest.init("my-app", "1.0.0");
        * = manifest.addDep("lodash", "^4.17.0", .prod);
        * = manifest.addDep("jest", "^29.0.0", .dev);

        let tree = ArboristTree.init("my-app", "1.0.0");
        let sri = MedStr{};
        computeSha512Sri("lodash-4.17.21", &sri);
        const lodash_id = tree.addChildPackage(0, "lodash", "4.17.21", .prod, "https://registry.npmjs.org/lodash/-/lodash-4.17.21.tgz", sri.slice()).?;
        tree.nodes[lodash_id].license.set("MIT");
        tree.nodes[lodash_id].funding_url.set("https://opencollective.com/lodash");
        const jest_id = tree.addChildPackage(0, "jest", "29.7.0", .dev, "https://registry.npmjs.org/jest/-/jest-29.7.0.tgz", sri.slice()).?;
        tree.nodes[jest_id].license.set("MIT");
        * = tree.addEdge(0, "lodash", "^4.17.0", .prod);
        * = tree.addEdge(0, "jest", "^29.0.0", .dev);
        tree.resolveAllEdges();

        const lval = validateLockfile(manifest, tree);
        expect(lval.valid);

        let exp = HugeStr{};
        expect(explainDep(tree, "lodash", &exp));
        expect(exp.contains("lodash@4.17.21"));

        // Lockfile v3 round-trip
        const lf = lockfileFromTree(tree, 3);
        let lf_json = HugeStr{};
        serializeLockfileJson(lf, &lf_json);
        expect(detectLockfileVersionFromJson(lf_json.slice()).? == 3);
        const rebuilt_tree = treeFromLockfile(lf);
        expect(rebuilt_tree.node_count == tree.node_count);

        // Audit report
        let advs: [1]Advisory = .{
            Advisory.init(1001, "lodash", "<4.17.22", .high, "Prototype Pollution"),
        };
        advs[0].patched_version.set("4.17.22");
        const arep = evaluateAudit(tree, &advs, false);
        expect(arep.vuln_count == 1);
        expect(arep.shouldFail(.moderate));
        expect(!arep.shouldFail(.critical));
        expect(cvssScoreToSeverity(9.8) == .critical);
        expect(meetsAuditLevel(.high, .moderate));
        let asum = HugeStr{};
        formatAuditSummary(arep, &asum);
        expect(asum.contains("1 high"));
        expect(verifyTreeSignatures(tree).verified_signatures == 2);

        // SBOM CycloneDX & SPDX
        const cdx = generateSbom(tree, .cyclonedx, .application, false);
        let cdx_json = HugeStr{};
        formatCycloneDxJson(cdx, &cdx_json);
        expect(cdx_json.contains("CycloneDX"));
        expect(cdx_json.contains("pkg:npm/lodash@4.17.21"));

        const spdx = generateSbom(tree, .spdx, .library, false);
        let spdx_json = HugeStr{};
        formatSpdxJson(spdx, &spdx_json);
        expect(spdx_json.contains("SPDX-2.3"));

        // npm query selectors
        const q_prod = executeQuery(tree, ".prod[license=MIT]:semver(^4.0.0)");
        expect(q_prod.valid and q_prod.count == 1);
        const q_not_dev = executeQuery(tree, ":not(.dev)");
        expect(q_not_dev.valid and q_not_dev.count == 2); // root + lodash
        let qjson = HugeStr{};
        formatQueryJson(tree, q_prod, &qjson);
        expect(qjson.contains("lodash"));

        // Overrides
        let ovs = OverrideSet{};
        expect(ovs.addRule("lodash", "4.17.22", manifest));
        const ov_rep = applyOverridesToTree(&tree, ovs);
        expect(ov_rep.edges_overridden == 1);

        // Funding & Shrinkwrap analytics
        const frep = collectFundingReport(tree);
        expect(frep.group_count == 1);
        let ftree = HugeStr{};
        formatFundingReportTree(frep, &ftree);
        expect(ftree.contains("opencollective"));
        expect(collectInstalledShallow(tree, false).count == 1);
        expect(collectLicenseInventory(tree).count == 1);
}

fn testSection6() {
    // 6. Workspaces, Lifecycle, Allow-Scripts, Pack, Tarball, Diff, Resolver, Cache, NPX & Security
        expect(matchWorkspaceGlob("packages/*", "packages/core"));
        expect(!matchWorkspaceGlob("packages/*", "packages/a/b"));
        expect(matchWorkspaceGlob("packages/**", "packages/a/b"));

        let ws_set = WorkspaceSet{};
        let w_core = WorkspaceInfo.init("@acme/core", "1.0.0", "packages/core");
        let w_cli = WorkspaceInfo.init("@acme/cli", "1.0.0", "packages/cli");
        * = w_cli.addDep("@acme/core");
        * = ws_set.add(w_cli);
        * = ws_set.add(w_core);

        const topo = topologicalSortWorkspaces(ws_set);
        expect(!topo.has_cycle and topo.count == 2);
        expect(ws_set.items[topo.order[0]].name.eql("@acme/core"));

        const flts: [1][]const u8 = .{ "@acme/cli" };
        const filtered = filterWorkspaces(ws_set, &flts);
        expect(filtered.count == 1);

        const ws_plan = planWorkspaceCommand("root", "1.0.0", "/repo", ws_set, &flts, true, true);
        expect(ws_plan.count == 2);

        // Lifecycle hooks & allow-scripts
        let pm = PackageManifest.init("pkg", "1.0.0");
        * = pm.addScript("pretest", "npm run lint");
        * = pm.addScript("test", "vitest");
        * = pm.addScript("posttest", "echo done");
        const splan = planScriptExecution(pm, "test", "/repo", false);
        expect(splan.count == 3);
        const senv = buildScriptEnv(pm, "test", "vitest", "/repo");
        expect(std.mem.eql(u8, senv.get("npm_lifecycle_event").?, "test"));

        let policy = AllowScriptsPolicy.init(.strict_allowlist);
        * = policy.approve("esbuild");
        * = policy.deny("evil-pkg");
        expect(policy.evaluate("esbuild") == .approved);
        expect(policy.evaluate("evil-pkg") == .denied);
        expect(policy.evaluate("unknown-pkg") == .pending_review);

        // Pack & Ignore rules + POSIX ustar header
        let ig = IgnoreRuleSet{};
        * = ig.parseContent("*.log\ndist/\n!dist/keep.js\n");
        expect(ig.isIgnored("debug.log", false));
        let tname = MedStr{};
        formatTarballName("@scope/my-pkg", "3.2.1", &tname);
        expect(tname.eql("scope-my-pkg-3.2.1.tgz"));

        const cands: [3]PackFileEntry = .{
            PackFileEntry{ .path = PathStr.from("package.json"), .size = 120 },
            PackFileEntry{ .path = PathStr.from("index.js"), .size = 450 },
            PackFileEntry{ .path = PathStr.from("debug.log"), .size = 90 },
        };
        const pack = resolvePackFiles(pm, &cands, ig);
        expect(pack.file_count == 2);

        let th = TarHeader{};
        th.name.set("package/index.js");
        th.size = 450;
        let block: [TAR_BLOCK_SIZE]u8 = undefined;
        expect(buildUstarHeader(th, &block));
        const parsed_th = parseUstarHeader(&block);
        expect(parsed_th.valid and parsed_th.name.eql("package/index.js") and parsed_th.size == 450);
        expect(isSafeTarExtractPath("package/index.js"));
        expect(!isSafeTarExtractPath("../etc/passwd"));

        // Manifest JSON parser & validator
        const raw_pkg = "{\"name\":\"hello-cp\",\"version\":\"1.2.3\",\"license\":\"MIT\",\"dependencies\":{\"lodash\":\"^4.17.21\"},\"scripts\":{\"test\":\"echo ok\"}}";
        const mp = parsePackageJson(raw_pkg);
        expect(mp.ok and mp.manifest.name.eql("hello-cp") and mp.manifest.dep_count == 1);
        const vrep = validateManifestForPublish(mp.manifest);
        expect(vrep.isPublishable());

        // SPDX, Security, CIDR, HTTP, Exports, Diff, NPX, Cache, Resolver
        expect(validatePackageLicense("(MIT OR Apache-2.0)").valid);
        expect(std.mem.eql(u8, correctSpdxLicenseId("apache 2.0").?, "Apache-2.0"));
        expect(meetsMinReleaseAge("2026-01-01T00:00:00Z", "2026-01-10T00:00:00Z", 7));
        expect(!meetsMinReleaseAge("2026-01-08T00:00:00Z", "2026-01-10T00:00:00Z", 7));
        expect(isValidOtpCode("123456"));
        expect(parseCidrBlock("10.0.0.0/8").valid and validateCidrList("10.0.0.0/8, 2001:db8::/32"));
        expect(shouldBypassProxy("https://internal.corp/pkg", "*.corp,localhost"));
        expect(computeRetryDelayMs(RetryConfig{}, 0) == 10000);
        expect(isValidUuid("550e8400-e29b-41d4-a716-446655440000"));
        expect(validateNodeEngine("22.12.0", "").supported);
        expect(checkUpdateNotifier("12.2.3", "12.3.0").has_update);

        let emap = ExportsMap{};
        * = emap.add(".", .import_cond, "./dist/esm/index.js");
        * = emap.add(".", .require_cond, "./dist/cjs/index.cjs");
        let etarget = PathStr{};
        const conds: [2]ExportCondition = .{ .import_cond, .default_cond };
        expect(emap.resolve(".", &conds, &etarget) and etarget.eql("./dist/esm/index.js"));

        const udiff = computeUnifiedDiff("a.txt", "a.txt", "line1\nline2\n", "line1\nline2-mod\n", DiffOptions{});
        expect(!udiff.identical and udiff.insertions == 1 and udiff.deletions == 1);

        const npx_argv: [3][]const u8 = .{ "-y", "cowsay@1.5.0", "hello" };
        const npx_inv = parseNpxArgs(&npx_argv);
        expect(npx_inv.valid and npx_inv.prompt_policy == .auto_yes and npx_inv.command.eql("cowsay@1.5.0"));
        const bin_res = resolveNpxBin(npx_inv, pm, "/repo", "/root/.npm");
        expect(bin_res.requires_install);

        let cs = CacheStore.init("/root/.npm");
        expect(cs.put("k1", "payload", 1000, 300));
        expect(cs.lookup("k1", 2000, .default_policy) != null);
        expect(cs.verify().verified_content == 1);

        let cat = RegistryCatalog{};
        * = cat.register(CatalogEntry.init("lodash", "4.17.21"));
        const rres = buildIdealTreeFromCatalog(mp.manifest, cat, OverrideSet{}, ResolveOptions{});
        expect(rres.ok and rres.tree.node_count == 2);
        expect(computeBuildOrder(rres.tree).count == 1);
        expect(analyzePeerDependencies(rres.tree).isHealthy());

}

fn testSection7() {
        // End-to-end NpmCli execution
        let cli = NpmCli.init("demo-app", "1.0.0");
        const cmd_inst: [2][]const u8 = .{ "i", "chalk@5.3.0" };
        const r_inst = cli.run(&cmd_inst);
        expect(r_inst.ok and r_inst.added_count == 1);

        const cmd_ver: [2][]const u8 = .{ "version", "minor" };
        const r_ver = cli.run(&cmd_ver);
        expect(r_ver.ok and cli.manifest.version.eql("1.1.0"));

        const cmd_ping: [1][]const u8 = .{"ping"};
        expect(cli.run(&cmd_ping).ok);

        const cmd_help_search = searchHelpCatalog("sbom");
        expect(cmd_help_search.count >= 1);
}

fn main(): !void {
    testSection1();
    testSection2();
    testSection3();
    testSection4();
    testSection5();
    testSection6();
    testSection7();
}
