// cap_cp/src/localStore.cp
// Next-generation Atomic Zero-Copy Local Package Registry & Project Override Engine:
// - `cap publish --local`: writes immutable clean snapshot into `<CAP_HOME>/local/store/<safe_pkg>/<ver>-r<rev>/`
//   and atomically swaps `<CAP_HOME>/local/current/<safe_pkg>` symlink (0 copies, 0 `push`, instant live update across N projects!)
// - `cap link <pkg>[@ver-rN]`: writes private `.cap/local-overrides.json` (auto-gitignored, NEVER mutates `cap.json`!)
//   and links root + workspace `cap_modules/<pkg>` to `<CAP_HOME>/local/current/<safe_pkg>` (or pinned revision)
// - `cap unlink <pkg>` / `--all`: removes override from `.cap/local-overrides.json` and clears local link so cloud package restores cleanly
// - Unified resolution precedence: `.cap/local-overrides.json` > `workspace:` > `catalog:` > `file:` > `capdux.org`
//   so `cap install` NEVER clobbers active local links!

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, writeFileSync } from "cap:fs";
import { CapManifest, KvEntry, WorkspaceConfig, parseManifest, deinitKvVec, deinitBytesVec } from "./manifest.cp";
import { WorkspaceMember, resolveCatalogSpec, resolveWorkspaceVersion } from "./workspace.cp";
import {
    joinPath2,
    joinPath3,
    ensureDir,
    ensureParentDir,
    atomicSymlinkSwap,
    removeFileOrLink,
    copyCleanPackageTree,
    listSubdirs,
    readFileOwned,
    ensureGitignoreLine,
    sanitizePkgName,
} from "./fastfs.cp";

pub err LocalStoreError {
    OutOfMemory,
    IoFailed,
    InvalidManifest,
    LocalPkgNotFound,
    InvalidOverridesJson,
}

pub struct PublishLocalResult {
    pub pkg_name: OwnedBytes,
    pub version: OwnedBytes,
    pub revision: u32,
    pub rev_tag: OwnedBytes,
    pub store_path: OwnedBytes,
    pub current_link: OwnedBytes,
    pub copied_files: usize,
    pub deps_changed: bool,

    ~init() {
        _.pkg_name.~init();
        _.version.~init();
        _.rev_tag.~init();
        _.store_path.~init();
        _.current_link.~init();
    }
}

pub enum ResolveSource {
    LocalOverrideCurrent,
    LocalOverridePinned,
    WorkspaceMember,
    CatalogCloud,
    FileLocal,
    CloudRegistry,
}

pub struct EffectiveResolution {
    pub source: ResolveSource,
    pub resolved_spec: OwnedBytes,
    pub target_path: OwnedBytes,

    ~init() {
        _.resolved_spec.~init();
        _.target_path.~init();
    }
}

fn cloneStr(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!LocalStoreError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return LocalStoreError.OutOfMemory;
    return out;
}

/// Computes a deterministic SHA-256 fingerprint of a package's declared dependencies (`deps`).
fn computeDepsHash(alloc: std.mem.Allocator, mf: &CapManifest): OwnedBytes!LocalStoreError {
    let buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < mf.deps.items.len) : (i += 1) {
        const d = &mf.deps.items[i];
        buf.appendSlice(d.key.asSlice()) catch return LocalStoreError.OutOfMemory;
        buf.appendByte('=') catch return LocalStoreError.OutOfMemory;
        buf.appendSlice(d.val.asSlice()) catch return LocalStoreError.OutOfMemory;
        buf.appendByte('\n') catch return LocalStoreError.OutOfMemory;
    }
    let digest: [32]u8 = [0; 32];
    std.crypto.hash.sha2.Sha256.hash(buf.asSlice(), &digest, .{});
    const hex = std.fmt.bytesToHex(digest, .lower);
    return cloneStr(alloc, hex[0..]);
}

