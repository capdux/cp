// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Cargo.toml / package manifest parser, dependency manager, semver bumper, and workspace inspector built on `toml_edit` & `toml`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlValue, TomlTable } from "./map.cp";
import { fromStr } from "./de.cp";
import { DocumentMut } from "./edit_document.cp";
import { parseDocumentMut } from "./edit_parser.cp";
import { DocumentEditor } from "./edit_ops.cp";
import { EditValue, EditInlineTable } from "./edit_value.cp";
import { EditItem } from "./edit_table.cp";

/// Compile-time feature gate for TOML package manifest (`Cargo.toml` / `pyproject.toml`) helpers.
const FEATURE_TOML_MANIFEST: bool = true;

/// Dependency section category in a Cargo-style TOML manifest.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DependencySection: u8 {
    /// `[dependencies]`.
    Normal = 0,
    /// `[dev-dependencies]`.
    Dev = 1,
    /// `[build-dependencies]`.
    Build = 2,

    /// Returns the TOML table header name for this section.
    pub fn tableName(): []const u8 {
        switch (_) {
            .Normal => return "dependencies",
            .Dev => return "dev-dependencies",
            .Build => return "build-dependencies",
        }
    }
}

/// Parsed dependency entry from `[dependencies]` / `[dev-dependencies]` / `[build-dependencies]`.
pub struct DependencySpec {
    /// Crate/package name.
    pub name: []const u8 = "",
    /// Version requirement (e.g. `"^1.0"`, `"0.22"`).
    pub version: ([]const u8)? = null,
    /// Optional local path dependency.
    pub path: ([]const u8)? = null,
    /// Optional git repository URL.
    pub git: ([]const u8)? = null,
    /// Optional git branch.
    pub branch: ([]const u8)? = null,
    /// Optional git tag.
    pub tag: ([]const u8)? = null,
    /// Whether `optional = true`.
    pub optional: bool = false,
    /// Whether `default-features = false` (defaults to `true`).
    pub default_features: bool = true,
    /// Whether `workspace = true`.
    pub workspace: bool = false,
    /// Enabled feature names.
    pub features: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),

    /// Releases the feature list.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.features.deinit();
    }

    /// Returns `true` if this dependency is a simple version-only string (`foo = "1.0"`).
    pub fn isSimpleVersionOnly(): bool {
        return _.version != null and _.path == null and _.git == null
            and !_.optional and _.default_features and !_.workspace and _.features.items.len == 0;
    }
}

/// Parsed `[package]` metadata block.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PackageMeta {
    /// Package name.
    pub name: []const u8 = "",
    /// SemVer version string.
    pub version: []const u8 = "",
    /// Optional edition (e.g. `"2021"`, `"2024"`).
    pub edition: ([]const u8)? = null,
    /// Optional license expression.
    pub license: ([]const u8)? = null,
    /// Optional description.
    pub description: ([]const u8)? = null,
    /// Optional repository URL.
    pub repository: ([]const u8)? = null,
    /// Optional rust-version / MSRV.
    pub rust_version: ([]const u8)? = null,
    /// Whether `publish = false` (defaults to `true`).
    pub publish: bool = true,
}

/// Parsed SemVer `major.minor.patch` triple for version bumping.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SemverTriple {
    pub major: u64 = 0,
    pub minor: u64 = 0,
    pub patch: u64 = 0,

    /// Parses `"X.Y.Z"` (ignoring optional `-prerelease` or `+build` suffixes).
    pub static fn parse(version: []const u8): SemverTriple? {
        let core = version;
        let i: usize = 0;
        while (i < version.len) {
            if (version[i] == '-' or version[i] == '+') {
                core = version[0..i];
                break;
            }
            i += 1;
        }
        let dot1: usize? = null;
        let dot2: usize? = null;
        let k: usize = 0;
        while (k < core.len) {
            if (core[k] == '.') {
                if (dot1 == null) {
                    dot1 = k;
                } else if (dot2 == null) {
                    dot2 = k;
                } else {
                    return null;
                }
            }
            k += 1;
        }
        if (d1 := dot1) {
            if (d2 := dot2) {
                let maj = std.fmt.parseInt(u64, core[0..d1], 10) catch return null;
                let min = std.fmt.parseInt(u64, core[d1 + 1..d2], 10) catch return null;
                let pat = std.fmt.parseInt(u64, core[d2 + 1..core.len], 10) catch return null;
                return SemverTriple{ major: maj, minor: min, patch: pat };
            }
        }
        return null;
    }

    /// Bumps the patch component (`X.Y.Z` -> `X.Y.(Z+1)`).
    pub fn bumpPatch(): SemverTriple {
        return SemverTriple{ major: _.major, minor: _.minor, patch: _.patch + 1 };
    }

    /// Bumps the minor component (`X.Y.Z` -> `X.(Y+1).0`).
    pub fn bumpMinor(): SemverTriple {
        return SemverTriple{ major: _.major, minor: _.minor + 1, patch: 0 };
    }

    /// Bumps the major component (`X.Y.Z` -> `(X+1).0.0`).
    pub fn bumpMajor(): SemverTriple {
        return SemverTriple{ major: _.major + 1, minor: 0, patch: 0 };
    }

    /// Formats the triple as `"major.minor.patch"`.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}", .{ _.major, _.minor, _.patch });
    }
}

