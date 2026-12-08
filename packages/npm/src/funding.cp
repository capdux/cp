// Funding metadata classification, deduplication, and tree rendering for `npm fund`.
// Ported from npm@12.2.3 (lib/commands/fund.js, libnpmfund).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    startsWithIgnoreCase,
    indexOfIgnoreCase,
} from "./types.cp";
import { ArboristTree } from "./arborist.cp";
import { jsonEscapeAppend } from "./utils.cp";

pub const MAX_FUNDING_GROUPS: usize = 32;
pub const MAX_PACKAGES_PER_FUNDING: usize = 16;

pub enum FundingProvider {
    github_sponsors,
    open_collective,
    patreon,
    tidelift,
    ko_fi,
    liberapay,
    polar,
    individual,
    other,
}

pub fn fundingProviderName(p: FundingProvider): []const u8 {
    return switch (p) {
        .github_sponsors => "github",
        .open_collective => "opencollective",
        .patreon => "patreon",
        .tidelift => "tidelift",
        .ko_fi => "ko-fi",
        .liberapay => "liberapay",
        .polar => "polar",
        .individual => "individual",
        .other => "other",
    };
}

/// Classifies a funding URL into its canonical provider type.
pub fn classifyFundingUrl(url: []const u8): FundingProvider {
    if (indexOfIgnoreCase(url, "github.com/sponsors") != null) return .github_sponsors;
    if (indexOfIgnoreCase(url, "opencollective.com") != null) return .open_collective;
    if (indexOfIgnoreCase(url, "patreon.com") != null) return .patreon;
    if (indexOfIgnoreCase(url, "tidelift.com") != null) return .tidelift;
    if (indexOfIgnoreCase(url, "ko-fi.com") != null) return .ko_fi;
    if (indexOfIgnoreCase(url, "liberapay.com") != null) return .liberapay;
    if (indexOfIgnoreCase(url, "polar.sh") != null) return .polar;
    if (startsWithIgnoreCase(url, "https://") or startsWithIgnoreCase(url, "http://")) return .individual;
    return .other;
}

/// Validates that a funding URL uses an allowed web scheme (http/https) and is non-empty.
pub fn isValidFundingUrl(url: []const u8): bool {
    if (url.len < 10) return false;
    return startsWithIgnoreCase(url, "https://") or startsWithIgnoreCase(url, "http://");
}

pub struct FundingGroup {
    pub url: LongStr = LongStr{},
    pub provider: FundingProvider = .other,
    pub packages: [MAX_PACKAGES_PER_FUNDING]MedStr = std.mem.zeroes([MAX_PACKAGES_PER_FUNDING]MedStr),
    pub package_count: usize = 0,

    pub fn addPackage(*_, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.package_count) {
            if (_.packages[i].eql(name)) return true;
            i += 1;
        }
        if (_.package_count >= MAX_PACKAGES_PER_FUNDING) return false;
        _.packages[_.package_count] = MedStr.from(name);
        _.package_count += 1;
        return true;
    }
}

pub struct FundingReport {
    pub root_name: MedStr = MedStr{},
    pub root_version: SmallStr = SmallStr{},
    pub groups: [MAX_FUNDING_GROUPS]FundingGroup = std.mem.zeroes([MAX_FUNDING_GROUPS]FundingGroup),
    pub group_count: usize = 0,
    pub total_funded_packages: usize = 0,

    pub fn addFunding(*_, url: []const u8, pkg_name: []const u8): bool {
        if (!isValidFundingUrl(url)) return false;
        _.total_funded_packages += 1;
        let i: usize = 0;
        while (i < _.group_count) {
            if (_.groups[i].url.eql(url)) {
                return _.groups[i].addPackage(pkg_name);
            }
            i += 1;
        }
        if (_.group_count >= MAX_FUNDING_GROUPS) return false;
        let g = FundingGroup{};
        g.url.set(url);
        g.provider = classifyFundingUrl(url);
        * = g.addPackage(pkg_name);
        _.groups[_.group_count] = g;
        _.group_count += 1;
        return true;
    }
}

/// Collects and deduplicates all funding URLs across an `ArboristTree` (mirrors `npm fund`).
pub fn collectFundingReport(tree: ArboristTree): FundingReport {
    let rep = FundingReport{};
    if (tree.node_count > 0) {
        rep.root_name = tree.nodes[0].name;
        rep.root_version = tree.nodes[0].version;
    }
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (!n.funding_url.isEmpty()) {
            * = rep.addFunding(n.funding_url.slice(), n.name.slice());
        }
        i += 1;
    }
    return rep;
}

/// Renders a deduplicated `FundingReport` as an npm-style tree.
pub fn formatFundingReportTree(rep: FundingReport, out: *HugeStr) {
    out.clear();
    out.append(rep.root_name.slice());
    if (!rep.root_version.isEmpty()) {
        out.appendByte('@');
        out.append(rep.root_version.slice());
    }
    if (rep.group_count == 0) {
        out.append("\n└── (no funding info)");
        return;
    }

    let i: usize = 0;
    while (i < rep.group_count) {
        const g = rep.groups[i];
        const is_last = (i + 1 == rep.group_count);
        out.append(if (is_last) "\n└── " else "\n├── ");
        out.append(g.url.slice());
        out.append(" (");
        out.append(fundingProviderName(g.provider));
        out.append(")\n");
        out.append(if (is_last) "    └── " else "│   └── ");
        let p: usize = 0;
        while (p < g.package_count) {
            if (p > 0) out.append(", ");
            out.append(g.packages[p].slice());
            p += 1;
        }
        i += 1;
    }
}

/// Renders a `FundingReport` as JSON (`npm fund --json`).
pub fn formatFundingReportJson(rep: FundingReport, out: *HugeStr) {
    out.clear();
    out.append("{\"name\":\"");
    jsonEscapeAppend(rep.root_name.slice(), out);
    out.append("\",\"version\":\"");
    jsonEscapeAppend(rep.root_version.slice(), out);
    out.append("\",\"length\":");
    out.appendU64(rep.total_funded_packages);
    out.append(",\"funding\":[");
    let i: usize = 0;
    while (i < rep.group_count) {
        if (i > 0) out.appendByte(',');
        const g = rep.groups[i];
        out.append("{\"type\":\"");
        out.append(fundingProviderName(g.provider));
        out.append("\",\"url\":\"");
        jsonEscapeAppend(g.url.slice(), out);
        out.append("\",\"packages\":[");
        let p: usize = 0;
        while (p < g.package_count) {
            if (p > 0) out.appendByte(',');
            out.appendByte('"');
            jsonEscapeAppend(g.packages[p].slice(), out);
            out.appendByte('"');
            p += 1;
        }
        out.append("]}");
        i += 1;
    }
    out.append("]}");
}
