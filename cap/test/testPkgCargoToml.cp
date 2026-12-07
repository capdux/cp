// Tests for cargo-toml (crates.io/cargo_toml@1.0.1)
const std = @import("std");
import {
    CargoTomlError,
    ErrorKind,
    CargoError,
    Inheritable,
    Edition,
    Resolver,
    Publish,
    OptionalFile,
    DebugSetting,
    StripSetting,
    LtoSetting,
    PanicStrategy,
    MaintenanceStatus,
    LintLevel,
    Manifest,
    Package,
    Workspace,
    Dependency,
    DependencyDetail,
    Product,
    Profiles,
    Profile,
    FeatureSet,
    FeatureResolver,
    AbstractFilesystem,
    FsFilesystem,
    MemoryFilesystem,
    DepKind,
    parseManifest,
    fromSlice,
    fromStr,
    inheritWorkspace,
    completeFromAbstractFilesystem,
} from "cargo-toml";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Full Cargo.toml parsing: package, deps, target, profiles, badges, lints, features
    const full_toml =
        \\[package]
        \\name = "my-cool-crate"
        \\version = "1.2.3"
        \\edition = "2021"
        \\rust-version = "1.75"
        \\authors = ["Alice <alice@example.com>", "Bob"]
        \\description = "A test crate"
        \\license = "Apache-2.0 OR MIT"
        \\keywords = ["cargo", "toml"]
        \\categories = ["development-tools"]
        \\publish = ["my-registry"]
        \\resolver = "2"
        \\
        \\[package.metadata]
        \\custom_flag = true
        \\
        \\[dependencies]
        \\serde = "1.0"
        \\tokio = { version = "1.36", features = ["full", "macros"], default-features = false, optional = true }
        \\renamed = { package = "actual-pkg", version = "0.5", git = "https://example.com/repo.git", rev = "abc123" }
        \\local_dep = { path = "../local" }
        \\
        \\[dev-dependencies]
        \\pretty_assertions = "1.4"
        \\
        \\[build-dependencies]
        \\cc = "1.0"
        \\
        \\[target.'cfg(unix)'.dependencies]
        \\libc = "0.2"
        \\
        \\[patch.crates-io]
        \\serde = { path = "../patched-serde" }
        \\
        \\[profile.release]
        \\opt-level = 3
        \\lto = "thin"
        \\strip = "symbols"
        \\debug = "limited"
        \\panic = "abort"
        \\codegen-units = 1
        \\
        \\[profile.dist]
        \\inherits = "release"
        \\lto = "fat"
        \\
        \\[badges]
        \\maintenance = { status = "actively-developed" }
        \\gitlab = { repository = "lib.rs/cargo_toml" }
        \\
        \\[lints.rust]
        \\unsafe_code = "forbid"
        \\
        \\[lints.clippy]
        \\all = { level = "warn", priority = -1 }
        \\
        \\[features]
        \\default = ["async"]
        \\async = ["dep:tokio", "tokio/rt"]
        \\rfc_feat = { enables = ["async"], public = true, doc = "RFC 3416 feature" }
    ;

    let m1 = try fromStr(alloc, full_toml);
    defer m1.deinit(alloc);

    const pkg1 = m1.package.?;
    if (!std.mem.eql(u8, pkg1.getName(), "my-cool-crate")) return error.PkgNameMismatch;
    const pkg1_ver = try pkg1.getVersion();
    if (!std.mem.eql(u8, pkg1_ver, "1.2.3")) return error.PkgVersionMismatch;
    const pkg1_ed = try pkg1.getEdition();
    if (pkg1_ed != .E2021) return error.PkgEditionMismatch;
    if (Edition.E2021.minRustVersionMinor() != 56) return error.EditionMsrvMismatch;
    if (Edition.E2024.defaultResolver() != .V3) return error.EditionResolverMismatch;
    const pkg1_msrv = try pkg1.getRustVersion();
    if (!std.mem.eql(u8, pkg1_msrv.?, "1.75")) return error.RustVersionMismatch;
    const pkg1_authors = try pkg1.getAuthors();
    if (pkg1_authors.len != 2) return error.AuthorsCountMismatch;
    const pkg1_lic = try pkg1.getLicense();
    if (!std.mem.eql(u8, pkg1_lic.?, "Apache-2.0 OR MIT")) return error.LicenseMismatch;
    const pub1 = try pkg1.getPublish();
    if (pub1.kind != .Registry || pub1.registries.len() != 1) return error.PublishRegistryMismatch;
    if (!pub1.eqlBool(true)) return error.PublishEqlBoolFailed;
    if (pkg1.resolver.? != .V2) return error.PkgResolverMismatch;
    if (!pkg1.metadata.?.get("custom_flag").?.asBool().?) return error.PkgMetadataFailed;

    // Dependencies checks
    const serde_dep = m1.dependencies.get("serde").?;
    const serde_req = try serde_dep.tryReq();
    if (!std.mem.eql(u8, serde_req, "1.0")) return error.SimpleDepReqFailed;
    const serde_cio = try serde_dep.isCratesIo();
    if (!serde_cio) return error.SimpleDepCratesIoFailed;

    const tokio_dep = m1.dependencies.get("tokio").?;
    if (!tokio_dep.optional()) return error.TokioOptionalFailed;
    if (tokio_dep.detail().?.default_features) return error.TokioDefaultFeaturesFailed;
    if (tokio_dep.reqFeatures().len != 2) return error.TokioFeaturesLenFailed;

    const renamed_dep = m1.dependencies.get("renamed").?;
    if (!std.mem.eql(u8, renamed_dep.package().?, "actual-pkg")) return error.RenamedPackageFailed;
    if (!std.mem.eql(u8, renamed_dep.gitRev().?, "abc123")) return error.GitRevFailed;
    if (try renamed_dep.isCratesIo()) return error.GitDepShouldNotBeCratesIo;

    const local_dep = m1.dependencies.get("local_dep").?;
    if (try local_dep.isCratesIo()) return error.PathDepShouldNotBeCratesIo;

    if (!m1.dev_dependencies.contains("pretty_assertions")) return error.DevDepMissing;
    if (!m1.build_dependencies.contains("cc")) return error.BuildDepMissing;
    if (!m1.target.get("cfg(unix)").?.dependencies.contains("libc")) return error.TargetDepMissing;
    if (!m1.patch.get("crates-io").?.contains("serde")) return error.PatchDepMissing;

    // Profiles checks
    const rel_prof = m1.profile.release.?;
    if (rel_prof.opt_level.?.asInt().? != 3) return error.ProfileOptLevelFailed;
    if (rel_prof.lto.? != .Thin) return error.ProfileLtoFailed;
    if (rel_prof.strip.? != .Symbols) return error.ProfileStripFailed;
    if (rel_prof.debug.? != .Lines) return error.ProfileDebugFailed;
    if (rel_prof.panicStrategy().? != .Abort) return error.ProfilePanicFailed;
    if (rel_prof.codegen_units.? != 1) return error.ProfileCodegenUnitsFailed;
    const dist_prof = m1.profile.getCustom("dist").?;
    if (!std.mem.eql(u8, dist_prof.inherits.?, "release")) return error.CustomProfileInheritsFailed;
    if (dist_prof.lto.? != .Fat) return error.CustomProfileLtoFailed;

    // Badges & Lints & RFC 3416 feature checks
    if (m1.badges.maintenance.status != .ActivelyDeveloped) return error.BadgeStatusFailed;
    if (!std.mem.eql(u8, m1.badges.gitlab.?.repository, "lib.rs/cargo_toml")) return error.BadgeGitlabFailed;
    const lints1 = try m1.getLints();
    if (lints1.get("rust").?.get("unsafe_code").?.level != .Forbid) return error.LintRustFailed;
    const clippy_all = lints1.get("clippy").?.get("all").?;
    if (clippy_all.level != .Warn || clippy_all.priority != -1) return error.LintClippyFailed;
    if (!m1.features.get("rfc_feat").?.contains("async")) return error.Rfc3416FeatureFailed;

    // 2. Missing version defaults to 0.0.0 and publish = false
    let m_nover = try fromSlice(alloc, "[package]\nname = \"internal-tool\"\n");
    defer m_nover.deinit(alloc);
    const nover_ver = try m_nover.package.?.getVersion();
    if (!std.mem.eql(u8, nover_ver, "0.0.0")) return error.DefaultVersionFailed;
    const nover_pub = try m_nover.package.?.getPublish();
    if (nover_pub.eqlBool(true)) return error.DefaultPublishShouldBeFalse;

    // 3. Reject `{ workspace = false }`
    const bad_ws_res = fromStr(alloc, "[package]\nname = \"bad\"\nversion = { workspace = false }\n");
    if (ok_m := bad_ws_res catch null) {
        let mut_m = ok_m;
        mut_m.deinit(alloc);
        return error.ExpectedWorkspaceFalseError;
    }

    // 4. Workspace inheritance + MemoryFilesystem auto-discovery
    const ws_toml =
        \\[workspace]
        \\members = ["crates/app"]
        \\resolver = "2"
        \\
        \\[workspace.package]
        \\version = "2.5.0"
        \\edition = "2024"
        \\authors = ["Workspace Team"]
        \\license = "MIT"
        \\readme = "README.md"
        \\
        \\[workspace.dependencies]
        \\anyhow = "1.0"
        \\core_lib = { path = "crates/core", version = "0.1" }
        \\
        \\[workspace.lints.rust]
        \\missing_docs = "warn"
    ;

    const member_toml =
        \\[package]
        \\name = "my-app"
        \\version = { workspace = true }
        \\edition = { workspace = true }
        \\authors = { workspace = true }
        \\license = { workspace = true }
        \\readme = { workspace = true }
        \\
        \\[[bin]]
        \\name = "cli"
        \\required-features = ["cli-feat"]
        \\
        \\[dependencies]
        \\anyhow = { workspace = true, optional = true }
        \\core_lib = { workspace = true, features = ["extra"] }
        \\
        \\[lints]
        \\workspace = true
    ;

    let mem_fs = MemoryFilesystem.init();
    defer mem_fs.deinit(alloc);
    try mem_fs.setRootWorkspace(alloc, "/ws", ws_toml);
    try mem_fs.addEmptyFile(alloc, "src/lib.rs");
    try mem_fs.addEmptyFile(alloc, "src/main.rs");
    try mem_fs.addEmptyFile(alloc, "src/bin/cli.rs");
    try mem_fs.addEmptyFile(alloc, "src/bin/worker/main.rs");
    try mem_fs.addEmptyFile(alloc, "examples/hello.rs");
    try mem_fs.addEmptyFile(alloc, "tests/e2e.rs");
    try mem_fs.addEmptyFile(alloc, "benches/speed.rs");
    try mem_fs.addEmptyFile(alloc, "build.rs");

    let member = try parseManifest(alloc, member_toml);
    defer member.deinit(alloc);
    if (!member.needsWorkspaceInheritance()) return error.ExpectedNeedsInheritance;

    const afs = AbstractFilesystem.fromMemory(&mem_fs);
    try completeFromAbstractFilesystem(alloc, &member, afs, null, null);
    if (member.needsWorkspaceInheritance()) return error.ExpectedInheritanceCompleted;

    // Verify inherited package properties
    const mpkg = member.package.?;
    const mpkg_ver = try mpkg.getVersion();
    if (!std.mem.eql(u8, mpkg_ver, "2.5.0")) return error.InheritedVersionFailed;
    const mpkg_ed = try mpkg.getEdition();
    if (mpkg_ed != .E2024) return error.InheritedEditionFailed;
    const mpkg_lic = try mpkg.getLicense();
    if (!std.mem.eql(u8, mpkg_lic.?, "MIT")) return error.InheritedLicenseFailed;
    const mpkg_readme = try mpkg.getReadme();
    if (!std.mem.eql(u8, mpkg_readme.asPath().?, "/ws/README.md")) return error.InheritedReadmePathFailed;
    if (!std.mem.eql(u8, mpkg.build.?.asPath().?, "build.rs")) return error.AutoBuildRsFailed;

    // Verify inherited dependencies & path joining & overrides
    const inh_anyhow = member.dependencies.get("anyhow").?;
    if (!inh_anyhow.optional()) return error.InheritedDepOptionalFailed;
    if (!std.mem.eql(u8, try inh_anyhow.tryReq(), "1.0")) return error.InheritedDepVerFailed;

    const inh_core = member.dependencies.get("core_lib").?;
    const core_det = inh_core.detail().?;
    if (!core_det.inherited) return error.InheritedFlagFailed;
    if (!std.mem.eql(u8, core_det.path.?, "/ws/crates/core")) return error.InheritedPathJoinFailed;
    if (!core_det.features.contains("extra")) return error.InheritedFeaturesMergeFailed;

    // Verify inherited lints
    const mlints = try member.getLints();
    if (mlints.get("rust").?.get("missing_docs").?.level != .Warn) return error.InheritedLintsFailed;

    // Verify auto-discovered products
    const lib_prod = member.lib.?;
    if (!std.mem.eql(u8, lib_prod.name.?, "my_app")) return error.AutoLibNameFailed;
    if (!std.mem.eql(u8, lib_prod.path.?, "src/lib.rs")) return error.AutoLibPathFailed;
    if (lib_prod.edition.? != .E2024) return error.AutoLibEditionFailed;

    // Bins sorted: cli (partial override preserved!), my-app (src/main.rs), worker (src/bin/worker/main.rs)
    if (member.bin.items.len != 3) return error.AutoBinCountFailed;
    if (!std.mem.eql(u8, member.bin.items[0].name.?, "cli")) return error.AutoBin0NameFailed;
    if (!std.mem.eql(u8, member.bin.items[0].path.?, "src/bin/cli.rs")) return error.AutoBin0PathFailed;
    if (!member.bin.items[0].required_features.contains("cli-feat")) return error.AutoBin0ReqFeatFailed;
    if (!std.mem.eql(u8, member.bin.items[1].name.?, "my-app")) return error.AutoBin1NameFailed;
    if (!std.mem.eql(u8, member.bin.items[2].name.?, "worker")) return error.AutoBin2NameFailed;
    if (!std.mem.eql(u8, member.bin.items[2].path.?, "src/bin/worker/main.rs")) return error.AutoBin2PathFailed;

    if (member.example.items.len != 1 || !std.mem.eql(u8, member.example.items[0].name.?, "hello")) return error.AutoExampleFailed;
    if (member.test_products.items.len != 1 || !std.mem.eql(u8, member.test_products.items[0].name.?, "e2e")) return error.AutoTestFailed;
    if (member.bench.items.len != 1 || !std.mem.eql(u8, member.bench.items[0].name.?, "speed")) return error.AutoBenchFailed;

    // 5. FeatureResolver full graph test (mirroring upstream features.rs::features_test)
    const feat_toml =
        \\[package]
        \\name = "foo"
        \\
        \\[[bin]]
        \\name = "thebin"
        \\required-features = ["__hidden2", "loop3"]
        \\
        \\[dependencies]
        \\not_optional = { path = "..", package = "actual_pkg", features = ["f1", "f2"] }
        \\depend = { version = "1.0.0", package = "actual_pkg", optional = true, default-features = false }
        \\implied_standalone = { version = "1.0.0", optional = true }
        \\implied_referenced = { version = "1.0.0", optional = true }
        \\not_relevant = "2"
        \\feature_for_hidden = { version = "2", optional = true }
        \\__hidden_dep = { version = "2", optional = true }
        \\
        \\[build-dependencies]
        \\a_dep = { version = "1.0.0", optional = true }
        \\
        \\[features]
        \\default = ["x"]
        \\a = []
        \\b = ["a", "implied_referenced/with_feature", "depend/default", "depend/default"]
        \\c = ["__hidden"]
        \\x = ["__hidden", "c", "not_optional/f2", "not_optional/f3", "not_optional/default"]
        \\__hidden = ["__hidden2"]
        \\__hidden2 = ["dep:depend", "depend/with_x", "depend?/with_y", "__hidden0"]
        \\__hidden0 = ["a"]
        \\enables_hidden = ["__hidden0"]
        \\__feature_for_hidden = ["feature_for_hidden"]
        \\loop1 = ["loop2"]
        \\loop2 = ["loop3", "a_dep?/maybe", "a_dep?/maybe_too", "depend/with_loop"]
        \\loop3 = ["loop1", "implied_referenced/from_loop_3"]
    ;

    let fm = try fromStr(alloc, feat_toml);
    defer fm.deinit(alloc);

    const resolver = FeatureResolver.init();
    let rf = try resolver.parse(alloc, fm);
    defer rf.deinit(alloc);

    if (!rf.removed_hidden_features) return error.ExpectedHiddenRemoved;
    if (rf.containsFeature("__hidden") || rf.containsFeature("__hidden2") || rf.containsFeature("__hidden_dep")) {
        return error.HiddenFeatureLeaked;
    }
    if (rf.featureCount() != 13) return error.FeatureCountMismatch;
    if (rf.containsFeature("depend")) return error.DepSyntaxShouldSuppressImplicitFeature;
    if (rf.dependencyCount() != 7) return error.DepCountMismatch;
    if (rf.containsDependency("not_relevant")) return error.NotRelevantDepShouldBeSkipped;
    if (!std.mem.eql(u8, rf.getDependency("not_optional").?.crate_name, "actual_pkg")) return error.DepCrateNameMismatch;
    if (rf.getDependency("a_dep").?.kind() != .Build) return error.BuildDepKindMismatch;

    const feat_x = rf.getFeature("x").?;
    if (!feat_x.enables_features.contains("a") || !feat_x.enables_features.contains("c")) return error.FeatureXEnablesMismatch;
    // Redundant not_optional/f2 and not_optional/default stripped, only f3 remains
    const not_opt_act = feat_x.getDepAction("not_optional").?;
    if (not_opt_act.dep_features.len() != 1 || !not_opt_act.dep_features.contains("f3")) return error.RedundantDepFeatNotStripped;

    const feat_loop2 = rf.getFeature("loop2").?;
    if (!feat_loop2.getDepAction("a_dep").?.is_conditional) return error.WeakDepConditionalFailed;
    if (feat_loop2.getDepAction("depend").?.is_conditional) return error.StrongDepShouldNotBeConditional;

    // Cycle-safe recursive transitive feature activation
    const feat_loop1 = rf.getFeature("loop1").?;
    let rec = try feat_loop1.enablesRecursive(alloc, rf.features.items);
    defer rec.deinit(alloc);
    if (!rec.containsFeature("loop1") || !rec.containsFeature("loop2") || !rec.containsFeature("loop3")) {
        return error.RecursiveCycleFeaturesFailed;
    }
    if (!rec.containsDep("implied_referenced") || !rec.containsDep("depend")) return error.RecursiveDepsFailed;
    if (rec.containsDep("a_dep")) return error.ConditionalDepShouldNotBeInRecursiveDeps;

    // 6. Error formatting sanity check
    let ws_err = try CargoError.workspace(alloc, "not found", "/tmp/Cargo.toml");
    defer ws_err.deinit(alloc);
    const err_str = try ws_err.formatTo(alloc);
    defer alloc.free(err_str);
    if (std.mem.indexOf(u8, err_str, "/tmp/Cargo.toml") == null) return error.ErrorFormatFailed;
}