/// SemVer bump level selector.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SemverBumpLevel: u8 {
    Patch = 0,
    Minor = 1,
    Major = 2,
}

/// High-level TOML manifest inspector and lossless editor.
pub struct TomlManifest {
    /// Allocator owning parsed tables and lists.
    pub allocator: std.mem.Allocator,
    /// Parsed `TomlTable` root.
    pub table: TomlTable = TomlTable{},
    /// Extracted `[package]` metadata (if present).
    pub package: PackageMeta = PackageMeta{},
    /// `true` if `[package]` section is present.
    pub has_package: bool = false,
    /// `true` if `[workspace]` section is present.
    pub has_workspace: bool = false,
    /// Workspace member glob/path strings.
    pub workspace_members: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),

    /// Parses a Cargo-style TOML manifest string.
    pub static fn parse(allocator: std.mem.Allocator, input: []const u8): !TomlManifest? {
        let res = try fromStr(allocator, input);
        if (!res.is_ok) {
            return null;
        }
        let tbl = res.table;
        let m = TomlManifest{
            allocator: allocator,
            table: tbl,
            package: PackageMeta{},
            has_package: false,
            has_workspace: false,
            workspace_members: ManagedVec<[]const u8>.init(allocator),
        };
        try m.extractMetadata();
        return m;
    }

    /// Releases manifest resources.
    pub fn deinit(*_) {
        _.workspace_members.deinit();
        _.table.deinit(_.allocator);
    }

    /// Populates `_.package` and `_.workspace_members` from `_.table`.
    fn extractMetadata(*_): !void {
        if (pkg_val := _.table.get("package")) {
            if (pkg_val.kind == .Table) {
                _.has_package = true;
                let pt = &pkg_val.table_val;
                if (idx := pt.indexOf("name")) {
                    if (s := pt.slots.items[idx].value.asStr()) { _.package.name = s; }
                }
                if (idx := pt.indexOf("version")) {
                    if (s := pt.slots.items[idx].value.asStr()) { _.package.version = s; }
                }
                if (idx := pt.indexOf("edition")) {
                    if (s := pt.slots.items[idx].value.asStr()) { _.package.edition = s; }
                }
                if (idx := pt.indexOf("license")) {
                    if (s := pt.slots.items[idx].value.asStr()) { _.package.license = s; }
                }
                if (idx := pt.indexOf("description")) {
                    if (s := pt.slots.items[idx].value.asStr()) { _.package.description = s; }
                }
                if (idx := pt.indexOf("repository")) {
                    if (s := pt.slots.items[idx].value.asStr()) { _.package.repository = s; }
                }
                if (idx := pt.indexOf("rust-version")) {
                    if (s := pt.slots.items[idx].value.asStr()) { _.package.rust_version = s; }
                }
                if (idx := pt.indexOf("publish")) {
                    if (b := pt.slots.items[idx].value.asBool()) { _.package.publish = b; }
                }
            }
        }
        if (ws_val := _.table.get("workspace")) {
            if (ws_val.kind == .Table) {
                _.has_workspace = true;
                if (midx := ws_val.table_val.indexOf("members")) {
                    let mv = &ws_val.table_val.slots.items[midx].value;
                    if (mv.kind == .Array) {
                        let i: usize = 0;
                        while (i < mv.array_val.items.len) {
                            if (s := mv.array_val.items[i].asStr()) {
                                _.workspace_members.push(s) catch return error.OutOfMemory;
                            }
                            i += 1;
                        }
                    }
                }
            }
        }
    }

    /// Extracts all dependencies in `section` into `out`.
    pub fn collectDependencies(*_, section: DependencySection, out: *ManagedVec<DependencySpec>): !void {
        if (sec_val := _.table.get(section.tableName())) {
            if (sec_val.kind != .Table) {
                return;
            }
            let st = &sec_val.table_val;
            let i: usize = 0;
            while (i < st.slots.items.len) {
                let slot = &st.slots.items[i];
                let spec = DependencySpec{ name: slot.key, features: ManagedVec<[]const u8>.init(_.allocator) };
                if (slot.value.kind == .String) {
                    spec.version = slot.value.str_val;
                } else if (slot.value.kind == .Table) {
                    let dt = &slot.value.table_val;
                    if (idx := dt.indexOf("version")) {
                        if (s := dt.slots.items[idx].value.asStr()) { spec.version = s; }
                    }
                    if (idx := dt.indexOf("path")) {
                        if (s := dt.slots.items[idx].value.asStr()) { spec.path = s; }
                    }
                    if (idx := dt.indexOf("git")) {
                        if (s := dt.slots.items[idx].value.asStr()) { spec.git = s; }
                    }
                    if (idx := dt.indexOf("branch")) {
                        if (s := dt.slots.items[idx].value.asStr()) { spec.branch = s; }
                    }
                    if (idx := dt.indexOf("tag")) {
                        if (s := dt.slots.items[idx].value.asStr()) { spec.tag = s; }
                    }
                    if (idx := dt.indexOf("optional")) {
                        if (b := dt.slots.items[idx].value.asBool()) { spec.optional = b; }
                    }
                    if (idx := dt.indexOf("default-features")) {
                        if (b := dt.slots.items[idx].value.asBool()) { spec.default_features = b; }
                    }
                    if (idx := dt.indexOf("workspace")) {
                        if (b := dt.slots.items[idx].value.asBool()) { spec.workspace = b; }
                    }
                    if (idx := dt.indexOf("features")) {
                        let fv = &dt.slots.items[idx].value;
                        if (fv.kind == .Array) {
                            let f: usize = 0;
                            while (f < fv.array_val.items.len) {
                                if (fs := fv.array_val.items[f].asStr()) {
                                    spec.features.push(fs) catch return error.OutOfMemory;
                                }
                                f += 1;
                            }
                        }
                    }
                }
                out.push(spec) catch return error.OutOfMemory;
                i += 1;
            }
        }
    }
}

