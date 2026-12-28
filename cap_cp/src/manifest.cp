// cap_cp/src/manifest.cp
// Strict-RAII CP manifest parser for `cap.json` with full Monorepo support:
// - `workspaces`: array `["packages/*"]` OR object `{ packages: [...], catalog: {...}, catalogs: {...} }`
// - Negative exclusions (`!packages/ignored`)
// - `dep` / `dependencies`, `dev_dep` / `devDependencies`, `scripts`, `registry`

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";

pub err ManifestError {
    OutOfMemory,
    InvalidJson,
    MissingField,
}

pub struct KvEntry {
    pub key: OwnedBytes,
    pub val: OwnedBytes,

    ~init() {
        _.key.~init();
        _.val.~init();
    }
}

pub fn deinitKvVec(vec: *ManagedVec<KvEntry>) {
    let i: usize = 0;
    while (i < vec.items.len) : (i += 1) {
        vec.items[i].~init();
    }
    vec.~init();
}

pub fn deinitBytesVec(vec: *ManagedVec<OwnedBytes>) {
    let i: usize = 0;
    while (i < vec.items.len) : (i += 1) {
        vec.items[i].~init();
    }
    vec.~init();
}

pub struct NamedCatalog {
    pub name: OwnedBytes,
    pub entries: ManagedVec<KvEntry>,

    ~init() {
        _.name.~init();
        deinitKvVec(&_.entries);
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = &_.entries.items[i];
            if (std.mem.eql(u8, e.key.asSlice(), key)) {
                return e.val.asSlice();
            }
        }
        return null;
    }
}

pub struct WorkspaceConfig {
    pub patterns: ManagedVec<OwnedBytes>,
    pub default_catalog: ManagedVec<KvEntry>,
    pub named_catalogs: ManagedVec<NamedCatalog>,

    pub static fn init(alloc: std.mem.Allocator): WorkspaceConfig {
        return WorkspaceConfig{
            patterns: ManagedVec<OwnedBytes>.init(alloc),
            default_catalog: ManagedVec<KvEntry>.init(alloc),
            named_catalogs: ManagedVec<NamedCatalog>.init(alloc),
        };
    }

    ~init() {
        deinitBytesVec(&_.patterns);
        deinitKvVec(&_.default_catalog);
        let i: usize = 0;
        while (i < _.named_catalogs.items.len) : (i += 1) {
            _.named_catalogs.items[i].~init();
        }
        _.named_catalogs.~init();
    }

    pub fn isEmpty(): bool {
        return _.patterns.items.len == 0;
    }

    pub fn lookupCatalog(catalog_name: []const u8, pkg_name: []const u8): ([]const u8)? {
        if (catalog_name.len == 0) {
            let i: usize = 0;
            while (i < _.default_catalog.items.len) : (i += 1) {
                const e = &_.default_catalog.items[i];
                if (std.mem.eql(u8, e.key.asSlice(), pkg_name)) {
                    return e.val.asSlice();
                }
            }
            return null;
        }
        let c: usize = 0;
        while (c < _.named_catalogs.items.len) : (c += 1) {
            const nc = &_.named_catalogs.items[c];
            if (std.mem.eql(u8, nc.name.asSlice(), catalog_name)) {
                return nc.get(pkg_name);
            }
        }
        return null;
    }
}

