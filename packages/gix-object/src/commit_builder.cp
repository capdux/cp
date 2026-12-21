// Fluent builders for Commit, Tag, and Tree objects (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { SignatureRef } from "gix-actor";
import { ObjList } from "./list.cp";
import { ObjectKind, ObjectError, ObjectErrorKind } from "./kind.cp";
import { EntryMode, Tree } from "./tree.cp";
import { Commit } from "./commit.cp";
import { Tag } from "./tag.cp";
import { MemoryObjectStore } from "./find.cp";

/// Fluent builder for constructing and storing Git `Commit` objects.
pub struct CommitBuilder {
    pub allocator: std.mem.Allocator,
    pub tree: ObjectId,
    pub parents: ObjList<ObjectId>,
    pub author: SignatureRef,
    pub committer: SignatureRef,
    pub encoding: ([]const u8)?,
    pub message_raw: []const u8,
    pub extra_names: ObjList<[]const u8>,
    pub extra_values: ObjList<[]const u8>,

    pub static fn new(allocator: std.mem.Allocator, tree: ObjectId, author: SignatureRef): CommitBuilder {
        return CommitBuilder{
            allocator: allocator,
            tree: tree,
            parents: ObjList<ObjectId>.new(),
            author: author,
            committer: author,
            encoding: null,
            message_raw: "",
            extra_names: ObjList<[]const u8>.new(),
            extra_values: ObjList<[]const u8>.new(),
        };
    }

    pub fn deinit(*_) {
        _.parents.deinit();
        _.extra_names.deinit();
        _.extra_values.deinit();
    }

    pub fn addParent(*_, parent: ObjectId) {
        _.parents.push(parent);
    }

    pub fn setCommitter(*_, committer: SignatureRef) {
        _.committer = committer;
    }

    pub fn setEncoding(*_, enc: []const u8) {
        _.encoding = enc;
    }

    pub fn setMessage(*_, msg: []const u8) {
        _.message_raw = msg;
    }

    pub fn addExtraHeader(*_, name: []const u8, value: []const u8) {
        _.extra_names.push(name);
        _.extra_values.push(value);
    }

    /// Build an owned `Commit` from the configured fields.
    pub fn build(): !Commit {
        let c = try Commit.create(_.allocator, _.tree, _.author, _.committer, _.message_raw);
        errdefer c.deinit();
        let i: usize = 0;
        while (i < _.parents.len) {
            c.addParent(_.parents.ptr[i]);
            i += 1;
        }
        if (enc := _.encoding) {
            c.encoding = try unsafe { _.allocator.dupe(u8, enc) };
        }
        let h: usize = 0;
        while (h < _.extra_names.len) {
            try c.addExtraHeader(_.extra_names.ptr[h], _.extra_values.ptr[h]);
            h += 1;
        }
        return c;
    }

    /// Serialize and store this commit into `store`, returning its computed `ObjectId`.
    pub fn writeToStore(store: *MemoryObjectStore): !ObjectId {
        let c = try _.build();
        defer c.deinit();
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = c.writeTo(&buf);
        return try store.putCommit(buf.asSlice());
    }
}

/// Fluent builder for constructing and storing Git annotated `Tag` objects.
pub struct TagBuilder {
    pub allocator: std.mem.Allocator,
    pub target: ObjectId,
    pub target_kind: ObjectKind,
    pub name: []const u8,
    pub tagger: SignatureRef?,
    pub message_text: []const u8,
    pub pgp_signature: ([]const u8)?,

    pub static fn new(allocator: std.mem.Allocator, target: ObjectId, target_kind: ObjectKind, name: []const u8): TagBuilder {
        return TagBuilder{
            allocator: allocator,
            target: target,
            target_kind: target_kind,
            name: name,
            tagger: null,
            message_text: "",
            pgp_signature: null,
        };
    }

    pub fn setTagger(*_, tagger: SignatureRef) {
        _.tagger = tagger;
    }

    pub fn setMessage(*_, msg: []const u8) {
        _.message_text = msg;
    }

    pub fn setSignature(*_, sig: []const u8) {
        _.pgp_signature = sig;
    }

    pub fn build(): !Tag {
        return try Tag.create(
            _.allocator,
            _.target,
            _.target_kind,
            _.name,
            _.tagger,
            _.message_text,
            _.pgp_signature,
        );
    }

    pub fn writeToStore(store: *MemoryObjectStore): !ObjectId {
        let t = try _.build();
        defer t.deinit();
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = t.writeTo(&buf);
        return try store.putTag(buf.asSlice());
    }
}

/// Fluent builder for constructing canonically sorted Git `Tree` objects.
pub struct TreeBuilder {
    pub allocator: std.mem.Allocator,
    pub tree: Tree,

    pub static fn new(allocator: std.mem.Allocator): TreeBuilder {
        return TreeBuilder{
            allocator: allocator,
            tree: Tree.empty(allocator),
        };
    }

    pub fn deinit(*_) {
        _.tree.deinit();
    }

    pub fn addBlob(*_, filename: []const u8, oid: ObjectId): !void {
        try _.tree.addEntry(EntryMode.blob(), filename, oid);
    }

    pub fn addExecutable(*_, filename: []const u8, oid: ObjectId): !void {
        try _.tree.addEntry(EntryMode.blobExecutable(), filename, oid);
    }

    pub fn addSubtree(*_, filename: []const u8, oid: ObjectId): !void {
        try _.tree.addEntry(EntryMode.tree(), filename, oid);
    }

    pub fn addLink(*_, filename: []const u8, oid: ObjectId): !void {
        try _.tree.addEntry(EntryMode.link(), filename, oid);
    }

    pub fn addSubmodule(*_, filename: []const u8, oid: ObjectId): !void {
        try _.tree.addEntry(EntryMode.commit(), filename, oid);
    }

    /// Sort entries in canonical Git order, serialize, and store into `store`.
    pub fn writeToStore(*_, store: *MemoryObjectStore): !ObjectId {
        _.tree.sortEntries();
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        _.tree.writeTo(&buf);
        return try store.putTree(buf.asSlice());
    }
}