/// Scans `<cap_home>/local/store/<safe_pkg>/` to find the next monotonic revision number for `<ver>`.
fn nextRevisionForVersion(
    alloc: std.mem.Allocator,
    pkg_store_dir: []const u8,
    ver: []const u8,
): u32!LocalStoreError {
    let subs = listSubdirs(alloc, pkg_store_dir) catch return 1;
    defer deinitBytesVec(&subs);
    let prefix = OwnedBytes.init(alloc);
    prefix.appendSlice(ver) catch return LocalStoreError.OutOfMemory;
    prefix.appendSlice("-r") catch return LocalStoreError.OutOfMemory;
    const pfx = prefix.asSlice();

    let max_rev: u32 = 0;
    let i: usize = 0;
    while (i < subs.items.len) : (i += 1) {
        const nm = subs.items[i].asSlice();
        if (std.mem.startsWith(u8, nm, pfx)) {
            const rev_num = std.fmt.parseInt(u32, nm[pfx.len..], 10) catch 0;
            if (rev_num > max_rev) max_rev = rev_num;
        }
    }
    return max_rev + 1;
}

/// Publishes `pkg_dir` into `<cap_home>/local/store/<safe_pkg>/<ver>-r<rev>/` and atomically swaps
/// `<cap_home>/local/current/<safe_pkg>` symlink -> instant zero-copy update for all linked projects!
pub fn publishLocal(
    alloc: std.mem.Allocator,
    pkg_dir: []const u8,
    cap_home: []const u8,
): PublishLocalResult!LocalStoreError {
    const mf_path = joinPath2(alloc, pkg_dir, "cap.json") catch return LocalStoreError.OutOfMemory;
    const raw_mf = readFileOwned(alloc, mf_path.asSlice()) catch return LocalStoreError.InvalidManifest;
    const mf = parseManifest(alloc, raw_mf.asSlice()) catch return LocalStoreError.InvalidManifest;
    if (mf.name.asSlice().len == 0) return LocalStoreError.InvalidManifest;

    const safe_pkg = sanitizePkgName(alloc, mf.name.asSlice()) catch return LocalStoreError.OutOfMemory;
    const pkg_store_dir = joinPath3(alloc, cap_home, "local/store", safe_pkg.asSlice()) catch return LocalStoreError.OutOfMemory;
    ensureDir(alloc, pkg_store_dir.asSlice()) catch return LocalStoreError.IoFailed;

    const rev = nextRevisionForVersion(alloc, pkg_store_dir.asSlice(), mf.version.asSlice())?;
    let rev_tag = OwnedBytes.init(alloc);
    rev_tag.appendFmt("{s}-r{d}", .{ mf.version.asSlice(), rev }) catch return LocalStoreError.OutOfMemory;

    const snapshot_dir = joinPath2(alloc, pkg_store_dir.asSlice(), rev_tag.asSlice()) catch return LocalStoreError.OutOfMemory;
    const copied_files = copyCleanPackageTree(alloc, pkg_dir, snapshot_dir.asSlice()) catch return LocalStoreError.IoFailed;

    // Detect whether dependency graph changed compared to previous `current` snapshot
    const new_deps_hash = computeDepsHash(alloc, &mf)?;
    const current_link = joinPath3(alloc, cap_home, "local/current", safe_pkg.asSlice()) catch return LocalStoreError.OutOfMemory;
    let deps_changed = false;
    const prev_meta_path = joinPath2(alloc, current_link.asSlice(), ".cap_local_meta.json") catch return LocalStoreError.OutOfMemory;
    if (exists(prev_meta_path.asSlice())) {
        const prev_meta = readFileOwned(alloc, prev_meta_path.asSlice()) catch null;
        if (prev_meta != null) {
            if (std.mem.indexOf(u8, prev_meta.?.asSlice(), new_deps_hash.asSlice()) == null) {
                deps_changed = true;
            }
        }
    }

    // Write snapshot metadata
    let meta_json = OwnedBytes.init(alloc);
    meta_json.appendFmt(
        "{{\"name\":\"{s}\",\"ver\":\"{s}\",\"rev\":{d},\"tag\":\"{s}\",\"deps_hash\":\"{s}\"}}\n",
        .{ mf.name.asSlice(), mf.version.asSlice(), rev, rev_tag.asSlice(), new_deps_hash.asSlice() },
    ) catch return LocalStoreError.OutOfMemory;
    const meta_path = joinPath2(alloc, snapshot_dir.asSlice(), ".cap_local_meta.json") catch return LocalStoreError.OutOfMemory;
    writeFileSync(meta_path.asSlice(), meta_json.asSlice());

    // Atomically swap `<cap_home>/local/current/<safe_pkg>` -> `<snapshot_dir>`
    atomicSymlinkSwap(alloc, snapshot_dir.asSlice(), current_link.asSlice()) catch return LocalStoreError.IoFailed;

    return PublishLocalResult{
        pkg_name: cloneStr(alloc, mf.name.asSlice())?,
        version: cloneStr(alloc, mf.version.asSlice())?,
        revision: rev,
        rev_tag: move rev_tag,
        store_path: move snapshot_dir,
        current_link: move current_link,
        copied_files: copied_files,
        deps_changed: deps_changed,
    };
}

