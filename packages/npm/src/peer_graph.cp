// Peer dependency graph analyzer, conflict detector, and resolution advisor.
// Ported from npm@12.2.3 (@npmcli/arborist peer-set.js, lib/utils/explain-eresolve.js).
const std = @import("std");
import {
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    DepType,
} from "./types.cp";
import { satisfies, rangesIntersect } from "./semver_util.cp";
import { ArboristTree } from "./arborist.cp";

pub const MAX_PEER_ISSUES: usize = 32;

pub enum PeerIssueKind {
    missing_peer,
    version_mismatch,
    incompatible_siblings,
}

pub fn peerIssueKindName(k: PeerIssueKind): []const u8 {
    return switch (k) {
        .missing_peer => "missing-peer",
        .version_mismatch => "version-mismatch",
        .incompatible_siblings => "incompatible-siblings",
    };
}

pub struct PeerIssue {
    pub kind: PeerIssueKind = .missing_peer,
    pub requester: MedStr = MedStr{},
    pub requester_version: SmallStr = SmallStr{},
    pub peer_name: MedStr = MedStr{},
    pub required_range: SmallStr = SmallStr{},
    pub found_version: SmallStr = SmallStr{},
    pub is_optional: bool = false,
}

pub struct PeerAnalysisReport {
    pub issues: [MAX_PEER_ISSUES]PeerIssue = std.mem.zeroes([MAX_PEER_ISSUES]PeerIssue),
    pub count: usize = 0,
    pub fatal_count: usize = 0,
    pub optional_missing_count: usize = 0,

    pub fn addIssue(*_, iss: PeerIssue) {
        if (iss.is_optional and iss.kind == .missing_peer) {
            _.optional_missing_count += 1;
        } else {
            _.fatal_count += 1;
        }
        if (_.count < MAX_PEER_ISSUES) {
            _.issues[_.count] = iss;
            _.count += 1;
        }
    }

    pub fn isHealthy(): bool {
        return _.fatal_count == 0;
    }
}

/// Analyzes all peer and peerOptional edges in an `ArboristTree` for missing peers,
/// version mismatches, and mutually incompatible sibling peer requirements.
pub fn analyzePeerDependencies(tree: ArboristTree): PeerAnalysisReport {
    let rep = PeerAnalysisReport{};

    let e: usize = 0;
    while (e < tree.edge_count) {
        const edge = tree.edges[e];
        if (edge.dep_type != .peer and edge.dep_type != .peer_optional) {
            e += 1;
            continue;
        }
        const is_opt = (edge.dep_type == .peer_optional);
        const src = if (edge.source_id < tree.node_count) tree.nodes[edge.source_id] else tree.nodes[0];

        if (edge.target_id < 0 or @as(usize, @intCast(edge.target_id)) >= tree.node_count) {
            let iss = PeerIssue{};
            iss.kind = .missing_peer;
            iss.requester = src.name;
            iss.requester_version = src.version;
            iss.peer_name = edge.name;
            iss.required_range = edge.spec;
            iss.is_optional = is_opt;
            rep.addIssue(iss);
        } else {
            const target = tree.nodes[@as(usize, @intCast(edge.target_id))];
            if (!edge.spec.isEmpty() and !edge.spec.eql("*") and !satisfies(target.version.slice(), edge.spec.slice())) {
                let iss = PeerIssue{};
                iss.kind = .version_mismatch;
                iss.requester = src.name;
                iss.requester_version = src.version;
                iss.peer_name = edge.name;
                iss.required_range = edge.spec;
                iss.found_version = target.version;
                iss.is_optional = is_opt;
                rep.addIssue(iss);
            }
        }

        // Check pairwise compatibility with other peer edges targeting the same peer_name
        let e2 = e + 1;
        while (e2 < tree.edge_count) {
            const other = tree.edges[e2];
            if ((other.dep_type == .peer or other.dep_type == .peer_optional) and
                other.name.eql(edge.name.slice()) and
                !edge.spec.isEmpty() and !other.spec.isEmpty())
            {
                if (!rangesIntersect(edge.spec.slice(), other.spec.slice())) {
                    let iss = PeerIssue{};
                    iss.kind = .incompatible_siblings;
                    iss.requester = src.name;
                    iss.requester_version = src.version;
                    iss.peer_name = edge.name;
                    iss.required_range = edge.spec;
                    iss.found_version = other.spec;
                    iss.is_optional = is_opt and (other.dep_type == .peer_optional);
                    rep.addIssue(iss);
                }
            }
            e2 += 1;
        }
        e += 1;
    }

    return rep;
}

/// Formats a `PeerAnalysisReport` into actionable CLI diagnostics.
pub fn formatPeerAnalysisReport(rep: PeerAnalysisReport, out: *HugeStr) {
    out.clear();
    if (rep.count == 0) {
        out.set("All peer dependencies are satisfied.");
        return;
    }
    let i: usize = 0;
    while (i < rep.count) {
        if (i > 0) out.appendByte('\n');
        const iss = rep.issues[i];
        out.append("[");
        out.append(peerIssueKindName(iss.kind));
        out.append("] ");
        out.append(iss.requester.slice());
        out.appendByte('@');
        out.append(iss.requester_version.slice());
        out.append(" requires peer ");
        out.append(iss.peer_name.slice());
        out.append("@\"");
        out.append(iss.required_range.slice());
        out.appendByte('"');
        if (!iss.found_version.isEmpty()) {
            out.append(" (found ");
            out.append(iss.found_version.slice());
            out.appendByte(')');
        }
        i += 1;
    }
}