pub struct BuildProfileConfig {
    pub name: OwnedBytes,
    pub exclude_libs: ManagedVec<OwnedBytes>,
    pub link_libs: ManagedVec<OwnedBytes>,
    pub ldflags: OwnedBytes,
    pub entry: OwnedBytes,
    pub out_bin: OwnedBytes,
    pub workers: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): BuildProfileConfig {
        return BuildProfileConfig{
            name: OwnedBytes.init(alloc),
            exclude_libs: ManagedVec<OwnedBytes>.init(alloc),
            link_libs: ManagedVec<OwnedBytes>.init(alloc),
            ldflags: OwnedBytes.init(alloc),
            entry: OwnedBytes.init(alloc),
            out_bin: OwnedBytes.init(alloc),
            workers: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.name.~init();
        deinitBytesVec(&_.exclude_libs);
        deinitBytesVec(&_.link_libs);
        _.ldflags.~init();
        _.entry.~init();
        _.out_bin.~init();
        _.workers.~init();
    }

    pub fn isLibExcluded(lib_name: []const u8): bool {
        const clean_target = if (std.mem.startsWith(u8, lib_name, "-l")) lib_name[2..] else lib_name;
        let i: usize = 0;
        while (i < _.exclude_libs.items.len) : (i += 1) {
            const ex = _.exclude_libs.items[i].asSlice();
            const clean_ex = if (std.mem.startsWith(u8, ex, "-l")) ex[2..] else ex;
            if (std.mem.eql(u8, clean_ex, clean_target)) return true;
        }
        return false;
    }
}

pub struct CapManifest {
    pub name: OwnedBytes,
    pub version: OwnedBytes,
    pub main_entry: OwnedBytes,
    pub build_entry: OwnedBytes,
    pub build_out_dir: OwnedBytes,
    pub runtime_workers: OwnedBytes,
    pub link_libs: ManagedVec<OwnedBytes>,
    pub registry: OwnedBytes,
    pub deps: ManagedVec<KvEntry>,
    pub dev_deps: ManagedVec<KvEntry>,
    pub scripts: ManagedVec<KvEntry>,
    pub workspaces: WorkspaceConfig,
    pub profiles: ManagedVec<BuildProfileConfig>,
    pub has_caps: bool,
    pub caps_csv: OwnedBytes,
    pub has_allow_ffi: bool,
    pub allow_ffi: bool,
    pub has_allow_unsafe: bool,
    pub allow_unsafe: bool,

    pub static fn init(alloc: std.mem.Allocator): CapManifest {
        return CapManifest{
            name: OwnedBytes.init(alloc),
            version: OwnedBytes.init(alloc),
            main_entry: OwnedBytes.init(alloc),
            build_entry: OwnedBytes.init(alloc),
            build_out_dir: OwnedBytes.init(alloc),
            runtime_workers: OwnedBytes.init(alloc),
            link_libs: ManagedVec<OwnedBytes>.init(alloc),
            registry: OwnedBytes.init(alloc),
            deps: ManagedVec<KvEntry>.init(alloc),
            dev_deps: ManagedVec<KvEntry>.init(alloc),
            scripts: ManagedVec<KvEntry>.init(alloc),
            workspaces: WorkspaceConfig.init(alloc),
            profiles: ManagedVec<BuildProfileConfig>.init(alloc),
            has_caps: false,
            caps_csv: OwnedBytes.init(alloc),
            has_allow_ffi: false,
            allow_ffi: true,
            has_allow_unsafe: false,
            allow_unsafe: true,
        };
    }

    ~init() {
        _.name.~init();
        _.version.~init();
        _.main_entry.~init();
        _.build_entry.~init();
        _.build_out_dir.~init();
        _.runtime_workers.~init();
        deinitBytesVec(&_.link_libs);
        _.registry.~init();
        deinitKvVec(&_.deps);
        deinitKvVec(&_.dev_deps);
        deinitKvVec(&_.scripts);
        _.workspaces.~init();
        let i: usize = 0;
        while (i < _.profiles.items.len) : (i += 1) {
            _.profiles.items[i].~init();
        }
        _.profiles.~init();
        _.caps_csv.~init();
    }

    pub fn getDep(pkg_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.deps.items.len) : (i += 1) {
            const e = &_.deps.items[i];
            if (std.mem.eql(u8, e.key.asSlice(), pkg_name)) return e.val.asSlice();
        }
        return null;
    }

    pub fn getScript(script_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.scripts.items.len) : (i += 1) {
            const e = &_.scripts.items[i];
            if (std.mem.eql(u8, e.key.asSlice(), script_name)) return e.val.asSlice();
        }
        return null;
    }

    pub fn findProfile(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.profiles.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.profiles.items[i].name.asSlice(), name)) return i;
        }
        return null;
    }
}