pub fn overridesFilePath(alloc: std.mem.Allocator, project_root: []const u8): OwnedBytes!LocalStoreError {
    return joinPath2(alloc, project_root, ".cap/local-overrides.json") catch return LocalStoreError.OutOfMemory;
}

/// Loads `<project_root>/.cap/local-overrides.json` (returns empty vec if absent).
pub fn loadLocalOverrides(alloc: std.mem.Allocator, project_root: []const u8): ManagedVec<KvEntry>!LocalStoreError {
    let out = ManagedVec<KvEntry>.init(alloc);
    const path = overridesFilePath(alloc, project_root)?;
    if (!exists(path.asSlice())) return out;

    const raw = readFileOwned(alloc, path.asSlice()) catch return LocalStoreError.IoFailed;
    const parsed = std.json.parseFromSlice(std.json.Value, alloc, raw.asSlice(), .{}) catch {
        return LocalStoreError.InvalidOverridesJson;
    };
    defer parsed.deinit();

    if (parsed.value != .object) return LocalStoreError.InvalidOverridesJson;
    let it = parsed.value.object.iterator();
    while (entry := it.next()) {
        if (entry.value_ptr.* == .string) {
            const k = cloneStr(alloc, entry.key_ptr.*)?;
            const v = cloneStr(alloc, entry.value_ptr.*.string)?;
            out.push(KvEntry{ key: move k, val: move v }) catch return LocalStoreError.OutOfMemory;
        }
    }
    return out;
}

/// Saves `<project_root>/.cap/local-overrides.json` and ensures `.cap/` is in `.gitignore`.
pub fn saveLocalOverrides(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    entries: &ManagedVec<KvEntry>,
): void!LocalStoreError {
    const path = overridesFilePath(alloc, project_root)?;
    ensureParentDir(alloc, path.asSlice()) catch return LocalStoreError.IoFailed;

    let out = OwnedBytes.init(alloc);
    out.appendSlice("{\n") catch return LocalStoreError.OutOfMemory;
    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        const e = &entries.items[i];
        out.appendFmt("  \"{s}\": \"{s}\"", .{ e.key.asSlice(), e.val.asSlice() }) catch return LocalStoreError.OutOfMemory;
        if (i + 1 < entries.items.len) {
            out.appendSlice(",\n") catch return LocalStoreError.OutOfMemory;
        } else {
            out.appendByte('\n') catch return LocalStoreError.OutOfMemory;
        }
    }
    out.appendSlice("}\n") catch return LocalStoreError.OutOfMemory;
    writeFileSync(path.asSlice(), out.asSlice());
    ensureGitignoreLine(alloc, project_root, ".cap/") catch {};
}

/// Parses `pkg[@ver-rN]` into `(pkg_name, rev_tag_or_empty)`. Handles scoped names like `@cap/kicad@0.7.0-r1`.
pub fn splitPkgAndTag(spec: []const u8): struct { name: []const u8, tag: []const u8 } {
    let search_start: usize = 0;
    if (spec.len > 0 && spec[0] == '@') {
        // Skip scope `@scope/`
        let slash: usize = 1;
        while (slash < spec.len && spec[slash] != '/') : (slash += 1) {}
        search_start = if (slash < spec.len) slash + 1 else spec.len;
    }
    let i = search_start;
    while (i < spec.len) : (i += 1) {
        if (spec[i] == '@') {
            return .{ name: spec[0..i], tag: spec[i + 1 ..] };
        }
    }
    return .{ name: spec, tag: "" };
}

