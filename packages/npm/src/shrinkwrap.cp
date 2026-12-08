// Installed dependency inspection, duplicate version detector, license inventory, and tree JSON serializer.
// Ported from npm@12.2.3 (lib/utils/installed-deep.js, lib/utils/installed-shallow.js, lib/commands/ls.js).
const std = @import("std");
import {
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
} from "./types.cp";
import { ArboristTree, ArboristNode, MAX_TREE_NODES } from "./arborist.cp";
import { jsonEscapeAppend } from "./utils.cp";

pub const MAX_LICENSE_BUCKETS: usize = 24;
pub const MAX_DUPE_GROUPS: usize = 24;

pub struct InstalledEntry {
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub location: PathStr = PathStr{},
    pub depth: u32 = 0,
    pub is_dev: bool = false,
    pub is_optional: bool = false,
    pub is_extraneous: bool = false,
}

pub struct InstalledList {
    pub items: [MAX_TREE_NODES]InstalledEntry = std.mem.zeroes([MAX_TREE_NODES]InstalledEntry),
    pub count: usize = 0,

    pub fn add(*_, node: ArboristNode) {
        if (_.count >= MAX_TREE_NODES) return;
        let e = InstalledEntry{};
        e.name = node.name;
        e.version = node.version;
        e.location = node.location;
        e.depth = node.depth;
        e.is_dev = node.is_dev;
        e.is_optional = node.is_optional;
        e.is_extraneous = node.is_extraneous;
        _.items[_.count] = e;
        _.count += 1;
    }
}

/// Collects all direct (depth == 1) installed dependencies (mirrors `installed-shallow.js`).
pub fn collectInstalledShallow(tree: ArboristTree, include_dev: bool): InstalledList {
    let list = InstalledList{};
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.depth == 1 and (include_dev or !n.is_dev)) {
            list.add(n);
        }
        i += 1;
    }
    return list;
}

/// Collects all transitive installed dependencies up to `max_depth` (mirrors `installed-deep.js`).
pub fn collectInstalledDeep(tree: ArboristTree, max_depth: u32, include_dev: bool): InstalledList {
    let list = InstalledList{};
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.depth <= max_depth and (include_dev or !n.is_dev)) {
            list.add(n);
        }
        i += 1;
    }
    return list;
}

pub struct DuplicateVersionGroup {
    pub name: MedStr = MedStr{},
    pub count: usize = 0,
    pub versions: [4]SmallStr = std.mem.zeroes([4]SmallStr),
    pub version_count: usize = 0,
}

pub struct DuplicateReport {
    pub groups: [MAX_DUPE_GROUPS]DuplicateVersionGroup = std.mem.zeroes([MAX_DUPE_GROUPS]DuplicateVersionGroup),
    pub count: usize = 0,
}

/// Detects packages installed multiple times across the tree (either same or differing versions).
pub fn detectDuplicateInstallations(tree: ArboristTree): DuplicateReport {
    let rep = DuplicateReport{};
    let seen: [MAX_TREE_NODES]bool = std.mem.zeroes([MAX_TREE_NODES]bool);

    let i: usize = 1;
    while (i < tree.node_count) {
        if (seen[i]) {
            i += 1;
            continue;
        }
        const name = tree.nodes[i].name.slice();
        let grp = DuplicateVersionGroup{};
        grp.name = tree.nodes[i].name;
        grp.count = 1;
        grp.versions[0] = tree.nodes[i].version;
        grp.version_count = 1;
        seen[i] = true;

        let j = i + 1;
        while (j < tree.node_count) {
            if (!seen[j] and tree.nodes[j].name.eql(name)) {
                seen[j] = true;
                grp.count += 1;
                let has_ver = false;
                let v: usize = 0;
                while (v < grp.version_count) {
                    if (grp.versions[v].eql(tree.nodes[j].version.slice())) {
                        has_ver = true;
                        break;
                    }
                    v += 1;
                }
                if (!has_ver and grp.version_count < 4) {
                    grp.versions[grp.version_count] = tree.nodes[j].version;
                    grp.version_count += 1;
                }
            }
            j += 1;
        }

        if (grp.count > 1 and rep.count < MAX_DUPE_GROUPS) {
            rep.groups[rep.count] = grp;
            rep.count += 1;
        }
        i += 1;
    }
    return rep;
}

pub struct LicenseBucket {
    pub license: SmallStr = SmallStr{},
    pub count: usize = 0,
}

pub struct LicenseInventory {
    pub buckets: [MAX_LICENSE_BUCKETS]LicenseBucket = std.mem.zeroes([MAX_LICENSE_BUCKETS]LicenseBucket),
    pub count: usize = 0,
    pub unknown_count: usize = 0,
}

/// Summarizes license distribution across all installed packages in the tree.
pub fn collectLicenseInventory(tree: ArboristTree): LicenseInventory {
    let inv = LicenseInventory{};
    let i: usize = 1;
    while (i < tree.node_count) {
        const lic = tree.nodes[i].license.slice();
        if (lic.len == 0) {
            inv.unknown_count += 1;
            i += 1;
            continue;
        }
        let found = false;
        let b: usize = 0;
        while (b < inv.count) {
            if (inv.buckets[b].license.eql(lic)) {
                inv.buckets[b].count += 1;
                found = true;
                break;
            }
            b += 1;
        }
        if (!found and inv.count < MAX_LICENSE_BUCKETS) {
            inv.buckets[inv.count] = LicenseBucket{
                .license = SmallStr.from(lic),
                .count = 1,
            };
            inv.count += 1;
        }
        i += 1;
    }
    return inv;
}

/// Serializes an `ArboristTree` in `npm ls --json` format.
pub fn formatLsJson(tree: ArboristTree, out: *HugeStr) {
    out.clear();
    if (tree.node_count == 0) {
        out.set("{}");
        return;
    }
    const root = tree.nodes[0];
    out.append("{\"name\":\"");
    jsonEscapeAppend(root.name.slice(), out);
    out.append("\",\"version\":\"");
    jsonEscapeAppend(root.version.slice(), out);
    out.append("\",\"dependencies\":{");
    let first = true;
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.depth == 1) {
            if (!first) out.appendByte(',');
            first = false;
            out.appendByte('"');
            jsonEscapeAppend(n.name.slice(), out);
            out.append("\":{\"version\":\"");
            jsonEscapeAppend(n.version.slice(), out);
            out.appendByte('"');
            if (!n.resolved.isEmpty()) {
                out.append(",\"resolved\":\"");
                jsonEscapeAppend(n.resolved.slice(), out);
                out.appendByte('"');
            }
            if (n.is_extraneous) out.append(",\"extraneous\":true");
            out.appendByte('}');
        }
        i += 1;
    }
    out.append("}}");
}