fn cloneBytes(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!ManifestError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return ManifestError.OutOfMemory;
    return out;
}

fn appendStringArray(alloc: std.mem.Allocator, dst: *ManagedVec<OwnedBytes>, arr: std.json.Array): void!ManifestError {
    for (item of arr.items) {
        if (item == .string) {
            const s = cloneBytes(alloc, item.string)?;
            dst.push(move s) catch return ManifestError.OutOfMemory;
        }
    }
}

fn appendKvMap(alloc: std.mem.Allocator, dst: *ManagedVec<KvEntry>, obj: std.json.ObjectMap): void!ManifestError {
    let it = obj.iterator();
    while (entry := it.next()) {
        if (entry.value_ptr.* == .string) {
            const k = cloneBytes(alloc, entry.key_ptr.*)?;
            const v = cloneBytes(alloc, entry.value_ptr.*.string)?;
            dst.push(KvEntry{ key: move k, val: move v }) catch return ManifestError.OutOfMemory;
        }
    }
}

fn appendWorkersValue(dst: *OwnedBytes, v: std.json.Value): bool!ManifestError {
    if (v == .integer) {
        dst.appendFmt("{d}", .{v.integer}) catch return ManifestError.OutOfMemory;
        return true;
    } else if (v == .string) {
        const trimmed = std.mem.trim(u8, v.string, " \t\r\n");
        if (trimmed.len > 0) {
            dst.appendSlice(trimmed) catch return ManifestError.OutOfMemory;
            return true;
        }
    } else if (v == .number_string) {
        const trimmed = std.mem.trim(u8, v.number_string, " \t\r\n");
        if (trimmed.len > 0) {
            dst.appendSlice(trimmed) catch return ManifestError.OutOfMemory;
            return true;
        }
    }
    return false;
}

