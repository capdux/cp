// Git fsck-style structural object validation for loose objects, trees, commits, and tags (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind, ObjectError, ObjectErrorKind, decodeLooseHeader, computeObjectId } from "./kind.cp";
import { EntryMode, TreeRefIter, compareTreeEntryNames } from "./tree.cp";
import { CommitRefIter, CommitTokenKind } from "./commit.cp";
import { TagRefIter, TagTokenKind } from "./tag.cp";

/// Severity of an fsck validation finding.
pub enum ValidationSeverity {
    Ok,
    Warning,
    Error,
}

/// Result of validating a Git object's binary structure and invariants.
pub struct ValidationReport {
    pub severity: ValidationSeverity,
    pub code: []const u8,
    pub detail: []const u8,

    pub static fn passed(): ValidationReport {
        return ValidationReport{ severity: ValidationSeverity.Ok, code: "ok", detail: "" };
    }

    pub static fn warn(code: []const u8, detail: []const u8): ValidationReport {
        return ValidationReport{ severity: ValidationSeverity.Warning, code: code, detail: detail };
    }

    pub static fn err(code: []const u8, detail: []const u8): ValidationReport {
        return ValidationReport{ severity: ValidationSeverity.Error, code: code, detail: detail };
    }

    pub fn isOk(): bool {
        return _.severity == ValidationSeverity.Ok;
    }

    pub fn isErr(): bool {
        return _.severity == ValidationSeverity.Error;
    }
}

/// Validate raw binary Git tree bytes for malformed entries, illegal filenames,
/// duplicate names, and non-canonical Git tree sort order.
pub fn validateTreeBytes(data: []const u8, hash_kind: HashKind): ValidationReport {
    let it = TreeRefIter.fromBytes(data, hash_kind);
    let has_prev = false;
    let prev_name: []const u8 = "";
    let prev_is_tree = false;

    while (item := it.next()) {
        if (!item.ok) {
            return ValidationReport.err("badTreeEntry", item.err.detail);
        }
        const e = item.entry;
        if (e.filename.len == 0) {
            return ValidationReport.err("emptyName", "tree entry has empty filename");
        }
        if (std.mem.eql(u8, e.filename, ".") || std.mem.eql(u8, e.filename, "..") || std.mem.eql(u8, e.filename, ".git")) {
            return ValidationReport.err("badName", "disallowed special filename in tree");
        }
        if (std.mem.indexOfScalar(u8, e.filename, '/') != null) {
            return ValidationReport.err("fullPathname", "tree entry filename contains slash");
        }
        if (e.oid.isNull()) {
            return ValidationReport.err("nullSha1", "tree entry points to null OID");
        }
        if (has_prev) {
            if (std.mem.eql(u8, prev_name, e.filename)) {
                return ValidationReport.err("duplicateEntries", "duplicate filename in tree");
            }
            const cmp = compareTreeEntryNames(prev_name, prev_is_tree, e.filename, e.mode.isTree());
            if (cmp >= 0) {
                return ValidationReport.err("treeNotSorted", "tree entries are not in canonical Git order");
            }
        }
        has_prev = true;
        prev_name = e.filename;
        prev_is_tree = e.mode.isTree();
    }
    return ValidationReport.passed();
}

/// Validate raw Git commit bytes for required headers (`tree`, `author`, `committer`)
/// and valid hex hashes and actor signatures.
pub fn validateCommitBytes(data: []const u8): ValidationReport {
    let it = CommitRefIter.fromBytes(data);
    let has_tree = false;
    let has_author = false;
    let has_committer = false;
    let seen_nul = std.mem.indexOfScalar(u8, data, 0) != null;
    if (seen_nul) {
        return ValidationReport.err("nulInCommit", "NUL byte found in commit object");
    }

    while (tok := it.next()) {
        if (!tok.ok) {
            return ValidationReport.err("badCommit", tok.err.detail);
        }
        if (tok.kind == CommitTokenKind.Tree) {
            if (tok.oid.isNull()) return ValidationReport.err("nullTree", "commit tree OID is null");
            has_tree = true;
        } else if (tok.kind == CommitTokenKind.Parent) {
            if (tok.oid.isNull()) return ValidationReport.err("nullParent", "commit parent OID is null");
        } else if (tok.kind == CommitTokenKind.Author) {
            has_author = true;
        } else if (tok.kind == CommitTokenKind.Committer) {
            has_committer = true;
        }
    }
    if (!has_tree) return ValidationReport.err("missingTree", "commit missing tree header");
    if (!has_author) return ValidationReport.err("missingAuthor", "commit missing author header");
    if (!has_committer) return ValidationReport.err("missingCommitter", "commit missing committer header");
    return ValidationReport.passed();
}

/// Validate raw Git annotated tag bytes for required headers (`object`, `type`, `tag`).
pub fn validateTagBytes(data: []const u8): ValidationReport {
    if (std.mem.indexOfScalar(u8, data, 0) != null) {
        return ValidationReport.err("nulInTag", "NUL byte found in tag object");
    }
    let it = TagRefIter.fromBytes(data);
    let has_target = false;
    let has_type = false;
    let has_name = false;

    while (tok := it.next()) {
        if (!tok.ok) {
            return ValidationReport.err("badTag", tok.err.detail);
        }
        if (tok.kind == TagTokenKind.Target) {
            if (tok.oid.isNull()) return ValidationReport.err("nullTarget", "tag target OID is null");
            has_target = true;
        } else if (tok.kind == TagTokenKind.TargetKind) {
            has_type = true;
        } else if (tok.kind == TagTokenKind.Name) {
            if (tok.value.len == 0) return ValidationReport.err("badTagName", "empty tag name");
            has_name = true;
        }
    }
    if (!has_target) return ValidationReport.err("missingObject", "tag missing object header");
    if (!has_type) return ValidationReport.err("missingType", "tag missing type header");
    if (!has_name) return ValidationReport.err("missingTag", "tag missing tag name header");
    return ValidationReport.passed();
}

/// Validate a complete loose Git object buffer (`"<kind> <size>\0<payload>"`), verifying both
/// the declared byte length, optional expected `ObjectId`, and kind-specific structural invariants.
pub fn validateLooseObject(loose_bytes: []const u8, hash_kind: HashKind, expected_oid: ObjectId?): ValidationReport {
    const hdr = decodeLooseHeader(loose_bytes);
    if (!hdr.ok) {
        return ValidationReport.err("badHeader", hdr.err.detail);
    }
    const payload = loose_bytes[hdr.header_len..loose_bytes.len];
    if (@as(u64, @intCast(payload.len)) != hdr.size) {
        return ValidationReport.err("sizeMismatch", "loose object payload length does not match header size");
    }
    if (exp := expected_oid) {
        const actual = computeObjectId(hash_kind, hdr.kind, payload);
        if (!actual.eql(exp)) {
            return ValidationReport.err("hashMismatch", "computed object hash does not match expected OID");
        }
    }
    if (hdr.kind == ObjectKind.Tree) {
        return validateTreeBytes(payload, hash_kind);
    }
    if (hdr.kind == ObjectKind.Commit) {
        return validateCommitBytes(payload);
    }
    if (hdr.kind == ObjectKind.Tag) {
        return validateTagBytes(payload);
    }
    return ValidationReport.passed();
}