/// Resolves the physical directory inside `<cap_home>/local/` for a `local:current` or `local:<tag>` spec.
pub fn resolveLocalTargetDir(
    alloc: std.mem.Allocator,
    cap_home: []const u8,
    pkg_name: []const u8,
    override_val: []const u8,
): OwnedBytes!LocalStoreError {
    const safe_pkg = sanitizePkgName(alloc, pkg_name) catch return LocalStoreError.OutOfMemory;
    if (std.mem.eql(u8, override_val, "local:current") || override_val.len == 0) {
        const cur = joinPath3(alloc, cap_home, "local/current", safe_pkg.asSlice()) catch return LocalStoreError.OutOfMemory;
        if (!exists(cur.asSlice())) return LocalStoreError.LocalPkgNotFound;
        return cur;
    }
    const tag = if (std.mem.startsWith(u8, override_val, "local:")) override_val["local:".len..] else override_val;
    const base = joinPath3(alloc, cap_home, "local/store", safe_pkg.asSlice()) catch return LocalStoreError.OutOfMemory;
    const pinned = joinPath2(alloc, base.asSlice(), tag) catch return LocalStoreError.OutOfMemory;
    if (!exists(pinned.asSlice())) return LocalStoreError.LocalPkgNotFound;
    return pinned;
}

/// Links a locally published package into `project_root` (and all workspace members if any) via
/// `.cap/local-overrides.json` + atomic `cap_modules/<pkg>` symlink — zero `cap.json` mutation!
pub fn linkLocal(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    pkg_spec: []const u8,
    members: &ManagedVec<WorkspaceMember>,
    cap_home: []const u8,
): OwnedBytes!LocalStoreError {
    const parts = splitPkgAndTag(pkg_spec);
    let ov_val = OwnedBytes.init(alloc);
    if (parts.tag.len == 0) {
        ov_val.appendSlice("local:current") catch return LocalStoreError.OutOfMemory;
    } else {
        ov_val.appendSlice("local:") catch return LocalStoreError.OutOfMemory;
        ov_val.appendSlice(parts.tag) catch return LocalStoreError.OutOfMemory;
    }

    const target_dir = resolveLocalTargetDir(alloc, cap_home, parts.name, ov_val.asSlice())?;

    // Upsert into `.cap/local-overrides.json`
    let overrides = loadLocalOverrides(alloc, project_root)?;
    defer deinitKvVec(&overrides);
    let updated = false;
    let i: usize = 0;
    while (i < overrides.items.len) : (i += 1) {
        let e = &overrides.items[i];
        if (std.mem.eql(u8, e.key.asSlice(), parts.name)) {
            e.val.~init();
            e.val = cloneStr(alloc, ov_val.asSlice())?;
            updated = true;
            break;
        }
    }
    if (!updated) {
        const k = cloneStr(alloc, parts.name)?;
        const v = cloneStr(alloc, ov_val.asSlice())?;
        overrides.push(KvEntry{ key: move k, val: move v }) catch return LocalStoreError.OutOfMemory;
    }
    saveLocalOverrides(alloc, project_root, &overrides)?;

    // Materialize symlink into root `cap_modules/<pkg>`
    const root_link = joinPath3(alloc, project_root, "cap_modules", parts.name) catch return LocalStoreError.OutOfMemory;
    atomicSymlinkSwap(alloc, target_dir.asSlice(), root_link.asSlice()) catch return LocalStoreError.IoFailed;

    // Also materialize into any workspace member that has its own `cap_modules/`
    i = 0;
    while (i < members.items.len) : (i += 1) {
        const m = &members.items[i];
        const m_mods = joinPath2(alloc, m.abs_path.asSlice(), "cap_modules") catch continue;
        if (exists(m_mods.asSlice())) {
            const m_link = joinPath2(alloc, m_mods.asSlice(), parts.name) catch continue;
            atomicSymlinkSwap(alloc, target_dir.asSlice(), m_link.asSlice()) catch {};
        }
    }

    return target_dir;
}