/// Parses a `cap.json` payload into a Strict-RAII `CapManifest`.
pub fn parseManifest(alloc: std.mem.Allocator, raw_json: []const u8): CapManifest!ManifestError {
    const parsed = std.json.parseFromSlice(std.json.Value, alloc, raw_json, .{}) catch {
        return ManifestError.InvalidJson;
    };
    defer parsed.deinit();

    if (parsed.value != .object) return ManifestError.InvalidJson;
    const root = parsed.value.object;

    let mf = CapManifest.init(alloc);

    if (v := root.get("name")) {
        if (v == .string) {
            mf.name.appendSlice(v.string) catch return ManifestError.OutOfMemory;
        }
    }
    if (v := (root.get("ver") ?? root.get("version"))) {
        if (v == .string) {
            mf.version.appendSlice(v.string) catch return ManifestError.OutOfMemory;
        }
    } else {
        mf.version.appendSlice("0.1.0") catch return ManifestError.OutOfMemory;
    }
    if (v := root.get("registry")) {
        if (v == .string) {
            mf.registry.appendSlice(v.string) catch return ManifestError.OutOfMemory;
        }
    }
    if (v := root.get("main")) {
        if (v == .string) {
            mf.main_entry.appendSlice(v.string) catch return ManifestError.OutOfMemory;
        }
    }
    let has_runtime_workers = false;
    if (rt_val := root.get("runtime")) {
        if (rt_val == .object) {
            if (w_val := rt_val.object.get("workers")) {
                has_runtime_workers = appendWorkersValue(&mf.runtime_workers, w_val)?;
            }
        }
    }
    if (!has_runtime_workers) {
        if (w_val := root.get("workers")) {
            * = appendWorkersValue(&mf.runtime_workers, w_val)?;
        }
    }
    if (b_val := root.get("build")) {
        if (b_val == .object) {
            const b_obj = b_val.object;
            if (e := b_obj.get("entry")) {
                if (e == .string) mf.build_entry.appendSlice(e.string) catch return ManifestError.OutOfMemory;
            }
            if (o := b_obj.get("out_dir")) {
                if (o == .string) mf.build_out_dir.appendSlice(o.string) catch return ManifestError.OutOfMemory;
            }
            if (ll := b_obj.get("link_libs")) {
                if (ll == .array) {
                    for (item of ll.array.items) {
                        if (item == .string) {
                            const lib_nm = cloneBytes(alloc, item.string)?;
                            mf.link_libs.push(move lib_nm) catch return ManifestError.OutOfMemory;
                        }
                    }
                }
            }
        }
    }

    if (v := root.get("dep")) {
        if (v == .object) appendKvMap(alloc, &mf.deps, v.object)?;
    }
    if (v := root.get("dependencies")) {
        if (v == .object) appendKvMap(alloc, &mf.deps, v.object)?;
    }
    if (v := root.get("dev_dep")) {
        if (v == .object) appendKvMap(alloc, &mf.dev_deps, v.object)?;
    }
    if (v := root.get("devDependencies")) {
        if (v == .object) appendKvMap(alloc, &mf.dev_deps, v.object)?;
    }
    if (v := root.get("scripts")) {
        if (v == .object) appendKvMap(alloc, &mf.scripts, v.object)?;
    }

    // Workspaces: supports both array `["packages/*"]` and Bun/pnpm object `{ packages, catalog, catalogs }`
    if (ws_val := (root.get("workspaces") ?? root.get("ws"))) {
        if (ws_val == .array) {
            for (item of ws_val.array.items) {
                if (item == .string) {
                    const pat = cloneBytes(alloc, item.string)?;
                    mf.workspaces.patterns.push(move pat) catch return ManifestError.OutOfMemory;
                }
            }
        } else if (ws_val == .object) {
            const ws_obj = ws_val.object;
            if (pkgs_val := ws_obj.get("packages")) {
                if (pkgs_val == .array) {
                    for (item of pkgs_val.array.items) {
                        if (item == .string) {
                            const pat = cloneBytes(alloc, item.string)?;
                            mf.workspaces.patterns.push(move pat) catch return ManifestError.OutOfMemory;
                        }
                    }
                }
            }
            if (cat_val := ws_obj.get("catalog")) {
                if (cat_val == .object) {
                    appendKvMap(alloc, &mf.workspaces.default_catalog, cat_val.object)?;
                }
            }
            if (cats_val := ws_obj.get("catalogs")) {
                if (cats_val == .object) {
                    let it = cats_val.object.iterator();
                    while (ce := it.next()) {
                        if (ce.value_ptr.* == .object) {
                            let nc = NamedCatalog{
                                name: cloneBytes(alloc, ce.key_ptr.*)?,
                                entries: ManagedVec<KvEntry>.init(alloc),
                            };
                            appendKvMap(alloc, &nc.entries, ce.value_ptr.*.object)?;
                            mf.workspaces.named_catalogs.push(move nc) catch return ManifestError.OutOfMemory;
                        }
                    }
                }
            }
        }
    }

    // Also accept top-level `catalog` / `catalogs` (pnpm/Bun compatibility)
    if (cat_val := root.get("catalog")) {
        if (cat_val == .object) {
            appendKvMap(alloc, &mf.workspaces.default_catalog, cat_val.object)?;
        }
    }
    if (cats_val := root.get("catalogs")) {
        if (cats_val == .object) {
            let it = cats_val.object.iterator();
            while (ce := it.next()) {
                if (ce.value_ptr.* == .object) {
                    let nc = NamedCatalog{
                        name: cloneBytes(alloc, ce.key_ptr.*)?,
                        entries: ManagedVec<KvEntry>.init(alloc),
                    };
                    appendKvMap(alloc, &nc.entries, ce.value_ptr.*.object)?;
                    mf.workspaces.named_catalogs.push(move nc) catch return ManifestError.OutOfMemory;
                }
            }
        }
    }

    // Build profiles: `"profiles": { "<name>": { "exclude_libs": [...], "link_libs": [...], "ldflags": "...", "entry": "...", "out_bin": "...", "workers": "..." } }`
    if (profs_val := root.get("profiles")) {
        if (profs_val == .object) {
            let it = profs_val.object.iterator();
            while (pe := it.next()) {
                if (pe.value_ptr.* == .object) {
                    const p_obj = pe.value_ptr.*.object;
                    let prof = BuildProfileConfig.init(alloc);
                    prof.name.appendSlice(pe.key_ptr.*) catch return ManifestError.OutOfMemory;
                    if (ex := p_obj.get("exclude_libs")) {
                        if (ex == .array) {
                            appendStringArray(alloc, &prof.exclude_libs, ex.array)?;
                        }
                    }
                    if (ll := p_obj.get("link_libs")) {
                        if (ll == .array) {
                            appendStringArray(alloc, &prof.link_libs, ll.array)?;
                        }
                    }
                    if (ld := p_obj.get("ldflags")) {
                        if (ld == .string) {
                            prof.ldflags.appendSlice(ld.string) catch return ManifestError.OutOfMemory;
                        } else if (ld == .array) {
                            for (item of ld.array.items) {
                                if (item == .string && item.string.len > 0) {
                                    if (prof.ldflags.asSlice().len > 0) {
                                        prof.ldflags.appendByte(' ') catch return ManifestError.OutOfMemory;
                                    }
                                    prof.ldflags.appendSlice(item.string) catch return ManifestError.OutOfMemory;
                                }
                            }
                        }
                    }
                    if (en := p_obj.get("entry")) {
                        if (en == .string) {
                            prof.entry.appendSlice(en.string) catch return ManifestError.OutOfMemory;
                        }
                    }
                    if (ob := p_obj.get("out_bin")) {
                        if (ob == .string) {
                            prof.out_bin.appendSlice(ob.string) catch return ManifestError.OutOfMemory;
                        }
                    }
                    if (wv := p_obj.get("workers")) {
                        * = appendWorkersValue(&prof.workers, wv)?;
                    }
                    mf.profiles.push(move prof) catch return ManifestError.OutOfMemory;
                }
            }
        }
    }

    // Capability boundaries: `"caps": ["Fs", "Net", ...]`, `"allow_ffi": false`, `"allow_unsafe": false`
    if (caps_val := root.get("caps")) {
        if (caps_val == .array) {
            mf.has_caps = true;
            for (item of caps_val.array.items) {
                if (item == .string) {
                    const trimmed = std.mem.trim(u8, item.string, " \t\r\n");
                    if (trimmed.len > 0) {
                        if (mf.caps_csv.asSlice().len > 0) {
                            mf.caps_csv.appendByte(',') catch return ManifestError.OutOfMemory;
                        }
                        mf.caps_csv.appendSlice(trimmed) catch return ManifestError.OutOfMemory;
                    }
                }
            }
        } else if (caps_val == .string) {
            mf.has_caps = true;
            const trimmed = std.mem.trim(u8, caps_val.string, " \t\r\n");
            if (trimmed.len > 0) {
                mf.caps_csv.appendSlice(trimmed) catch return ManifestError.OutOfMemory;
            }
        }
    }
    if (ffi_val := root.get("allow_ffi")) {
        switch (ffi_val) {
            .bool b => {
                mf.has_allow_ffi = true;
                mf.allow_ffi = b;
            },
            else => {},
        }
    }
    if (unsafe_val := root.get("allow_unsafe")) {
        switch (unsafe_val) {
            .bool b => {
                mf.has_allow_unsafe = true;
                mf.allow_unsafe = b;
            },
            else => {},
        }
    }

    return mf;
}
