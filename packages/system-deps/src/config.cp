// Config builder and probing engine for system-deps
// 1:1 port of Config::new, new_with_env, add_build_internal, probe_full, probe
// including feature/cfg filtering, version overrides, fallback names, env overrides,
// build-internal strategies (always/auto/never), and Cargo metadata emission.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { MetaData, Dependency, VersionOverride, compareVersions, versionSatisfies } from "./metadata.cp";
import { TargetInfo } from "./cfg_eval.cp";
import {
    BuildInternal,
    EnvVariable,
    EnvVariables,
    BuildFlags,
    BuildFlagKind,
    splitPaths,
    splitString,
    featureToEnvVarAlloc,
    depNameToCfgAlloc,
} from "./env.cp";
import { PcFile, PkgConfigRegistry } from "./pkg_probe.cp";
import { Library, InternalLib, Dependencies, Source, LinkType, LibEntry } from "./library.cp";

pub type BuildInternalFn = *const fn (alloc: std.mem.Allocator, lib_name: []const u8, version: []const u8) anyerror!InternalLib;

pub struct BuildInternalHook {
    pub dep_key: []u8;
    pub builder: BuildInternalFn;
}

pub struct ProbeResult {
    pub deps: Dependencies;
    pub skipped_optional: ManagedVec<[]u8>;
    pub skipped_cfg: ManagedVec<[]u8>;
    pub skipped_feature: ManagedVec<[]u8>;