/// Removes a local package override (or all when `pkg_name.len == 0`) from `.cap/local-overrides.json`
/// and unlinks its `cap_modules/<pkg>` symlink so the declared `cap.json` cloud version can be restored.
pub fn unlinkLocal(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    pkg_name: []const u8,
    members: &ManagedVec<WorkspaceMember>,
): usize!LocalStoreError {
    let overrides = loadLocalOverrides(alloc, project_root)?;
    defer deinitKvVec(&overrides);
    let kept = ManagedVec<KvEntry>.init(alloc);
    defer deinitKvVec(&kept);
    let removed_count: usize = 0;

    let i: usize = 0;
    while (i < overrides.items.len) : (i += 1) {
        const e = &overrides.items[i];
        const should_remove = pkg_name.len == 0 || std.mem.eql(u8, e.key.asSlice(), pkg_name);
        if (should_remove) {
            const root_link = joinPath3(alloc, project_root, "cap_modules", e.key.asSlice()) catch continue;
            removeFileOrLink(alloc, root_link.asSlice()) catch {};

            let mi: usize = 0;
            while (mi < members.items.len) : (mi += 1) {
                const m = &members.items[mi];
                const m_link = joinPath3(alloc, m.abs_path.asSlice(), "cap_modules", e.key.asSlice()) catch continue;
                removeFileOrLink(alloc, m_link.asSlice()) catch {};
            }
            removed_count += 1;
        } else {
            const k = cloneStr(alloc, e.key.asSlice())?;
            const v = cloneStr(alloc, e.val.asSlice())?;
            kept.push(KvEntry{ key: move k, val: move v }) catch return LocalStoreError.OutOfMemory;
        }
    }

    if (removed_count > 0) {
        saveLocalOverrides(alloc, project_root, &kept)?;
    }
    return removed_count;
}

/// Unified dependency resolution precedence used by `cap install`:
/// 1. `.cap/local-overrides.json` (NEVER clobbered by `cap install`!)
/// 2. `workspace:*` / `workspace:^` / `workspace:~`
/// 3. `catalog:` / `catalog:<name>`
/// 4. `file:<path>`
/// 5. Cloud registry (`capdux.org`)
pub fn resolveEffectiveDependency(
    alloc: std.mem.Allocator,
    project_root: []const u8,
    pkg_name: []const u8,
    declared_spec: []const u8,
    ws_cfg: &WorkspaceConfig,
    members: &ManagedVec<WorkspaceMember>,
    cap_home: []const u8,
): EffectiveResolution!LocalStoreError {
    // 1. Highest priority: `.cap/local-overrides.json`
    let overrides = loadLocalOverrides(alloc, project_root)?;
    defer deinitKvVec(&overrides);
    let i: usize = 0;
    while (i < overrides.items.len) : (i += 1) {
        const e = &overrides.items[i];
        if (std.mem.eql(u8, e.key.asSlice(), pkg_name)) {
            const target_dir = resolveLocalTargetDir(alloc, cap_home, pkg_name, e.val.asSlice())?;
            const src = if (std.mem.eql(u8, e.val.asSlice(), "local:current"))
                ResolveSource.LocalOverrideCurrent
            else
                ResolveSource.LocalOverridePinned;
            return EffectiveResolution{
                source: src,
                resolved_spec: cloneStr(alloc, e.val.asSlice())?,
                target_path: move target_dir,
            };
        }
    }

    // 2. Workspace protocol
    if (std.mem.startsWith(u8, declared_spec, "workspace:")) {
        const ver = resolveWorkspaceVersion(alloc, declared_spec, pkg_name, members) catch {
            return LocalStoreError.LocalPkgNotFound;
        };
        let ws_path = cloneStr(alloc, "")?;
        let mi: usize = 0;
        while (mi < members.items.len) : (mi += 1) {
            const m = &members.items[mi];
            if (std.mem.eql(u8, m.name.asSlice(), pkg_name)) {
                ws_path.~init();
                ws_path = cloneStr(alloc, m.abs_path.asSlice())?;
                break;
            }
        }
        return EffectiveResolution{
            source: ResolveSource.WorkspaceMember,
            resolved_spec: move ver,
            target_path: move ws_path,
        };
    }

    // 3. Catalog protocol
    if (std.mem.startsWith(u8, declared_spec, "catalog:")) {
        const cat_ver = resolveCatalogSpec(alloc, declared_spec, pkg_name, ws_cfg) catch {
            return LocalStoreError.LocalPkgNotFound;
        };
        return EffectiveResolution{
            source: ResolveSource.CatalogCloud,
            resolved_spec: move cat_ver,
            target_path: cloneStr(alloc, "")?,
        };
    }

    // 4. Direct file: protocol
    if (std.mem.startsWith(u8, declared_spec, "file:")) {
        return EffectiveResolution{
            source: ResolveSource.FileLocal,
            resolved_spec: cloneStr(alloc, declared_spec)?,
            target_path: cloneStr(alloc, declared_spec["file:".len..])?,
        };
    }

    // 5. Default cloud registry (`capdux.org`)
    return EffectiveResolution{
        source: ResolveSource.CloudRegistry,
        resolved_spec: cloneStr(alloc, declared_spec)?,
        target_path: cloneStr(alloc, "")?,
    };
}
