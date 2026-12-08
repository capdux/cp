// CycloneDX 1.5 and SPDX 2.3 Software Bill of Materials (SBOM) generation.
// Ported from npm@12.2.3 (lib/commands/sbom.js, lib/utils/sbom-cyclonedx.js, lib/utils/sbom-spdx.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    NPM_VERSION,
    eqlIgnoreCase,
} from "./types.cp";
import { ArboristTree, ArboristNode } from "./arborist.cp";
import { toPurl } from "./spec.cp";
import { parseSri, HashAlgo } from "./registry.cp";

pub const CYCLONEDX_SCHEMA: []const u8 = "http://cyclonedx.org/schema/bom-1.5.schema.json";
pub const CYCLONEDX_FORMAT: []const u8 = "CycloneDX";
pub const CYCLONEDX_SPEC_VERSION: []const u8 = "1.5";
pub const SPDX_VERSION: []const u8 = "SPDX-2.3";
pub const SPDX_DATA_LICENSE: []const u8 = "CC0-1.0";

pub enum SbomFormat {
    cyclonedx,
    spdx,
}

pub fn parseSbomFormat(s: []const u8): SbomFormat? {
    if (eqlIgnoreCase(s, "cyclonedx")) return .cyclonedx;
    if (eqlIgnoreCase(s, "spdx")) return .spdx;
    return null;
}

pub fn sbomFormatName(f: SbomFormat): []const u8 {
    return switch (f) {
        .cyclonedx => "cyclonedx",
        .spdx => "spdx",
    };
}

pub enum SbomPackageType {
    library,
    application,
    framework,
    device,
    file,
    container,
    firmware,
    operating_system,
}

pub fn parseSbomPackageType(s: []const u8): SbomPackageType? {
    if (std.mem.eql(u8, s, "library")) return .library;
    if (std.mem.eql(u8, s, "application")) return .application;
    if (std.mem.eql(u8, s, "framework")) return .framework;
    if (std.mem.eql(u8, s, "device")) return .device;
    if (std.mem.eql(u8, s, "file")) return .file;
    if (std.mem.eql(u8, s, "container")) return .container;
    if (std.mem.eql(u8, s, "firmware")) return .firmware;
    if (std.mem.eql(u8, s, "operating-system")) return .operating_system;
    return null;
}

pub fn sbomPackageTypeName(t: SbomPackageType): []const u8 {
    return switch (t) {
        .library => "library",
        .application => "application",
        .framework => "framework",
        .device => "device",
        .file => "file",
        .container => "container",
        .firmware => "firmware",
        .operating_system => "operating-system",
    };
}

pub fn mapHashAlgoToCycloneDx(algo: HashAlgo): []const u8 {
    return switch (algo) {
        .sha1 => "SHA-1",
        .sha256 => "SHA-256",
        .sha384 => "SHA-384",
        .sha512 => "SHA-512",
        .unknown => "SHA-512",
    };
}

pub fn mapHashAlgoToSpdx(algo: HashAlgo): []const u8 {
    return switch (algo) {
        .sha1 => "SHA1",
        .sha256 => "SHA256",
        .sha384 => "SHA384",
        .sha512 => "SHA512",
        .unknown => "SHA512",
    };
}

/// Checks if a license string is a recognized common SPDX license identifier or compound expression.
pub fn isCommonSpdxLicense(lic: []const u8): bool {
    if (lic.len == 0) return false;
    const known: [18][]const u8 = .{
        "MIT",           "ISC",           "Apache-2.0",   "BSD-2-Clause",
        "BSD-3-Clause",  "GPL-2.0-only",  "GPL-3.0-only", "LGPL-2.1-only",
        "LGPL-3.0-only", "MPL-2.0",       "Artistic-2.0", "Unlicense",
        "0BSD",          "CC0-1.0",       "CC-BY-4.0",    "WTFPL",
        "Zlib",          "BlueOak-1.0.0",
    };
    let i: usize = 0;
    while (i < known.len) {
        if (std.mem.eql(u8, known[i], lic)) return true;
        i += 1;
    }
    if (std.mem.indexOf(u8, lic, " OR ") != null or std.mem.indexOf(u8, lic, " AND ") != null) {
        return true;
    }
    return false;
}

pub struct SbomComponent {
    pub bom_ref: LongStr = LongStr{},
    pub name: MedStr = MedStr{},
    pub version: SmallStr = SmallStr{},
    pub purl: LongStr = LongStr{},
    pub license: SmallStr = SmallStr{},
    pub hash_algo: TinyStr = TinyStr{},
    pub hash_value: MedStr = MedStr{},
    pub resolved: LongStr = LongStr{},
    pub is_dev: bool = false,
    pub is_optional: bool = false,
    pub is_bundled: bool = false,
    pub is_private: bool = false,
}

pub struct SbomDocument {
    pub format: SbomFormat = .cyclonedx,
    pub package_type: SbomPackageType = .library,
    pub root: SbomComponent = SbomComponent{},
    pub components: [64]SbomComponent = std.mem.zeroes([64]SbomComponent),
    pub component_count: usize = 0,
    pub package_lock_only: bool = false,
}

