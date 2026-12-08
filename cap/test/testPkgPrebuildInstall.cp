import {
    PackageMeta,
    PackageBinary,
    EnvConfig,
    RcConfig,
    ReleaseAsset,
    ReleaseInfo,
    InstallAction,
    LogLevel,
    getDownloadUrl,
    getApiUrl,
    getAssetUrl,
    getEnvPrefix,
    cachedPrebuild,
    localPrebuild,
    tempFile,
    packageOrigin,
    noPrebuiltsMessage,
    invalidArchiveMessage,
    applyProxy,
    findAssetIdFromReleases,
    resolveRc,
    createLogger,
    isUnsupportedElectron,
    isNodeAddonPath,
    planInstall
} from "prebuild-install";
import { exists, mkdir, writeFileSync, remove, rmdir } from "cap:fs";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const pkg = PackageMeta {
        name: "@scope/native-addon",
        version: "2.4.1",
        repository: "git+https://github.com/org/native-addon.git",
    };
    const env = EnvConfig {
        home_dir: "/tmp/cp_test_pbi_home",
        https_proxy: "http://user:pass@proxy.local:8080",
    };
    const rc = resolveRc(&pkg, RcConfig {
        target: "20.11.0",
        runtime: "node",
        abi: "115",
        arch: "x64",
        platform: "linux",
        libc: "glibc",
    }, &env);

    // glibc normalized to empty on linux
    if (rc.libc.len != 0) return error.ExpectedEmptyGlibc;

    const dlUrl = try getDownloadUrl(allocator, &pkg, &rc, &env);
    defer allocator.free(dlUrl);
    const expectedUrl = "https://github.com/org/native-addon/releases/download/v2.4.1/native-addon-v2.4.1-node-v115-linux-x64.tar.gz";
    if (!std.mem.eql(u8, dlUrl, expectedUrl)) return error.BadDownloadUrl;

    const apiUrl = try getApiUrl(allocator, &pkg);
    defer allocator.free(apiUrl);
    if (!std.mem.eql(u8, apiUrl, "https://api.github.com/repos/org/native-addon/releases")) return error.BadApiUrl;

    const assetUrl = try getAssetUrl(allocator, &pkg, 998877);
    defer allocator.free(assetUrl);
    if (!std.mem.eql(u8, assetUrl, "https://api.github.com/repos/org/native-addon/releases/assets/998877")) return error.BadAssetUrl;

    const envPrefix = try getEnvPrefix(allocator, "@scope/native-addon");
    defer allocator.free(envPrefix);
    if (!std.mem.eql(u8, envPrefix, "npm_config_scope_native_addon")) return error.BadEnvPrefix;

    // Proxy tunnel detection
    let logger = createLogger(&rc, &env);
    const req = applyProxy(dlUrl, &rc, &logger);
    const tunnel = req.proxy orelse return error.ExpectedProxy;
    if (!std.mem.eql(u8, tunnel.tunnel_fn, "httpsOverHttp")) return error.BadTunnelFn;
    if (!std.mem.eql(u8, tunnel.host, "proxy.local") || tunnel.port != 8080 || !tunnel.has_auth) {
        return error.BadProxyFields;
    }

    // GitHub release asset lookup
    const assets: [1]ReleaseAsset = [ ReleaseAsset { id: 4242, browser_download_url: dlUrl } ];
    const releases: [1]ReleaseInfo = [ ReleaseInfo { tag_name: "v2.4.1", assets: &assets } ];
    const assetId = (try findAssetIdFromReleases(allocator, &releases, &pkg, &rc, dlUrl)) orelse return error.ExpectedAssetId;
    if (assetId != 4242) return error.WrongAssetId;

    // Cached path & temp file
    const cached = try cachedPrebuild(allocator, dlUrl, &env);
    defer allocator.free(cached);
    if (std.mem.indexOf(u8, cached, "_prebuilds/") == null) return error.BadCachePath;
    const tmp = try tempFile(allocator, cached, 1234, 0xabcd);
    defer allocator.free(tmp);
    if (!std.mem.endsWith(u8, tmp, ".1234-abcd.tmp")) return error.BadTempFile;

    // Install planner: local prebuild detection
    const localDir = "/tmp/cp_test_pbi_local";
    if (!exists(localDir)) mkdir(localDir);
    const rcLocal = RcConfig {
        target: rc.target,
        runtime: rc.runtime,
        abi: rc.abi,
        node_abi: rc.node_abi,
        arch: rc.arch,
        platform: rc.platform,
        libc: rc.libc,
        local_prebuilds: localDir,
    };
    const localFile = try localPrebuild(allocator, dlUrl, &rcLocal, &env);
    defer allocator.free(localFile);
    writeFileSync(localFile, "fake-tarball");
    defer {
        if (exists(localFile)) remove(localFile);
        if (exists(localDir)) rmdir(localDir);
    }

    let planLocal = try planInstall(allocator, &pkg, &rcLocal, &env);
    defer planLocal.deinit(allocator);
    if (planLocal.action != InstallAction.UseLocalPrebuild) return error.ExpectedLocalPlan;

    // Git origin skip
    const gitPkg = PackageMeta {
        name: pkg.name,
        version: pkg.version,
        repository: pkg.repository,
        from: "git+https://github.com/org/native-addon.git",
    };
    let planGit = try planInstall(allocator, &gitPkg, &rc, &env);
    defer planGit.deinit(allocator);
    if (planGit.action != InstallAction.SkipGitOrigin) return error.ExpectedGitSkip;

    // Electron 4 ABI 64 guard + addon path check + error messages
    const badElec = RcConfig { runtime: "electron", target: "4.0.0", abi: "64" };
    if (!isUnsupportedElectron(&badElec)) return error.ExpectedBadElectron;
    if (!isNodeAddonPath("build/Release/binding.node") || isNodeAddonPath("README.md")) return error.BadAddonCheck;

    const msg = try noPrebuiltsMessage(allocator, &rc);
    defer allocator.free(msg);
    if (std.mem.indexOf(u8, msg, "No prebuilt binaries found") == null) return error.BadErrMsg;
    if (std.mem.indexOf(u8, invalidArchiveMessage(), ".node") == null) return error.BadArchiveMsg;
}
