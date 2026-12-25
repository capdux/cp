// cap_cp/src/installer.cp
// Unified Strict-RAII Installer for `cap_cp` Stage 2:
// - `installProject`: Monorepo workspaces + `!exclude` + `catalog:` + `--filter` + `--frozen-lockfile`
// - Native highest-priority `.cap/local-overrides.json` preservation (`cap install` NEVER clobbers local links!)
// - Local ecosystem fallback (`/data/dev/cp/packages/<pkg>`) + global cache (`~/.cap/cache/pkgs/<pkg>@<ver>`)
// - `addDependency` / `removeDependency`: clean `cap.json` updates + incremental lockfile sync

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import { CapManifest, KvEntry, WorkspaceConfig, parseManifest } from "./manifest.cp";
import {
    WorkspaceMember,
    discoverWorkspaces,
    selectWorkspacesTopo,
    deinitMembersVec,
} from "./workspace.cp";
import {
    resolveEffectiveDependency,
    ResolveSource,
} from "./localStore.cp";
import {
    CapLockfile,
    loadLockfile,
    saveLockfile,
    verifyFrozenMatch,
} from "./lockfile.cp";
import { syncPackageBinaryRelease } from "./binaryRelease.cp";
import {
    joinPath2,
    joinPath3,
    ensureDir,
    atomicSymlinkSwap,
    removeFileOrLink,
    readFileOwned,
    sanitizePkgName,
} from "./fastfs.cp";

pub err InstallerError {
    OutOfMemory,
    IoFailed,
    InvalidManifest,
    WorkspaceFailed,
    PackageNotFound,
    FrozenLockfileMismatch,
}

pub struct InstallOptions {
    pub frozen_lockfile: bool,
    pub production: bool,
    pub fetch_binaries: bool,
    pub filter_expr: []const u8,
    pub all_workspaces: bool,
    pub ecosystem_dir: []const u8,
}

pub struct InstallSummary {
    pub total_installed: usize,
    pub local_overrides_applied: usize,
    pub workspaces_linked: usize,
    pub catalog_resolved: usize,
    pub ecosystem_linked: usize,
    pub cloud_pending: usize,
    pub binaries_fetched: usize,
}

pub fn defaultInstallOptions(): InstallOptions {
    return InstallOptions{
        frozen_lockfile: false,
        production: false,
        fetch_binaries: false,
        filter_expr: "",
        all_workspaces: true,
        ecosystem_dir: "/data/dev/cp/packages",
    };
}

/// Checks if a package exists in local CP ecosystem directory (e.g. `/data/dev/cp/packages/@cap/kicad`).
fn findEcosystemPkgDir(
    alloc: std.mem.Allocator,
    ecosystem_dir: []const u8,
    pkg_name: []const u8,
): OwnedBytes?!InstallerError {
    if (ecosystem_dir.len == 0) return null;
    const cand = joinPath2(alloc, ecosystem_dir, pkg_name) catch return InstallerError.OutOfMemory;
    const mf_path = joinPath2(alloc, cand.asSlice(), "cap.json") catch return InstallerError.OutOfMemory;
    if (exists(mf_path.asSlice())) {
        return cand;
    }
    return null;
}

/// Checks global cache `<cap_home>/cache/pkgs/<safe_pkg>@<ver>`.
fn findCachedCloudPkg(
    alloc: std.mem.Allocator,
    cap_home: []const u8,
    pkg_name: []const u8,
    ver: []const u8,
): OwnedBytes?!InstallerError {
    const safe = sanitizePkgName(alloc, pkg_name) catch return InstallerError.OutOfMemory;
    let tag = OwnedBytes.init(alloc);
    tag.appendFmt("{s}@{s}", .{ safe.asSlice(), ver }) catch return InstallerError.OutOfMemory;
    const dir = joinPath3(alloc, cap_home, "cache/pkgs", tag.asSlice()) catch return InstallerError.OutOfMemory;
    if (exists(dir.asSlice())) return dir;
    return null;
}