fn nodeToSbomComponent(node: ArboristNode, format: SbomFormat): SbomComponent {
    let comp = SbomComponent{};
    comp.name = node.name;
    comp.version = node.version;
    comp.license = node.license;
    comp.resolved = node.resolved;
    comp.is_dev = node.is_dev;
    comp.is_optional = node.is_optional;
    comp.is_bundled = node.is_bundled;
    comp.is_private = node.is_private;
    toPurl(node.name.slice(), node.version.slice(), &comp.purl);

    if (format == .cyclonedx) {
        comp.bom_ref.set(node.name.slice());
        comp.bom_ref.appendByte('@');
        comp.bom_ref.append(node.version.slice());
    } else {
        comp.bom_ref.set("SPDXRef-Package-");
        appendSpdxSafe(node.name.slice(), &comp.bom_ref);
        comp.bom_ref.appendByte('-');
        appendSpdxSafe(node.version.slice(), &comp.bom_ref);
    }

    if (!node.integrity.isEmpty()) {
        const sri = parseSri(node.integrity.slice());
        if (sri.valid) {
            comp.hash_algo.set(if (format == .cyclonedx) mapHashAlgoToCycloneDx(sri.algo) else mapHashAlgoToSpdx(sri.algo));
            comp.hash_value = sri.digest;
        }
    }
    return comp;
}

fn appendSpdxSafe(s: []const u8, out: *LongStr) {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or
            (c >= '0' and c <= '9') or c == '.' or c == '-';
        out.appendByte(if (ok) c else '-');
        i += 1;
    }
}

/// Generates an `SbomDocument` from an `ArboristTree`.
pub fn generateSbom(tree: ArboristTree, format: SbomFormat, pkg_type: SbomPackageType, lock_only: bool): SbomDocument {
    let doc = SbomDocument{};
    doc.format = format;
    doc.package_type = pkg_type;
    doc.package_lock_only = lock_only;
    if (tree.node_count == 0) return doc;

    doc.root = nodeToSbomComponent(tree.nodes[0], format);
    let i: usize = 1;
    while (i < tree.node_count and doc.component_count < 64) {
        const n = tree.nodes[i];
        if (!n.is_link) {
            doc.components[doc.component_count] = nodeToSbomComponent(n, format);
            doc.component_count += 1;
        }
        i += 1;
    }
    return doc;
}

/// Renders an `SbomDocument` as CycloneDX 1.5 JSON.
pub fn formatCycloneDxJson(doc: SbomDocument, out: *HugeStr) {
    out.clear();
    out.append("{\"$schema\":\"");
    out.append(CYCLONEDX_SCHEMA);
    out.append("\",\"bomFormat\":\"");
    out.append(CYCLONEDX_FORMAT);
    out.append("\",\"specVersion\":\"");
    out.append(CYCLONEDX_SPEC_VERSION);
    out.append("\",\"version\":1,\"metadata\":{\"tools\":[{\"vendor\":\"npm\",\"name\":\"cli\",\"version\":\"");
    out.append(NPM_VERSION);
    out.append("\"}],\"component\":{\"type\":\"");
    out.append(sbomPackageTypeName(doc.package_type));
    out.append("\",\"name\":\"");
    out.append(doc.root.name.slice());
    out.append("\",\"version\":\"");
    out.append(doc.root.version.slice());
    out.append("\",\"purl\":\"");
    out.append(doc.root.purl.slice());
    out.append("\"}},\"components\":[");
    let i: usize = 0;
    while (i < doc.component_count) {
        if (i > 0) out.appendByte(',');
        const c = doc.components[i];
        out.append("{\"type\":\"library\",\"name\":\"");
        out.append(c.name.slice());
        out.append("\",\"version\":\"");
        out.append(c.version.slice());
        out.append("\",\"purl\":\"");
        out.append(c.purl.slice());
        out.append("\"}");
        i += 1;
    }
    out.append("]}");
}

/// Renders an `SbomDocument` as SPDX 2.3 JSON.
pub fn formatSpdxJson(doc: SbomDocument, out: *HugeStr) {
    out.clear();
    out.append("{\"spdxVersion\":\"");
    out.append(SPDX_VERSION);
    out.append("\",\"dataLicense\":\"");
    out.append(SPDX_DATA_LICENSE);
    out.append("\",\"SPDXID\":\"SPDXRef-DOCUMENT\",\"name\":\"");
    out.append(doc.root.name.slice());
    out.appendByte('@');
    out.append(doc.root.version.slice());
    out.append("\",\"packages\":[");
    let i: usize = 0;
    while (i < doc.component_count) {
        if (i > 0) out.appendByte(',');
        const c = doc.components[i];
        out.append("{\"SPDXID\":\"");
        out.append(c.bom_ref.slice());
        out.append("\",\"name\":\"");
        out.append(c.name.slice());
        out.append("\",\"versionInfo\":\"");
        out.append(c.version.slice());
        out.append("\",\"licenseDeclared\":\"");
        out.append(if (c.license.isEmpty()) "NOASSERTION" else c.license.slice());
        out.append("\"}");
        i += 1;
    }
    out.append("]}");
}