/// Losslessly bumps `[package].version` in a TOML manifest string while preserving all comments and formatting.
@cfg(FEATURE_TOML_MANIFEST)
pub fn bumpManifestVersion(
    allocator: std.mem.Allocator,
    manifest_src: []const u8,
    level: SemverBumpLevel,
): !([]u8)? {
    let res = try parseDocumentMut(allocator, manifest_src);
    if (!res.is_ok) {
        return null;
    }
    let doc = res.doc;
    defer doc.deinit(allocator);

    let editor = DocumentEditor.init(allocator, &doc);
    if (pkg_tbl := editor.findTablePath("package")) {
        if (ver_item := pkg_tbl.get("version")) {
            if (ver_str := ver_item.asStr()) {
                if (parsed := SemverTriple.parse(ver_str)) {
                    let next = parsed.bumpPatch();
                    if (level == .Minor) {
                        next = parsed.bumpMinor();
                    } else if (level == .Major) {
                        next = parsed.bumpMajor();
                    }
                    let next_str = try next.format(allocator);
                    defer {
                        unsafe {
                            allocator.free(next_str);
                        }
                    }
                    try editor.setString("package", "version", next_str);
                    return try doc.toTomlString(allocator);
                }
            }
        }
    }
    return null;
}

/// Losslessly adds or updates a dependency in a TOML manifest string, preserving all comments and formatting.
@cfg(FEATURE_TOML_MANIFEST)
pub fn addManifestDependency(
    allocator: std.mem.Allocator,
    manifest_src: []const u8,
    section: DependencySection,
    dep_name: []const u8,
    version_req: []const u8,
): !([]u8)? {
    let res = try parseDocumentMut(allocator, manifest_src);
    if (!res.is_ok) {
        return null;
    }
    let doc = res.doc;
    defer doc.deinit(allocator);

    let editor = DocumentEditor.init(allocator, &doc);
    try editor.setString(section.tableName(), dep_name, version_req);
    return try doc.toTomlString(allocator);
}

/// Losslessly removes a dependency from a TOML manifest string, preserving all sibling entries and comments.
@cfg(FEATURE_TOML_MANIFEST)
pub fn removeManifestDependency(
    allocator: std.mem.Allocator,
    manifest_src: []const u8,
    section: DependencySection,
    dep_name: []const u8,
): !([]u8)? {
    let res = try parseDocumentMut(allocator, manifest_src);
    if (!res.is_ok) {
        return null;
    }
    let doc = res.doc;
    defer doc.deinit(allocator);

    let editor = DocumentEditor.init(allocator, &doc);
    * = editor.removeKey(section.tableName(), dep_name);
    return try doc.toTomlString(allocator);
}
