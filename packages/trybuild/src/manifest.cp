// packages/trybuild/src/manifest.cp — Cargo manifest, dependencies, inheritance, and rustflags
// Ported 1:1 from crates.io/trybuild@1.0.127 (src/manifest.rs, src/dependencies.rs, src/inherit.rs, src/rustflags.rs)

import { CpVec } from "cap:col";
import { StrBuf, Directory, strStartsWith } from "./env_path.cp";

/// Supported Rust editions in generated trybuild manifests.
pub enum Edition {
    E2015,
    E2018,
    E2021,
    E2024,
}

/// Converts an `Edition` enum to its Cargo.toml string literal.
pub fn editionToString(ed: Edition): string {
    match (ed) {
        Edition.E2015 => return "2015",
        Edition.E2018 => return "2018",
        Edition.E2021 => return "2021",
        Edition.E2024 => return "2024",
    }
}

/// Parses an edition string ("2015", "2018", "2021", "2024").
pub fn parseEdition(s: string): Edition? {
    if (s == "2015") { return Edition.E2015; }
    if (s == "2018") { return Edition.E2018; }
    if (s == "2021") { return Edition.E2021; }
    if (s == "2024") { return Edition.E2024; }
    return null;
}

/// Represents `edition = "2021"` or `edition.workspace = true` (from `src/inherit.rs`).
pub struct EditionOrInherit {
    pub inherited: bool;
    pub edition: Edition;

    pub static fn explicit(ed: Edition): EditionOrInherit {
        return EditionOrInherit { inherited: false, edition: ed };
    }

    pub static fn workspaceInherited(): EditionOrInherit {
        return EditionOrInherit { inherited: true, edition: Edition.E2021 };
    }

    pub fn resolve(workspace_edition: Edition): Edition {
        if (_.inherited) {
            return workspace_edition;
        }
        return _.edition;
    }
}

/// Single dependency specification matching `trybuild/src/dependencies.rs::Dependency`.
pub struct Dependency {
    pub name: string;
    pub version: string;
    pub path: string;
    pub default_features: bool;
    pub features: CpVec<string>;
    pub package_alias: string;
    pub git: string;
    pub branch: string;
    pub tag: string;
    pub rev: string;
    pub registry: string;
    pub optional: bool;

    pub static fn fromVersion(name: string, version: string): Dependency {
        return Dependency {
            name: name,
            version: version,
            path: "",
            default_features: true,
            features: CpVec<string>.new(),
            package_alias: "",
            git: "",
            branch: "",
            tag: "",
            rev: "",
            registry: "",
            optional: false,
        };
    }

    pub static fn fromPath(name: string, path: string): Dependency {
        return Dependency {
            name: name,
            version: "",
            path: path,
            default_features: true,
            features: CpVec<string>.new(),
            package_alias: "",
            git: "",
            branch: "",
            tag: "",
            rev: "",
            registry: "",
            optional: false,
        };
    }

    pub fn deinit(*_) {
        _.features.deinit();
    }

    pub fn addFeature(*_, feat: string) {
        _.features.push(feat);
    }

    pub fn isPathDep(): bool {
        return _.path.len > 0;
    }

    /// Formats this dependency as a Cargo.toml inline table line.
    pub fn writeTomlLine(out: *StrBuf) {
        out.pushStr(_.name);
        out.pushStr(" = { ");
        let first = true;
        if (_.version.len > 0) {
            out.pushStr("version = \"");
            out.pushStr(_.version);
            out.pushStr("\"");
            first = false;
        }
        if (_.path.len > 0) {
            if (!first) { out.pushStr(", "); }
            out.pushStr("path = \"");
            out.pushStr(_.path);
            out.pushStr("\"");
            first = false;
        }
        if (_.package_alias.len > 0) {
            if (!first) { out.pushStr(", "); }
            out.pushStr("package = \"");
            out.pushStr(_.package_alias);
            out.pushStr("\"");
            first = false;
        }
        if (!_.default_features) {
            if (!first) { out.pushStr(", "); }
            out.pushStr("default-features = false");
            first = false;
        }
        if (_.features.len > 0) {
            if (!first) { out.pushStr(", "); }
            out.pushStr("features = [");
            let i: usize = 0;
            while (i < _.features.len) {
                if (i > 0) { out.pushStr(", "); }
                out.pushStr("\"");
                out.pushStr(_.features.data[i]);
                out.pushStr("\"");
                i += 1;
            }
            out.pushStr("]");
            first = false;
        }
        if (_.git.len > 0) {
            if (!first) { out.pushStr(", "); }
            out.pushStr("git = \"");
            out.pushStr(_.git);
            out.pushStr("\"");
        }
        out.pushLine(" }");
    }
}

/// Binary target entry `[[bin]]` inside the generated trybuild Cargo.toml.
pub struct BinTarget {
    pub name: string;
    pub path: string;

    pub static fn new(name: string, path: string): BinTarget {
        return BinTarget { name: name, path: path };
    }
}

/// Patch override entry under `[patch.<registry>]`.
pub struct PatchEntry {
    pub registry: string;
    pub crate_name: string;
    pub path: string;
    pub git: string;