fn installOneDep(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    pkg_name: []const u8,
    declared_spec: []const u8,
    ws_cfg: &WorkspaceConfig,
    members: &ManagedVec<WorkspaceMember>,
    cap_home: []const u8,
    opts: InstallOptions,
    lk: *CapLockfile,
    summary: *InstallSummary,
): void!InstallerError {
    const eff = resolveEffectiveDependency(
        alloc,
        project_root,
        pkg_name,
        declared_spec,
        ws_cfg,
        members,
        cap_home,
    ) catch return InstallerError.PackageNotFound;

    const dst_link = joinPath3(alloc, project_root, "cap_modules", pkg_name) catch return InstallerError.OutOfMemory;

    if (eff.source == ResolveSource.LocalOverrideCurrent || eff.source == ResolveSource.LocalOverridePinned) {
        atomicSymlinkSwap(alloc, eff.target_path.asSlice(), dst_link.asSlice()) catch return InstallerError.IoFailed;
        let res_str = OwnedBytes.init(alloc);
        res_str.appendFmt("local-override:{s}", .{eff.resolved_spec.asSlice()}) catch return InstallerError.OutOfMemory;
        lk.upsert(alloc, pkg_name, eff.resolved_spec.asSlice(), res_str.asSlice(), "local") catch return InstallerError.OutOfMemory;
        summary.local_overrides_applied += 1;
        summary.total_installed += 1;
        return;
    }

    if (eff.source == ResolveSource.WorkspaceMember) {
        atomicSymlinkSwap(alloc, eff.target_path.asSlice(), dst_link.asSlice()) catch return InstallerError.IoFailed;
        let res_str = OwnedBytes.init(alloc);
        res_str.appendFmt("workspace:{s}", .{eff.target_path.asSlice()}) catch return InstallerError.OutOfMemory;
        lk.upsert(alloc, pkg_name, eff.resolved_spec.asSlice(), res_str.asSlice(), "workspace") catch return InstallerError.OutOfMemory;
        summary.workspaces_linked += 1;
        summary.total_installed += 1;
        return;
    }

    if (eff.source == ResolveSource.FileLocal) {
        if (!exists(eff.target_path.asSlice())) return InstallerError.PackageNotFound;
        atomicSymlinkSwap(alloc, eff.target_path.asSlice(), dst_link.asSlice()) catch return InstallerError.IoFailed;
        lk.upsert(alloc, pkg_name, "0.0.0-file", eff.resolved_spec.asSlice(), "file") catch return InstallerError.OutOfMemory;
        summary.total_installed += 1;
        return;
    }

    // CatalogCloud or CloudRegistry: check local ecosystem -> global cache -> record cloud spec
    if (eff.source == ResolveSource.CatalogCloud) {
        summary.catalog_resolved += 1;
    }

    const eco_opt = findEcosystemPkgDir(alloc, opts.ecosystem_dir, pkg_name)?;
    if (eco_opt != null) {
        let eco_dir = eco_opt.?;
        defer eco_dir.~init();
        atomicSymlinkSwap(alloc, eco_dir.asSlice(), dst_link.asSlice()) catch return InstallerError.IoFailed;
        if (opts.fetch_binaries) {
            const bin_opt = syncPackageBinaryRelease(alloc, project_root, eco_dir.asSlice(), cap_home) catch {
                return InstallerError.IoFailed;
            };
            if (bin_opt != null) {
                let bin_res = bin_opt.?;
                defer bin_res.~init();
                summary.binaries_fetched += 1;
            }
        }
        let res_str = OwnedBytes.init(alloc);
        res_str.appendFmt("ecosystem:{s}", .{eco_dir.asSlice()}) catch return InstallerError.OutOfMemory;
        lk.upsert(alloc, pkg_name, eff.resolved_spec.asSlice(), res_str.asSlice(), "local-eco") catch return InstallerError.OutOfMemory;
        summary.ecosystem_linked += 1;
        summary.total_installed += 1;
        return;
    }

    const cached_opt = findCachedCloudPkg(alloc, cap_home, pkg_name, eff.resolved_spec.asSlice())?;
    if (cached_opt != null) {
        let cached_dir = cached_opt.?;
        defer cached_dir.~init();
        atomicSymlinkSwap(alloc, cached_dir.asSlice(), dst_link.asSlice()) catch return InstallerError.IoFailed;
        let res_str = OwnedBytes.init(alloc);
        res_str.appendFmt("capdux-cache:{s}", .{eff.resolved_spec.asSlice()}) catch return InstallerError.OutOfMemory;
        lk.upsert(alloc, pkg_name, eff.resolved_spec.asSlice(), res_str.asSlice(), "cached") catch return InstallerError.OutOfMemory;
        summary.total_installed += 1;
        return;
    }

    // Record unresolved cloud spec for remote fetch (capdux.org)
    let res_str = OwnedBytes.init(alloc);
    res_str.appendFmt("capdux:{s}@{s}", .{ pkg_name, eff.resolved_spec.asSlice() }) catch return InstallerError.OutOfMemory;
    lk.upsert(alloc, pkg_name, eff.resolved_spec.asSlice(), res_str.asSlice(), "remote") catch return InstallerError.OutOfMemory;
    summary.cloud_pending += 1;
    summary.total_installed += 1;
}

