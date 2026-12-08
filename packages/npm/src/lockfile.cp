// Package lockfile (package-lock.json / npm-shrinkwrap.json) v1/v2/v3 parser, serializer, and diff engine.
// Ported from npm@12.2.3 (@npmcli/arborist shrinkwrap.js, lib/utils/validate-lockfile.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    DepType,
    DEFAULT_LOCKFILE_VERSION,
    PackageManifest,
    trimAscii,
    parseBoolSimple,
    parseU64Simple,
} from "./types.cp";
import { ArboristTree, ArboristNode, MAX_TREE_NODES } from "./arborist.cp";
import { isValidSri } from "./registry.cp";
import { jsonEscapeAppend } from "./utils.cp";

pub const MAX_LOCK_PACKAGES: usize = 64;
pub const MAX_LOCK_REQUIRES: usize = 16;

pub enum LockfileKind {
    package_lock,
    npm_shrinkwrap,
    hidden_lockfile,
}

pub fn lockfileFilename(kind: LockfileKind): []const u8 {
    return switch (kind) {
        .package_lock => "package-lock.json",
        .npm_shrinkwrap => "npm-shrinkwrap.json",
        .hidden_lockfile => "node_modules/.package-lock.json",
    };
}

pub struct LockDepRef {
    pub name: MedStr = MedStr{},
    pub spec: SmallStr = SmallStr{},
}

pub struct LockPackageEntry {
    pub path: PathStr = PathStr{},
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub resolved: LongStr = LongStr{},
    pub integrity: MedStr = MedStr{},
    pub license: SmallStr = SmallStr{},
    pub is_dev: bool = false,
    pub is_optional: bool = false,
    pub is_peer: bool = false,
    pub is_dev_optional: bool = false,
    pub is_bundled: bool = false,
    pub is_extraneous: bool = false,
    pub is_link: bool = false,
    pub has_install_script: bool = false,
    pub has_shrinkwrap: bool = false,
    pub link_target: PathStr = PathStr{},
    pub funding_url: LongStr = LongStr{},
    pub deprecated: LongStr = LongStr{},
    pub deps: [MAX_LOCK_REQUIRES]LockDepRef = std.mem.zeroes([MAX_LOCK_REQUIRES]LockDepRef),
    pub dep_count: usize = 0,

    pub fn addDepRef(*_, dep_name: []const u8, spec: []const u8): bool {
        if (_.dep_count >= MAX_LOCK_REQUIRES) return false;
        let r = LockDepRef{};
        r.name.set(dep_name);
        r.spec.set(spec);
        _.deps[_.dep_count] = r;
        _.dep_count += 1;
        return true;
    }
}

pub struct LockfileDocument {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub lockfile_version: u8 = DEFAULT_LOCKFILE_VERSION,
    pub requires: bool = true,
    pub kind: LockfileKind = .package_lock,
    pub packages: [MAX_LOCK_PACKAGES]LockPackageEntry = std.mem.zeroes([MAX_LOCK_PACKAGES]LockPackageEntry),
    pub package_count: usize = 0,

    pub static fn init(name: []const u8, ver: []const u8, lf_version: u8): LockfileDocument {
        let doc = LockfileDocument{};
        doc.name.set(name);
        doc.version.set(ver);
        doc.lockfile_version = if (lf_version >= 1 and lf_version <= 3) lf_version else DEFAULT_LOCKFILE_VERSION;
        return doc;
    }

    pub fn addPackage(*_, entry: LockPackageEntry): bool {
        let i: usize = 0;
        while (i < _.package_count) {
            if (_.packages[i].path.eql(entry.path.slice())) {
                _.packages[i] = entry;
                return true;
            }
            i += 1;
        }
        if (_.package_count >= MAX_LOCK_PACKAGES) return false;
        _.packages[_.package_count] = entry;
        _.package_count += 1;
        return true;
    }

    pub fn findByPath(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.package_count) {
            if (_.packages[i].path.eql(path)) return i;
            i += 1;
        }
        return null;
    }

    pub fn findByName(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.package_count) {
            if (_.packages[i].name.eql(name)) return i;
            i += 1;
        }
        return null;
    }

    pub fn countProd(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.package_count) {
            const p = _.packages[i];
            if (!p.path.isEmpty() and !p.is_dev and !p.is_optional and !p.is_peer) c += 1;
            i += 1;
        }
        return c;
    }

    pub fn countDev(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.package_count) {
            if (!_.packages[i].path.isEmpty() and _.packages[i].is_dev) c += 1;
            i += 1;
        }
        return c;
    }

    pub fn countWithIntegrity(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.package_count) {
            if (!_.packages[i].integrity.isEmpty() and isValidSri(_.packages[i].integrity.slice())) c += 1;
            i += 1;
        }
        return c;
    }
}

