// cap_cp/src/cloudPublish.cp
// Cloud registry (`capdux.org`) publish preflight & protocol rewriter built directly on
// Bun-derived `cap:pkg` (`isValidPublishPkgName`, `isValidPublishSemver`, `buildPublishPutUrl`)
// and `cap:semver` — zero wheel reinvention, 100% Strict-RAII (0 bytes leaked).

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    isValidPublishPkgName,
    isValidPublishSemver,
    buildPublishPutUrl,
    isCatalogProtocol,
} from "cap:pkg";
import { CapManifest, KvEntry, WorkspaceConfig, parseManifest, deinitKvVec } from "./manifest.cp";
import {
    WorkspaceMember,
    resolveCatalogSpec,
    resolveWorkspaceVersion,
} from "./workspace.cp";
import { joinPath2, readFileOwned } from "./fastfs.cp";

pub err CloudPublishError {
    OutOfMemory,
    InvalidManifest,
    InvalidPackageName,
    InvalidSemver,
    UnresolvedProtocolDep,
    UrlBuildFailed,
}

pub struct CloudPublishPlan {
    pub pkg_name: OwnedBytes,
    pub version: OwnedBytes,
    pub registry_url: OwnedBytes,
    pub put_url: OwnedBytes,
    pub rewritten_deps: ManagedVec<KvEntry>,

    ~init() {
        _.pkg_name.~init();
        _.version.~init();
        _.registry_url.~init();
        _.put_url.~init();
        deinitKvVec(&_.rewritten_deps);
    }
}

fn cloneStr(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!CloudPublishError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return CloudPublishError.OutOfMemory;
    return out;
}

/// Prepares a cloud publish plan for `pkg_dir` targeting `registry_url` (defaults to `https://capdux.org`):
/// - Validates package name & Semver via `cap:pkg` `isValidPublishPkgName` / `isValidPublishSemver`
/// - Rewrites every `workspace:*`/`workspace:^`/`workspace:~` and `catalog:`/`catalog:<name>` dependency
///   into its concrete Semver range so published manifests never leak local protocols!
/// - Computes the exact npm/capdux-compatible `PUT /<encoded_pkg>` URL via `cap:pkg` `buildPublishPutUrl`.
pub fn prepareCloudPublishPlan(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    registry_url_override: []const u8,
    ws_cfg: &WorkspaceConfig,
    members: &ManagedVec<WorkspaceMember>,
): CloudPublishPlan!CloudPublishError {
    const mf_path = joinPath2(alloc, pkg_dir, "cap.json") catch return CloudPublishError.OutOfMemory;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return CloudPublishError.InvalidManifest;
    const mf = parseManifest(alloc, raw.asSlice()) catch return CloudPublishError.InvalidManifest;

    const name = mf.name.asSlice();
    const ver = mf.version.asSlice();
    if (!isValidPublishPkgName(name)) return CloudPublishError.InvalidPackageName;
    if (!isValidPublishSemver(ver)) return CloudPublishError.InvalidSemver;

    const reg_url = if (registry_url_override.len > 0)
        registry_url_override
    else if (mf.registry.asSlice().len > 0)
        mf.registry.asSlice()
    else
        "https://capdux.org";

    let url_buf: [512]u8 = [0; 512];
    const url_len = buildPublishPutUrl(reg_url, name, url_buf[0..]) catch return CloudPublishError.UrlBuildFailed;

    let rewritten = ManagedVec<KvEntry>.init(alloc);
    let i: usize = 0;
    while (i < mf.deps.items.len) : (i += 1) {
        const d = &mf.deps.items[i];
        const dep_name = d.key.asSlice();
        const dep_spec = d.val.asSlice();

        if (std.mem.startsWith(u8, dep_spec, "workspace:")) {
            const concrete = resolveWorkspaceVersion(alloc, dep_spec, dep_name, members) catch {
                deinitKvVec(&rewritten);
                return CloudPublishError.UnresolvedProtocolDep;
            };
            const k = cloneStr(alloc, dep_name)?;
            rewritten.push(KvEntry{ key: move k, val: move concrete }) catch {
                deinitKvVec(&rewritten);
                return CloudPublishError.OutOfMemory;
            };
        } else if (isCatalogProtocol(dep_spec)) {
            const concrete = resolveCatalogSpec(alloc, dep_spec, dep_name, ws_cfg) catch {
                deinitKvVec(&rewritten);
                return CloudPublishError.UnresolvedProtocolDep;
            };
            const k = cloneStr(alloc, dep_name)?;
            rewritten.push(KvEntry{ key: move k, val: move concrete }) catch {
                deinitKvVec(&rewritten);
                return CloudPublishError.OutOfMemory;
            };
        } else {
            const k = cloneStr(alloc, dep_name)?;
            const v = cloneStr(alloc, dep_spec)?;
            rewritten.push(KvEntry{ key: move k, val: move v }) catch {
                deinitKvVec(&rewritten);
                return CloudPublishError.OutOfMemory;
            };
        }
    }

    return CloudPublishPlan{
        pkg_name: cloneStr(alloc, name)?,
        version: cloneStr(alloc, ver)?,
        registry_url: cloneStr(alloc, reg_url)?,
        put_url: cloneStr(alloc, url_buf[0..url_len])?,
        rewritten_deps: move rewritten,
    };
}