/// Runs full project + Monorepo installation, honoring `.cap/local-overrides.json`, `workspaces`, `catalog:`,
/// `--filter`, and `--frozen-lockfile`.
pub fn installProject(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    cap_home: []const u8,
    opts: InstallOptions,
): InstallSummary!InstallerError {
    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return InstallerError.OutOfMemory;
    const raw_mf = readFileOwned(alloc, mf_path.asSlice()) catch return InstallerError.InvalidManifest;
    const mf = parseManifest(alloc, raw_mf.asSlice()) catch return InstallerError.InvalidManifest;

    const mods_dir = joinPath2(alloc, project_root, "cap_modules") catch return InstallerError.OutOfMemory;
    ensureDir(alloc, mods_dir.asSlice()) catch return InstallerError.IoFailed;

    let members = discoverWorkspaces(alloc, project_root, &mf.workspaces) catch return InstallerError.WorkspaceFailed;
    defer deinitMembersVec(&members);

    let lk = CapLockfile.init(alloc);
    let summary = InstallSummary{
        total_installed: 0,
        local_overrides_applied: 0,
        workspaces_linked: 0,
        catalog_resolved: 0,
        ecosystem_linked: 0,
        cloud_pending: 0,
        binaries_fetched: 0,
    };

    // 1. Auto-link all discovered workspace members into root `cap_modules/`
    let wi: usize = 0;
    while (wi < members.items.len) : (wi += 1) {
        const m = &members.items[wi];
        installOneDep(
            alloc,
            project_root,
            m.name.asSlice(),
            "workspace:*",
            &mf.workspaces,
            &members,
            cap_home,
            opts,
            &lk,
            &summary,
        )?;
    }

    // 2. Install root dependencies
    let di: usize = 0;
    while (di < mf.deps.items.len) : (di += 1) {
        const d = &mf.deps.items[di];
        installOneDep(
            alloc,
            project_root,
            d.key.asSlice(),
            d.val.asSlice(),
            &mf.workspaces,
            &members,
            cap_home,
            opts,
            &lk,
            &summary,
        )?;
    }
    if (!opts.production) {
        di = 0;
        while (di < mf.dev_deps.items.len) : (di += 1) {
            const d = &mf.dev_deps.items[di];
            installOneDep(
                alloc,
                project_root,
                d.key.asSlice(),
                d.val.asSlice(),
                &mf.workspaces,
                &members,
                cap_home,
                opts,
                &lk,
                &summary,
            )?;
        }
    }

    // 3. Install dependencies of selected workspace members (honoring `--filter` / `--workspaces`)
    if (members.items.len > 0) {
        const order = selectWorkspacesTopo(alloc, &members, opts.filter_expr, opts.all_workspaces && opts.filter_expr.len == 0) catch {
            return InstallerError.WorkspaceFailed;
        };
        let oi: usize = 0;
        while (oi < order.items.len) : (oi += 1) {
            const idx = order.items[oi];
            const m = &members.items[idx];
            const m_mf_path = joinPath2(alloc, m.abs_path.asSlice(), "cap.json") catch return InstallerError.OutOfMemory;
            const m_raw = readFileOwned(alloc, m_mf_path.asSlice()) catch continue;
            const m_mf = parseManifest(alloc, m_raw.asSlice()) catch continue;

            let md: usize = 0;
            while (md < m_mf.deps.items.len) : (md += 1) {
                const dep = &m_mf.deps.items[md];
                installOneDep(
                    alloc,
                    project_root,
                    dep.key.asSlice(),
                    dep.val.asSlice(),
                    &mf.workspaces,
                    &members,
                    cap_home,
                    opts,
                    &lk,
                    &summary,
                )?;
            }
        }
    }

    // 4. Verify `--frozen-lockfile` or persist `cap.lock`
    if (opts.frozen_lockfile) {
        const existing = loadLockfile(alloc, project_root) catch return InstallerError.FrozenLockfileMismatch;
        verifyFrozenMatch(&existing, &lk) catch return InstallerError.FrozenLockfileMismatch;
    } else {
        saveLockfile(alloc, project_root, &lk) catch return InstallerError.IoFailed;
    }

    return summary;
}

