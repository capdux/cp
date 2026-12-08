// Commit extra headers utilities and fast CommitRefIter accessors (crates.io/gix-object@0.67.0)
const std = @import("std");
import { ObjectId } from "gix-hash";
import { SignatureRef } from "gix-actor";
import { ObjList } from "./list.cp";
import { unfoldHeaderValue } from "./parse.cp";
import { ExtraHeaderRef, CommitTokenKind, CommitRefIter, CommitRef } from "./commit.cp";

pub const HEADER_GPGSIG: []const u8 = "gpgsig";
pub const HEADER_GPGSIG_SHA256: []const u8 = "gpgsig-sha256";
pub const HEADER_MERGETAG: []const u8 = "mergetag";
pub const HEADER_CHANGE_ID: []const u8 = "change-id";

/// Structured view over a commit's extra headers (mirrors `gix_object::commit::ref_iter::ExtraHeaders`).
pub struct ExtraHeadersView {
    pub headers: []const ExtraHeaderRef,

    pub static fn fromSlice(headers: []const ExtraHeaderRef): ExtraHeadersView {
        return ExtraHeadersView{ headers: headers };
    }

    pub static fn fromCommit(commit: *const CommitRef): ExtraHeadersView {
        return ExtraHeadersView{ headers: commit.extra_headers.asSlice() };
    }

    pub fn len(): usize {
        return _.headers.len;
    }

    pub fn isEmpty(): bool {
        return _.headers.len == 0;
    }

    /// Find the first extra header matching `name`.
    pub fn find(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.headers.len) {
            if (std.mem.eql(u8, _.headers[i].name, name)) {
                return _.headers[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Find the index of the first extra header matching `name`.
    pub fn findPos(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.headers.len) {
            if (std.mem.eql(u8, _.headers[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Collect all extra header values matching `name` into `out`.
    pub fn findAll(name: []const u8, out: *ObjList<[]const u8>): usize {
        out.clear();
        let i: usize = 0;
        while (i < _.headers.len) {
            if (std.mem.eql(u8, _.headers[i].name, name)) {
                out.push(_.headers[i].value);
            }
            i += 1;
        }
        return out.len;
    }

    /// Return true if any extra header has `name`.
    pub fn has(name: []const u8): bool {
        return _.findPos(name) != null;
    }

    /// Extract and unfold the `gpgsig` (or `gpgsig-sha256`) signature into `out`.
    pub fn pgpSignature(out: *ObjList<u8>): bool {
        if (raw := _.find(HEADER_GPGSIG)) {
            unfoldHeaderValue(raw, out);
            return true;
        }
        if (raw2 := _.find(HEADER_GPGSIG_SHA256)) {
            unfoldHeaderValue(raw2, out);
            return true;
        }
        return false;
    }

    /// Return the `change-id` header value if present (Jujutsu/Gerrit convention).
    pub fn changeId(): ([]const u8)? {
        return _.find(HEADER_CHANGE_ID);
    }

    /// Count `mergetag` headers attached to this commit.
    pub fn mergetagCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.headers.len) {
            if (std.mem.eql(u8, _.headers[i].name, HEADER_MERGETAG)) count += 1;
            i += 1;
        }
        return count;
    }
}

/// Fast zero-copy commit metadata summary extracted via `CommitRefIter` without building a `CommitRef`.
pub struct CommitFastSummary {
    pub ok: bool,
    pub tree: ObjectId,
    pub parent_count: usize,
    pub first_parent: ObjectId?,
    pub author: SignatureRef,
    pub committer: SignatureRef,
    pub message_raw: []const u8,

    pub static fn extract(raw_commit: []const u8): CommitFastSummary {
        let it = CommitRefIter.fromBytes(raw_commit);
        let sum = CommitFastSummary{
            ok: false,
            tree: ObjectId.nullSha1(),
            parent_count: 0,
            first_parent: null,
            author: SignatureRef.new("", "", ""),
            committer: SignatureRef.new("", "", ""),
            message_raw: "",
        };
        let has_tree = false;
        let has_author = false;
        let has_committer = false;
        while (tok := it.next()) {
            if (!tok.ok) return sum;
            if (tok.kind == CommitTokenKind.Tree) {
                sum.tree = tok.oid;
                has_tree = true;
            } else if (tok.kind == CommitTokenKind.Parent) {
                if (sum.parent_count == 0) {
                    sum.first_parent = tok.oid;
                }
                sum.parent_count += 1;
            } else if (tok.kind == CommitTokenKind.Author) {
                sum.author = tok.sig;
                has_author = true;
            } else if (tok.kind == CommitTokenKind.Committer) {
                sum.committer = tok.sig;
                has_committer = true;
            } else if (tok.kind == CommitTokenKind.MessageBody) {
                sum.message_raw = tok.value;
            }
        }
        sum.ok = has_tree && has_author && has_committer;
        return sum;
    }

    pub fn isRootCommit(): bool {
        return _.parent_count == 0;
    }

    pub fn isMergeCommit(): bool {
        return _.parent_count > 1;
    }
}

/// Extract only the parent `ObjectId` list from raw commit bytes without parsing message/headers.
pub fn extractCommitParents(raw_commit: []const u8, out: *ObjList<ObjectId>): bool {
    out.clear();
    let it = CommitRefIter.fromBytes(raw_commit);
    while (tok := it.next()) {
        if (!tok.ok) return false;
        if (tok.kind == CommitTokenKind.Parent) {
            out.push(tok.oid);
        } else if (tok.kind == CommitTokenKind.Author) {
            return true;
        }
    }
    return true;
}

/// Extract only the raw commit message slice from raw commit bytes.
pub fn extractCommitMessage(raw_commit: []const u8): ([]const u8)? {
    let it = CommitRefIter.fromBytes(raw_commit);
    while (tok := it.next()) {
        if (!tok.ok) return null;
        if (tok.kind == CommitTokenKind.MessageBody) return tok.value;
    }
    return null;
}