    pub static fn init(): ProbeResult {
        return ProbeResult{
            .deps = Dependencies.init(),
            .skipped_optional = ManagedVec<[]u8>.init(std.heap.page_allocator),
            .skipped_cfg = ManagedVec<[]u8>.init(std.heap.page_allocator),
            .skipped_feature = ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinitSkipped(*_, alloc: std.mem.Allocator) {
        for (s of _.skipped_optional.items) unsafe { alloc.free(s); }
        _.skipped_optional.deinit();
        for (s of _.skipped_cfg.items) unsafe { alloc.free(s); }
        _.skipped_cfg.deinit();
        for (s of _.skipped_feature.items) unsafe { alloc.free(s); }
        _.skipped_feature.deinit();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.deps.deinit(alloc);
        _.deinitSkipped(alloc);
    }
}

pub struct Config {
    pub env: EnvVariables;
    pub pkg_registry: PkgConfigRegistry;
    pub hooks: ManagedVec<BuildInternalHook>;
    pub cargo_toml_override: ([]u8)?;
    pub target_triple: []u8;
    pub emit_cargo_metadata: bool;

    pub static fn new(alloc: std.mem.Allocator): !Config {
        return Config{
            .env = EnvVariables.newEnvironment(),
            .pkg_registry = PkgConfigRegistry.init(),
            .hooks = ManagedVec<BuildInternalHook>.init(alloc),
            .cargo_toml_override = null,
            .target_triple = try unsafe { alloc.dupe(u8, "x86_64-unknown-linux-gnu") },
            .emit_cargo_metadata = true,
        };
    }

    pub static fn newMock(alloc: std.mem.Allocator, target: []const u8): !Config {
        return Config{
            .env = EnvVariables.newMock(),
            .pkg_registry = PkgConfigRegistry.init(),
            .hooks = ManagedVec<BuildInternalHook>.init(alloc),
            .cargo_toml_override = null,
            .target_triple = try unsafe { alloc.dupe(u8, target) },
            .emit_cargo_metadata = true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.env.deinit(alloc);
        _.pkg_registry.deinit(alloc);
        for (h of _.hooks.items) {
            unsafe { alloc.free(h.dep_key); }
        }
        _.hooks.deinit();
        if (s := _.cargo_toml_override) {
            unsafe { alloc.free(s); }
            _.cargo_toml_override = null;
        }
        if (_.target_triple.len > 0) {
            unsafe { alloc.free(_.target_triple); }
            _.target_triple = "";
        }
    }

    pub fn setCargoToml(*_, alloc: std.mem.Allocator, toml_content: []const u8): !void {
        if (old := _.cargo_toml_override) {
            unsafe { alloc.free(old); }
        }
        _.cargo_toml_override = try unsafe { alloc.dupe(u8, toml_content) };
    }

    pub fn setEnv(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        try _.env.set(alloc, key, val);
    }

    pub fn enableFeature(*_, alloc: std.mem.Allocator, feature: []const u8): !void {
        const env_key = try featureToEnvVarAlloc(alloc, feature);
        defer { unsafe { alloc.free(env_key); } }
        try _.env.set(alloc, env_key, "1");
    }

    pub fn registerPc(*_, alloc: std.mem.Allocator, pkg_name: []const u8, pc_content: []const u8): !void {
        try _.pkg_registry.registerPc(alloc, pkg_name, pc_content);
    }

    pub fn addBuildInternal(*_, alloc: std.mem.Allocator, dep_key: []const u8, builder: BuildInternalFn): !void {
        let i: usize = 0;
        while (i < _.hooks.items.len) {
            if (std.mem.eql(u8, _.hooks.items[i].dep_key, dep_key)) {
                _.hooks.items[i].builder = builder;
                return;
            }
            i += 1;
        }
        try _.hooks.push(BuildInternalHook{
            .dep_key = try unsafe { alloc.dupe(u8, dep_key) },
            .builder = builder,
        });
    }

    fn findBuildInternalHook(dep_key: []const u8): BuildInternalFn? {
        for (h of _.hooks.items) {
            if (std.mem.eql(u8, h.dep_key, dep_key)) {
                return h.builder;
            }
        }
        return null;
    }

    fn isFeatureEnabled(alloc: std.mem.Allocator, feature: []const u8): !bool {
        const env_key = try featureToEnvVarAlloc(alloc, feature);
        defer { unsafe { alloc.free(env_key); } }
        return try _.env.contains(alloc, env_key);
    }

    fn resolveEffectiveVersion(alloc: std.mem.Allocator, dep: *const Dependency): !([]u8)? {
        let best_ver: ([]u8)? = if (v := dep.version) try unsafe { alloc.dupe(u8, v) } else null;
        errdefer {
            if (bv := best_ver) unsafe { alloc.free(bv); }
        }

        for (vo of dep.version_overrides.items) {
            const feat_name = vo.feature orelse vo.key;
            if (try _.isFeatureEnabled(alloc, feat_name)) {
                if (cur := best_ver) {
                    if (compareVersions(vo.version, cur) > 0) {
                        unsafe { alloc.free(cur); }
                        best_ver = try unsafe { alloc.dupe(u8, vo.version) };
                    }
                } else {
                    best_ver = try unsafe { alloc.dupe(u8, vo.version) };
                }
            }
        }
        return best_ver;
    }

    fn resolveBuildInternalMode(alloc: std.mem.Allocator, dep: *const Dependency): !BuildInternal {
        // 1. Per-lib env variable SYSTEM_DEPS_<LIB>_BUILD_INTERNAL
        const per_lib_var = EnvVariable.newBuildInternal(dep.key);
        if (val := try _.env.getVarWithTarget(alloc, per_lib_var, _.target_triple)) {
            defer { unsafe { alloc.free(val); } }
            return BuildInternal.fromStr(val) catch return error.BuildInternalInvalid;
        }
        // 2. Global env variable SYSTEM_DEPS_BUILD_INTERNAL
        const global_var = EnvVariable.newBuildInternal("");
        if (val := try _.env.getGlobalVar(alloc, global_var)) {
            defer { unsafe { alloc.free(val); } }
            return BuildInternal.fromStr(val) catch return error.BuildInternalInvalid;
        }
        // 3. Cargo.toml metadata setting
        if (bi := dep.build_internal) {
            return bi;
        }
        return BuildInternal.Never;
    }

    fn probeViaEnv(alloc: std.mem.Allocator, dep: *const Dependency, flags: *BuildFlags): !Library {
        let lib = try Library.new(alloc, dep.libName(), "", Source.EnvVariables);
        errdefer lib.deinit(alloc);

        let link_static = false;
        if (link_val := try _.env.getVarWithTarget(alloc, EnvVariable.newLink(dep.key), _.target_triple)) {
            defer { unsafe { alloc.free(link_val); } }
            if (std.mem.eql(u8, link_val, "static")) {
                link_static = true;
            }
        } else if (glink_val := try _.env.getGlobalVar(alloc, EnvVariable.newLink(""))) {
            defer { unsafe { alloc.free(glink_val); } }
            if (std.mem.eql(u8, glink_val, "static")) {
                link_static = true;
            }
        }
        lib.statik = link_static;

        // Native search paths
        if (sp := try _.env.getVarWithTarget(alloc, EnvVariable.newSearchNative(dep.key), _.target_triple)) {
            defer { unsafe { alloc.free(sp); } }
            let paths = try splitPaths(alloc, sp);
            defer paths.deinit();
            for (p of paths.items) {
                try lib.link_paths.push(p);
                try flags.add(alloc, BuildFlagKind.SearchNative, p);
            }
        }

        // Framework search paths
        if (sf := try _.env.getVarWithTarget(alloc, EnvVariable.newSearchFramework(dep.key), _.target_triple)) {
            defer { unsafe { alloc.free(sf); } }
            let paths = try splitPaths(alloc, sf);
            defer paths.deinit();
            for (p of paths.items) {
                try lib.framework_paths.push(p);
                try flags.add(alloc, BuildFlagKind.SearchFramework, p);
            }
        }

        // Include paths
        if (inc := try _.env.getVarWithTarget(alloc, EnvVariable.newInclude(dep.key), _.target_triple)) {
            defer { unsafe { alloc.free(inc); } }
            let paths = try splitPaths(alloc, inc);
            defer paths.deinit();
            for (p of paths.items) {
                try lib.include_paths.push(p);
                try flags.add(alloc, BuildFlagKind.Include, p);
            }
        }

        // Libraries
        const lt = if (link_static) LinkType.Static else LinkType.Dynamic;
        if (libs_val := try _.env.getVarWithTarget(alloc, EnvVariable.newLib(dep.key), _.target_triple)) {
            defer { unsafe { alloc.free(libs_val); } }
            let names = try splitString(alloc, libs_val);
            defer {
                for (n of names.items) unsafe { alloc.free(n); }
                names.deinit();
            }
            for (n of names.items) {
                try lib.libs.push(try LibEntry.create(alloc, n, lt));
                const fk = if (link_static) BuildFlagKind.LibStatic else BuildFlagKind.Lib;
                try flags.add(alloc, fk, n);
            }
        }

        // Frameworks
        if (fw_val := try _.env.getVarWithTarget(alloc, EnvVariable.newLibFramework(dep.key), _.target_triple)) {
            defer { unsafe { alloc.free(fw_val); } }
            let names = try splitString(alloc, fw_val);
            defer names.deinit();
            for (n of names.items) {
                try lib.frameworks.push(n);
                try flags.add(alloc, BuildFlagKind.LibFramework, n);
            }
        }

        // Custom cfg flags
        if (cfg_val := try _.env.getVarWithTarget(alloc, EnvVariable.newCfg(dep.key), _.target_triple)) {
            defer { unsafe { alloc.free(cfg_val); } }
            let cfgs = try splitString(alloc, cfg_val);
            defer {
                for (c of cfgs.items) unsafe { alloc.free(c); }
                cfgs.deinit();
            }
            for (c of cfgs.items) {
                try flags.add(alloc, BuildFlagKind.Cfg, c);
            }
        }

        if (lib.libs.items.len == 0 && lib.frameworks.items.len == 0) {
            return error.MissingLib;
        }
        return lib;
    }

    fn probeViaPkgConfig(
        alloc: std.mem.Allocator,
        dep: *const Dependency,
        version_req: ([]const u8)?,
        static_link: bool,
    ): !Library {
        // Try primary name first, then fallback names
        let primary_ok = true;
        let primary_err: anyerror = error.PkgConfigNotFound;
        let primary_pc = _.pkg_registry.probe(alloc, dep.libName(), version_req, static_link) catch (e) {
            primary_ok = false;
            primary_err = e;
            return try _.probeFallbacks(alloc, dep, version_req, static_link, primary_err);
        };
        * = primary_ok;
        defer primary_pc.deinit(alloc);
        return try Library.fromPcFile(alloc, &primary_pc);
    }

    fn probeFallbacks(
        alloc: std.mem.Allocator,
        dep: *const Dependency,
        version_req: ([]const u8)?,
        static_link: bool,
        first_err: anyerror,
    ): !Library {
        if (dep.fallback_names.items.len == 0) {
            return first_err;
        }
        for (fb_name of dep.fallback_names.items) {
            let pc = _.pkg_registry.probe(alloc, fb_name, version_req, static_link) catch continue;
            defer pc.deinit(alloc);
            return try Library.fromPcFile(alloc, &pc);
        }
        return error.PkgConfigNotFound;
    }

    fn probeViaBuildInternal(
        alloc: std.mem.Allocator,
        dep: *const Dependency,
        version_req: ([]const u8)?,
    ): !Library {
        const hook = _.findBuildInternalHook(dep.key) orelse return error.BuildInternalNoClosure;
        const req_str = version_req orelse "0.0.0";
        let il = try hook(alloc, dep.libName(), req_str);
        defer il.deinit(alloc);

        if (req := version_req) {
            if (!versionSatisfies(il.version, req)) {
                return error.BuildInternalWrongVersion;
            }
        }
        return try Library.fromInternalLib(alloc, &il);
    }

    fn emitLibFlags(alloc: std.mem.Allocator, dep_key: []const u8, lib: *const Library, flags: *BuildFlags): !void {
        for (p of lib.include_paths.items) {
            try flags.add(alloc, BuildFlagKind.Include, p);
        }
        for (p of lib.link_paths.items) {
            try flags.add(alloc, BuildFlagKind.SearchNative, p);
        }
        for (p of lib.framework_paths.items) {
            try flags.add(alloc, BuildFlagKind.SearchFramework, p);
        }
        for (l of lib.libs.items) {
            const fk = if (l.link_type == LinkType.Static) BuildFlagKind.LibStatic else BuildFlagKind.Lib;
            try flags.add(alloc, fk, l.name);
        }
        for (f of lib.frameworks.items) {
            try flags.add(alloc, BuildFlagKind.LibFramework, f);
        }
        for (a of lib.link_args.items) {
            try flags.add(alloc, BuildFlagKind.RustcLinkArg, a);
        }

        const cfg_flag = try depNameToCfgAlloc(alloc, dep_key);
        defer { unsafe { alloc.free(cfg_flag); } }
        try flags.add(alloc, BuildFlagKind.Cfg, cfg_flag);
    }

    fn emitRerunEnvVars(alloc: std.mem.Allocator, dep_key: []const u8, flags: *BuildFlags): !void {
        const vars: [9]EnvVariable = [
            EnvVariable.newSearchNative(dep_key),
            EnvVariable.newSearchFramework(dep_key),
            EnvVariable.newLib(dep_key),
            EnvVariable.newLibFramework(dep_key),
            EnvVariable.newNoPkgConfig(dep_key),
            EnvVariable.newBuildInternal(dep_key),
            EnvVariable.newInclude(dep_key),
            EnvVariable.newLink(dep_key),
            EnvVariable.newCfg(dep_key),
        ];
        for (v of vars) {
            const name = try v.formatNameAlloc(alloc);
            defer { unsafe { alloc.free(name); } }
            try flags.add(alloc, BuildFlagKind.RerunIfEnvChanged, name);
        }
    }

    pub fn probeFull(alloc: std.mem.Allocator): !ProbeResult {
        const toml_src = _.cargo_toml_override orelse return error.MissingCargoToml;
        let md = try MetaData.fromStr(alloc, toml_src);
        defer md.deinit(alloc);

        const target_info = TargetInfo.fromTriple(_.target_triple);
        let res = ProbeResult.init();
        errdefer res.deinit(alloc);

        let flags = BuildFlags.init();
        defer flags.deinit(alloc);

        for (dep of md.deps.items) {
            // Emit rustc-check-cfg for every declared dependency
            const cfg_name = try depNameToCfgAlloc(alloc, dep.key);
            defer { unsafe { alloc.free(cfg_name); } }
            const check_cfg_val = try std.fmt.allocPrint(alloc, "cfg({s})", .{cfg_name});
            defer { unsafe { alloc.free(check_cfg_val); } }
            try flags.add(alloc, BuildFlagKind.CheckCfg, check_cfg_val);

            // Evaluate cfg() condition
            if (cfg_expr := dep.cfg) {
                const matched = cfg_expr.eval(target_info) catch return error.UnsupportedCfg;
                if (!matched) {
                    if (res.skipped_cfg.buf.len == 0) {
                        res.skipped_cfg.alloc = alloc;
                    }
                    try res.skipped_cfg.push(try unsafe { alloc.dupe(u8, dep.key) });
                    continue;
                }
            }

            // Evaluate Cargo feature gate
            if (feat := dep.feature) {
                if (!(try _.isFeatureEnabled(alloc, feat))) {
                    if (res.skipped_feature.buf.len == 0) {
                        res.skipped_feature.alloc = alloc;
                    }
                    try res.skipped_feature.push(try unsafe { alloc.dupe(u8, dep.key) });
                    continue;
                }
            }

            try _.emitRerunEnvVars(alloc, dep.key, &flags);

            // Check NO_PKG_CONFIG manual override
            const no_pc_var = EnvVariable.newNoPkgConfig(dep.key);
            const no_pc_lib = (try _.env.getVarWithTarget(alloc, no_pc_var, _.target_triple)) != null;
            const no_pc_global = (try _.env.getGlobalVar(alloc, EnvVariable.newNoPkgConfig(""))) != null;
            if (no_pc_lib || no_pc_global) {
                let lib = try _.probeViaEnv(alloc, &dep, &flags);
                try _.emitLibFlags(alloc, dep.key, &lib, &flags);
                try res.deps.insert(alloc, dep.key, lib);
                continue;
            }

            const eff_ver = try _.resolveEffectiveVersion(alloc, &dep);
            defer {
                if (ev := eff_ver) unsafe { alloc.free(ev); }
            }
            let ver_slice: ([]const u8)? = null;
            if (ev := eff_ver) {
                ver_slice = ev;
            }

            // Determine static link preference
            let static_link = false;
            if (lv := try _.env.getVarWithTarget(alloc, EnvVariable.newLink(dep.key), _.target_triple)) {
                defer { unsafe { alloc.free(lv); } }
                if (std.mem.eql(u8, lv, "static")) static_link = true;
            } else if (glv := try _.env.getGlobalVar(alloc, EnvVariable.newLink(""))) {
                defer { unsafe { alloc.free(glv); } }
                if (std.mem.eql(u8, glv, "static")) static_link = true;
            }

            const bi_mode = try _.resolveBuildInternalMode(alloc, &dep);

            if (bi_mode == BuildInternal.Always) {
                let lib = try _.probeViaBuildInternal(alloc, &dep, ver_slice);
                try _.emitLibFlags(alloc, dep.key, &lib, &flags);
                try res.deps.insert(alloc, dep.key, lib);
                continue;
            }

            let lib = _.probeViaPkgConfig(alloc, &dep, ver_slice, static_link) catch (pc_err) {
                if (bi_mode == BuildInternal.Auto) {
                    let bi_lib = try _.probeViaBuildInternal(alloc, &dep, ver_slice);
                    try _.emitLibFlags(alloc, dep.key, &bi_lib, &flags);
                    try res.deps.insert(alloc, dep.key, bi_lib);
                    continue;
                }
                if (dep.optional) {
                    if (res.skipped_optional.buf.len == 0) {
                        res.skipped_optional.alloc = alloc;
                    }
                    try res.skipped_optional.push(try unsafe { alloc.dupe(u8, dep.key) });
                    continue;
                }
                return pc_err;
            };
            try _.emitLibFlags(alloc, dep.key, &lib, &flags);
            try res.deps.insert(alloc, dep.key, lib);
        }

        if (_.emit_cargo_metadata) {
            res.deps.cargo_metadata = try flags.renderAlloc(alloc);
        }
        return res;
    }

    pub fn probe(alloc: std.mem.Allocator): !Dependencies {
        let full = try _.probeFull(alloc);
        full.deinitSkipped(alloc);
        return full.deps;
    }
}
