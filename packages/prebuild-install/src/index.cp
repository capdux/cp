// Source: npm/prebuild-install@7.1.3 (https://github.com/prebuild/prebuild-install, MIT) | Upstream LOC: 554 -> CP LOC: 664 (119.9%)
import { exists } from "cap:fs";
const std = @import("std");

export {
    LogLevel,
    logLevelRank,
    parseLogLevel,
    Logger,
    PackageBinary,
    PackageMeta,
    EnvConfig,
    RcConfig,
    ProxyTunnel,
    RequestOptions,
    ReleaseAsset,
    ReleaseInfo,
    InstallAction,
    InstallPlan,
} from "./types.cp";

export {
    DEFAULT_PACKAGE_TEMPLATE,
    stripScope,
    trimSlashes,
    githubFromRepo,
    getEnvPrefix,
    urlTemplate,
    getDownloadUrl,
    getApiUrl,
    getAssetUrl,
    npmCache,
    prebuildCache,
    cachedPrebuild,
    localPrebuild,
    tempFile,
    packageOrigin,
    noPrebuiltsMessage,
    invalidArchiveMessage,
} from "./util.cp";

export {
    parseProxyTunnel,
    applyProxy,
    findAssetIdFromReleases,
    resolveRc,
    createLogger,
} from "./proxy.cp";

import { PackageMeta, RcConfig, EnvConfig, InstallAction, InstallPlan } from "./types.cp";
import { getDownloadUrl, localPrebuild, cachedPrebuild, packageOrigin } from "./util.cp";

pub fn isUnsupportedElectron(opts: *const RcConfig): bool {
    return std.mem.eql(u8, opts.runtime, "electron")
        && opts.target.len > 0
        && opts.target[0] == '4'
        && std.mem.eql(u8, opts.abi, "64");
}

pub fn isNodeAddonPath(entry_name: []const u8): bool {
    if (entry_name.len < 5) return false;
    const suffix = entry_name[entry_name.len - 5..];
    return std.ascii.eqlIgnoreCase(suffix, ".node");
}

pub fn planInstall(allocator: std.mem.Allocator, pkg: *const PackageMeta, opts: *const RcConfig, env: *const EnvConfig): !InstallPlan {
    if (isUnsupportedElectron(opts)) {
        return InstallPlan {
            action: InstallAction.SkipUnsupportedElectron,
            target_path: "",
            download_url: "",
        };
    }

    if (!opts.force) {
        if (origin := packageOrigin(env, pkg)) {
            if (origin.len > 4 && std.mem.startsWith(u8, origin, "git+")) {
                return InstallPlan {
                    action: InstallAction.SkipGitOrigin,
                    target_path: "",
                    download_url: "",
                };
            }
        }
        if (opts.build_from_source) {
            return InstallPlan {
                action: InstallAction.SkipBuildFromSource,
                target_path: "",
                download_url: "",
            };
        }
    }

    const dl_url = try getDownloadUrl(allocator, pkg, opts, env);
    errdefer { unsafe { allocator.free(dl_url); } }

    if (!opts.nolocal) {
        const local_path = try localPrebuild(allocator, dl_url, opts, env);
        if (exists(local_path)) {
            return InstallPlan {
                action: InstallAction.UseLocalPrebuild,
                target_path: local_path,
                download_url: dl_url,
            };
        }
        unsafe { allocator.free(local_path); }
    }

    const cache_path = try cachedPrebuild(allocator, dl_url, env);
    if (exists(cache_path)) {
        return InstallPlan {
            action: InstallAction.UseCachedPrebuild,
            target_path: cache_path,
            download_url: dl_url,
        };
    }

    if (opts.token != null) {
        return InstallPlan {
            action: InstallAction.LookupGithubAsset,
            target_path: cache_path,
            download_url: dl_url,
        };
    }

    return InstallPlan {
        action: InstallAction.DownloadRemote,
        target_path: cache_path,
        download_url: dl_url,
    };
}