/// Adds or updates a dependency in `<project_root>/cap.json` (`dep` object) and runs `installProject`.
pub fn addDependency(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    pkg_name: []const u8,
    spec: []const u8,
    cap_home: []const u8,
    opts: InstallOptions,
): InstallSummary!InstallerError {
    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return InstallerError.OutOfMemory;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return InstallerError.InvalidManifest;
    const mf = parseManifest(alloc, raw.asSlice()) catch return InstallerError.InvalidManifest;

    // Rewrite minimal clean JSON preserving name, ver, dep (with new/updated entry)
    let out = OwnedBytes.init(alloc);
    out.appendFmt("{{\n  \"name\": \"{s}\",\n  \"ver\": \"{s}\",\n  \"dep\": {{\n", .{
        mf.name.asSlice(),
        mf.version.asSlice(),
    }) catch return InstallerError.OutOfMemory;

    let replaced = false;
    let count: usize = 0;
    let i: usize = 0;
    while (i < mf.deps.items.len) : (i += 1) {
        const d = &mf.deps.items[i];
        if (count > 0) out.appendSlice(",\n") catch return InstallerError.OutOfMemory;
        if (std.mem.eql(u8, d.key.asSlice(), pkg_name)) {
            out.appendFmt("    \"{s}\": \"{s}\"", .{ pkg_name, spec }) catch return InstallerError.OutOfMemory;
            replaced = true;
        } else {
            out.appendFmt("    \"{s}\": \"{s}\"", .{ d.key.asSlice(), d.val.asSlice() }) catch return InstallerError.OutOfMemory;
        }
        count += 1;
    }
    if (!replaced) {
        if (count > 0) out.appendSlice(",\n") catch return InstallerError.OutOfMemory;
        out.appendFmt("    \"{s}\": \"{s}\"", .{ pkg_name, spec }) catch return InstallerError.OutOfMemory;
    }
    out.appendSlice("\n  }\n}\n") catch return InstallerError.OutOfMemory;
    writeFileSync(mf_path.asSlice(), out.asSlice());

    return installProject(alloc, project_root, cap_home, opts);
}

/// Removes a dependency from `<project_root>/cap.json` and unlinks `cap_modules/<pkg>`.
pub fn removeDependency(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    pkg_name: []const u8,
    cap_home: []const u8,
    opts: InstallOptions,
): InstallSummary!InstallerError {
    const mf_path = joinPath2(alloc, project_root, "cap.json") catch return InstallerError.OutOfMemory;
    const raw = readFileOwned(alloc, mf_path.asSlice()) catch return InstallerError.InvalidManifest;
    const mf = parseManifest(alloc, raw.asSlice()) catch return InstallerError.InvalidManifest;

    let out = OwnedBytes.init(alloc);
    out.appendFmt("{{\n  \"name\": \"{s}\",\n  \"ver\": \"{s}\",\n  \"dep\": {{\n", .{
        mf.name.asSlice(),
        mf.version.asSlice(),
    }) catch return InstallerError.OutOfMemory;

    let count: usize = 0;
    let i: usize = 0;
    while (i < mf.deps.items.len) : (i += 1) {
        const d = &mf.deps.items[i];
        if (std.mem.eql(u8, d.key.asSlice(), pkg_name)) continue;
        if (count > 0) out.appendSlice(",\n") catch return InstallerError.OutOfMemory;
        out.appendFmt("    \"{s}\": \"{s}\"", .{ d.key.asSlice(), d.val.asSlice() }) catch return InstallerError.OutOfMemory;
        count += 1;
    }
    out.appendSlice("\n  }\n}\n") catch return InstallerError.OutOfMemory;
    writeFileSync(mf_path.asSlice(), out.asSlice());

    const link_path = joinPath3(alloc, project_root, "cap_modules", pkg_name) catch return InstallerError.OutOfMemory;
    removeFileOrLink(alloc, link_path.asSlice()) catch {};

    return installProject(alloc, project_root, cap_home, opts);
}