    pub static fn pathPatch(registry: string, crate_name: string, path: string): PatchEntry {
        return PatchEntry {
            registry: registry,
            crate_name: crate_name,
            path: path,
            git: "",
        };
    }
}

/// Generated Cargo.toml manifest for compiling trybuild UI test suites.
pub struct BuildManifest {
    pub package_name: string;
    pub package_version: string;
    pub edition: Edition;
    pub resolver: string;
    pub publish: bool;
    pub bins: CpVec<BinTarget>;
    pub dependencies: CpVec<Dependency>;
    pub patches: CpVec<PatchEntry>;
    pub features: CpVec<string>;
    pub is_workspace_root: bool;

    pub static fn new(package_name: string, edition: Edition): BuildManifest {
        return BuildManifest {
            package_name: package_name,
            package_version: "0.0.0",
            edition: edition,
            resolver: "2",
            publish: false,
            bins: CpVec<BinTarget>.new(),
            dependencies: CpVec<Dependency>.new(),
            patches: CpVec<PatchEntry>.new(),
            features: CpVec<string>.new(),
            is_workspace_root: true,
        };
    }

    pub fn deinit(*_) {
        _.bins.deinit();
        let i: usize = 0;
        while (i < _.dependencies.len) {
            _.dependencies.data[i].deinit();
            i += 1;
        }
        _.dependencies.deinit();
        _.patches.deinit();
        _.features.deinit();
    }

    pub fn addBin(*_, name: string, path: string) {
        _.bins.push(BinTarget.new(name, path));
    }

    pub fn addDependency(*_, dep: Dependency) {
        _.dependencies.push(dep);
    }

    pub fn addPatch(*_, patch: PatchEntry) {
        _.patches.push(patch);
    }

    pub fn addFeature(*_, feat: string) {
        _.features.push(feat);
    }

    /// Serializes the manifest into valid Cargo.toml text.
    pub fn toToml(out: *StrBuf) {
        out.clear();
        out.pushLine("[package]");
        out.pushStr("name = \"");
        out.pushStr(_.package_name);
        out.pushLine("\"");
        out.pushStr("version = \"");
        out.pushStr(_.package_version);
        out.pushLine("\"");
        out.pushStr("edition = \"");
        out.pushStr(editionToString(_.edition));
        out.pushLine("\"");
        if (_.resolver.len > 0) {
            out.pushStr("resolver = \"");
            out.pushStr(_.resolver);
            out.pushLine("\"");
        }
        if (!_.publish) {
            out.pushLine("publish = false");
        }
        out.pushByte(10);

        if (_.features.len > 0) {
            out.pushLine("[features]");
            let fi: usize = 0;
            while (fi < _.features.len) {
                out.pushStr(_.features.data[fi]);
                out.pushLine(" = []");
                fi += 1;
            }
            out.pushByte(10);
        }

        let bi: usize = 0;
        while (bi < _.bins.len) {
            out.pushLine("[[bin]]");
            out.pushStr("name = \"");
            out.pushStr(_.bins.data[bi].name);
            out.pushLine("\"");
            out.pushStr("path = \"");
            out.pushStr(_.bins.data[bi].path);
            out.pushLine("\"");
            out.pushByte(10);
            bi += 1;
        }

        if (_.dependencies.len > 0) {
            out.pushLine("[dependencies]");
            let di: usize = 0;
            while (di < _.dependencies.len) {
                _.dependencies.data[di].writeTomlLine(out);
                di += 1;
            }
            out.pushByte(10);
        }

        if (_.patches.len > 0) {
            let pi: usize = 0;
            while (pi < _.patches.len) {
                let p = _.patches.data[pi];
                out.pushStr("[patch.");
                out.pushStr(p.registry);
                out.pushLine("]");
                out.pushStr(p.crate_name);
                out.pushStr(" = { path = \"");
                out.pushStr(p.path);
                out.pushLine("\" }");
                pi += 1;
            }
            out.pushByte(10);
        }

        if (_.is_workspace_root) {
            out.pushLine("[workspace]");
        }
    }
}

/// Builds the `build.rustflags` array matching `trybuild/src/rustflags.rs`.
/// Always suppresses `dead_code` lints and forwards extra flags.
pub fn buildRustflagsToml(out: *StrBuf, extra_flags: []const string, has_pass_through: bool) {
    out.clear();
    out.pushStr("build.rustflags = [\"--cap-lints=warn\", \"-A\", \"dead_code\"");
    if (has_pass_through) {
        out.pushStr(", \"--cfg=trybuild\"");
    }
    let i: usize = 0;
    while (i < extra_flags.len) {
        out.pushStr(", \"");
        out.pushStr(extra_flags[i]);
        out.pushStr("\"");
        i += 1;
    }
    out.pushStr("]");
}

/// Checks whether a path is relative (does not start with `/`).
pub fn isRelativePath(p: string): bool {
    return p.len > 0 && !strStartsWith(p, "/");
}

/// Resolves a relative dependency path against `manifest_dir` into `out`.
pub fn resolveDependencyPath(out: *StrBuf, manifest_dir: Directory, dep_path: string) {
    if (!isRelativePath(dep_path)) {
        out.clear();
        out.pushStr(dep_path);
        return;
    }
    manifest_dir.joinInto(*out, dep_path);
}