/// Converts an `ArboristTree` into a `LockfileDocument` (supports v1, v2, v3).
pub fn lockfileFromTree(tree: ArboristTree, lf_version: u8): LockfileDocument {
    const root_name = if (tree.node_count > 0) tree.nodes[0].name.slice() else "";
    const root_ver = if (tree.node_count > 0) tree.nodes[0].version.slice() else "";
    let doc = LockfileDocument.init(root_name, root_ver, lf_version);

    let i: usize = 0;
    while (i < tree.node_count and doc.package_count < MAX_LOCK_PACKAGES) {
        const n = tree.nodes[i];
        let entry = LockPackageEntry{};
        entry.path = n.location;
        entry.name = n.name;
        entry.version = n.version;
        entry.resolved = n.resolved;
        entry.integrity = n.integrity;
        entry.license = n.license;
        entry.is_dev = n.is_dev;
        entry.is_optional = n.is_optional;
        entry.is_peer = n.is_peer;
        entry.is_bundled = n.is_bundled;
        entry.is_extraneous = n.is_extraneous;
        entry.is_link = n.is_link;
        entry.has_install_script = n.has_install_script;
        entry.has_shrinkwrap = n.has_shrinkwrap;
        entry.link_target = n.target_location;
        entry.funding_url = n.funding_url;
        entry.deprecated = n.deprecated;

        // Collect outgoing dependency refs from tree edges
        let e: usize = 0;
        while (e < tree.edge_count) {
            if (tree.edges[e].source_id == i) {
                * = entry.addDepRef(tree.edges[e].name.slice(), tree.edges[e].spec.slice());
            }
            e += 1;
        }
        * = doc.addPackage(entry);
        i += 1;
    }
    return doc;
}

/// Reconstructs an `ArboristTree` from a `LockfileDocument`.
pub fn treeFromLockfile(doc: LockfileDocument): ArboristTree {
    let tree = ArboristTree.init(doc.name.slice(), doc.version.slice());
    tree.lockfile_version = doc.lockfile_version;

    // First pass: add all non-root packages
    let i: usize = 0;
    while (i < doc.package_count) {
        const p = doc.packages[i];
        if (p.path.isEmpty()) {
            if (tree.node_count > 0) {
                tree.nodes[0].license = p.license;
            }
            i += 1;
            continue;
        }
        let n = ArboristNode{};
        n.name = p.name;
        if (n.name.isEmpty()) {
            n.name.set(extractNameFromNodeModulesPath(p.path.slice()));
        }
        n.version = p.version;
        n.location = p.path;
        n.resolved = p.resolved;
        n.integrity = p.integrity;
        n.license = p.license;
        n.is_dev = p.is_dev;
        n.is_optional = p.is_optional;
        n.is_peer = p.is_peer;
        n.is_bundled = p.is_bundled;
        n.is_extraneous = p.is_extraneous;
        n.is_link = p.is_link;
        n.has_install_script = p.has_install_script;
        n.has_shrinkwrap = p.has_shrinkwrap;
        n.target_location = p.link_target;
        n.funding_url = p.funding_url;
        n.deprecated = p.deprecated;
        n.parent_id = 0;
        n.depth = countPathDepth(p.path.slice());
        * = tree.addNode(n);
        i += 1;
    }

    // Second pass: add edges from lockfile dep refs
    let k: usize = 0;
    while (k < doc.package_count) {
        const p = doc.packages[k];
        const src_id = if (p.path.isEmpty()) 0 else (tree.findNodeByLocation(p.path.slice()) orelse 0);
        let d: usize = 0;
        while (d < p.dep_count) {
            * = tree.addEdge(src_id, p.deps[d].name.slice(), p.deps[d].spec.slice(), .prod);
            d += 1;
        }
        k += 1;
    }
    tree.resolveAllEdges();
    return tree;
}

/// Extracts the package name from a `node_modules/` path (including scoped `@scope/pkg`).
pub fn extractNameFromNodeModulesPath(path: []const u8): []const u8 {
    const marker = "node_modules/";
    let pos: usize = 0;
    let last_found: usize? = null;
    while (pos < path.len) {
        if (idx := std.mem.indexOfPos(u8, path, pos, marker)) {
            last_found = idx + marker.len;
            pos = idx + marker.len;
        } else {
            break;
        }
    }
    if (start := last_found) {
        return path[start..];
    }
    return path;
}

fn countPathDepth(path: []const u8): u32 {
    const marker = "node_modules/";
    let count: u32 = 0;
    let pos: usize = 0;
    while (pos < path.len) {
        if (idx := std.mem.indexOfPos(u8, path, pos, marker)) {
            count += 1;
            pos = idx + marker.len;
        } else {
            break;
        }
    }
    return if (count == 0) 1 else count;
}

/// Serializes a `LockfileDocument` into JSON (compact or formatted).
pub fn serializeLockfileJson(doc: LockfileDocument, out: *HugeStr) {
    out.clear();
    out.append("{\"name\":\"");
    jsonEscapeAppend(doc.name.slice(), out);
    out.append("\",\"version\":\"");
    jsonEscapeAppend(doc.version.slice(), out);
    out.append("\",\"lockfileVersion\":");
    out.appendU64(doc.lockfile_version);
    out.append(",\"requires\":");
    out.append(if (doc.requires) "true" else "false");

    if (doc.lockfile_version >= 2) {
        out.append(",\"packages\":{");
        let i: usize = 0;
        while (i < doc.package_count) {
            if (i > 0) out.appendByte(',');
            const p = doc.packages[i];
            out.appendByte('"');
            jsonEscapeAppend(p.path.slice(), out);
            out.append("\":{\"version\":\"");
            jsonEscapeAppend(p.version.slice(), out);
            out.appendByte('"');
            if (!p.resolved.isEmpty()) {
                out.append(",\"resolved\":\"");
                jsonEscapeAppend(p.resolved.slice(), out);
                out.appendByte('"');
            }
            if (!p.integrity.isEmpty()) {
                out.append(",\"integrity\":\"");
                jsonEscapeAppend(p.integrity.slice(), out);
                out.appendByte('"');
            }
            if (p.is_dev) out.append(",\"dev\":true");
            if (p.is_optional) out.append(",\"optional\":true");
            if (p.is_peer) out.append(",\"peer\":true");
            if (p.is_link) out.append(",\"link\":true");
            if (p.has_install_script) out.append(",\"hasInstallScript\":true");
            out.appendByte('}');
            i += 1;
        }
        out.appendByte('}');
    }

    if (doc.lockfile_version <= 2) {
        out.append(",\"dependencies\":{");
        let first = true;
        let i: usize = 0;
        while (i < doc.package_count) {
            const p = doc.packages[i];
            if (!p.path.isEmpty()) {
                if (!first) out.appendByte(',');
                first = false;
                out.appendByte('"');
                jsonEscapeAppend(p.name.slice(), out);
                out.append("\":{\"version\":\"");
                jsonEscapeAppend(p.version.slice(), out);
                out.appendByte('"');
                if (!p.resolved.isEmpty()) {
                    out.append(",\"resolved\":\"");
                    jsonEscapeAppend(p.resolved.slice(), out);
                    out.appendByte('"');
                }
                if (!p.integrity.isEmpty()) {
                    out.append(",\"integrity\":\"");
                    jsonEscapeAppend(p.integrity.slice(), out);
                    out.appendByte('"');
                }
                if (p.is_dev) out.append(",\"dev\":true");
                out.appendByte('}');
            }
            i += 1;
        }
        out.appendByte('}');
    }

    out.appendByte('}');
}

/// Extracts `lockfileVersion` from raw JSON text without full heap allocation.
pub fn detectLockfileVersionFromJson(json_text: []const u8): u8? {
    const key = "\"lockfileVersion\"";
    const idx = std.mem.indexOf(u8, json_text, key) orelse return null;
    let i = idx + key.len;
    while (i < json_text.len and (json_text[i] == ' ' or json_text[i] == ':' or json_text[i] == '\t')) {
        i += 1;
    }
    if (i >= json_text.len) return null;
    if (json_text[i] >= '1' and json_text[i] <= '3') {
        return json_text[i] - '0';
    }
    return null;
}

/// Converts a `LockfileDocument` between v1, v2, and v3 formats.
pub fn convertLockfileVersion(doc: LockfileDocument, target_version: u8): LockfileDocument {
    let out = LockfileDocument{
        .name = doc.name,
        .version = doc.version,
        .lockfile_version = if (target_version >= 1 and target_version <= 3) target_version else doc.lockfile_version,
        .requires = doc.requires,
        .kind = doc.kind,
        .packages = doc.packages,
        .package_count = doc.package_count,
    };
    return out;
}

pub struct LockfileDiffSummary {
    pub added: usize = 0,
    pub removed: usize = 0,
    pub updated: usize = 0,
    pub integrity_changed: usize = 0,
}

/// Compares two lockfile documents and summarizes package additions, removals, version updates, and integrity changes.
pub fn diffLockfiles(old_doc: LockfileDocument, new_doc: LockfileDocument): LockfileDiffSummary {
    let sum = LockfileDiffSummary{};
    let i: usize = 0;
    while (i < new_doc.package_count) {
        const np = new_doc.packages[i];
        if (np.path.isEmpty()) {
            i += 1;
            continue;
        }
        if (oidx := old_doc.findByPath(np.path.slice())) {
            const op = old_doc.packages[oidx];
            if (!op.version.eql(np.version.slice())) sum.updated += 1;
            if (!op.integrity.eql(np.integrity.slice())) sum.integrity_changed += 1;
        } else {
            sum.added += 1;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < old_doc.package_count) {
        const op = old_doc.packages[j];
        if (!op.path.isEmpty() and new_doc.findByPath(op.path.slice()) == null) {
            sum.removed += 1;
        }
        j += 1;
    }
    return sum;
}
