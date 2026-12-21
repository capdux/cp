// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Git Notes read/write/remove/list/copy engine and Mailmap parser/resolver.
// Ported from `src/note.rs`, `src/repository/note.rs`, and `src/repository/mailmap.rs`.

const std = @import("std");
import { exists as fsExists } from "cap:fs";
import { fsReadFileSync } from "./types.cp";
import { ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    ActorSignature,
    findObjectDetached,
    writeObjectToRepo,
} from "./object_core.cp";
import {
    Tree,
    TreeEntryMode,
    TreeEditor,
    traverseTree,
} from "./object_tree.cp";
import {
    findRefExact,
} from "./reference.cp";
import {
    Mailmap,
    MailmapEntry,
} from "./repository_core.cp";
import {
    repoFindCommit,
    repoEmptyTree,
    repoCommitTreeWithParents,
    repoDefaultNotesRef,
} from "./repository_objects.cp";
import { Snapshot } from "./config_snapshot.cp";

// ---------------------------------------------------------------------------
// Git Notes Engine (mirroring `src/note.rs`)
// ---------------------------------------------------------------------------

pub enum NoteWriteMode {
    /// Replace any existing note on the target object.
    Overwrite,
    /// Append new note text separated by a blank line.
    Concatenate,
    /// Do not modify if a note already exists.
    IgnoreIfExists,
}

pub struct NoteRecord {
    pub annotated_object_id: ObjectId,
    pub note_blob_id: ObjectId,
}

pub struct NotesListResult {
    pub notes: GixList<NoteRecord>,
    pub err: GixError,

    pub fn len() -> usize {
        return _.notes.len();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.notes.deinit(allocator);
    }
}

/// Strip `/` separators from a sharded note tree path (e.g. `"ab/cdef..."` -> `"abcdef..."`) and parse OID.
pub fn parseNotePathToOid(allocator: std.mem.Allocator, path: []const u8) -> ObjectId? {
    let buf = ByteBuf.empty();
    defer buf.deinit(allocator);
    for (ch of path) {
        if (ch == '/') continue;
        if (!buf.append(allocator, ch)) return null;
    }
    const decoded = ObjectId.fromHex(buf.slice());
    if (decoded.ok) return decoded.value;
    return null;
}

/// List all `(annotated_object_id, note_blob_id)` pairs stored under `notes_ref`.
pub fn listNotes(repo: *const Repository, notes_ref_opt: ([]const u8)?) -> NotesListResult {
    const alloc = repo.allocator;
    const notes_ref = notes_ref_opt orelse repoDefaultNotesRef(repo);
    let out = GixList<NoteRecord>.empty();

    const rec = findRefExact(repo, notes_ref) orelse {
        return NotesListResult{ notes: out, err: GixError.ok() };
    };
    const commit_oid = rec.target.tryId() orelse {
        let r2 = rec;
        r2.deinit(alloc);
        return NotesListResult{ notes: out, err: GixError.ok() };
    };
    let r2 = rec;
    r2.deinit(alloc);

    const cres = repoFindCommit(repo, commit_oid);
    if (cres.err.isErr()) return NotesListResult{ notes: out, err: cres.err };
    let c = cres.commit orelse return NotesListResult{ notes: out, err: GixError.ok() };
    const tres = c.tree();
    c.deinit();
    if (tres.err.isErr()) return NotesListResult{ notes: out, err: tres.err };
    let tree = tres.tree orelse return NotesListResult{ notes: out, err: GixError.ok() };
    defer tree.deinit();

    const trav = traverseTree(&tree, false);
    if (trav.err.isErr()) {
        let tr = trav.recorder;
        tr.deinit(alloc);
        return NotesListResult{ notes: out, err: trav.err };
    }
    let rec_list = trav.recorder;
    defer rec_list.deinit(alloc);

    for (entry of rec_list.records.slice()) {
        if (target_oid := parseNotePathToOid(alloc, entry.path)) {
            * = out.append(alloc, NoteRecord{
                annotated_object_id: target_oid,
                note_blob_id: entry.oid,
            });
        }
    }
    return NotesListResult{ notes: out, err: GixError.ok() };
}

/// Write or update a note attached to `target_id` under `notes_ref`, creating a new notes commit.
pub fn writeNote(
    repo: *Repository,
    notes_ref_opt: ([]const u8)?,
    target_id: ObjectId,
    note_message: []const u8,
    mode: NoteWriteMode,
) -> NoteCommitIdRes1 {
    const alloc = repo.allocator;
    const notes_ref = notes_ref_opt orelse repoDefaultNotesRef(repo);

    let parent_id: ObjectId? = null;
    let base_tree = repoEmptyTree(repo);
    let owns_tree = false;

    if (rec := findRefExact(repo, notes_ref)) {
        if (cid := rec.target.tryId()) {
            parent_id = cid;
            const cres = repoFindCommit(repo, cid);
            if (cres.isOk()) {
                let c = cres.commit orelse unreachable;
                const tres = c.tree();
                c.deinit();
                if (tres.isOk()) {
                    base_tree = tres.tree orelse base_tree;
                    owns_tree = true;
                }
            }
        }
        let r2 = rec;
        r2.deinit(alloc);
    }
    defer if (owns_tree) base_tree.deinit();

    let ed_res = TreeEditor.fromTree(repo, &base_tree);
    if (ed_res.err.isErr()) {
        ed_res.editor.deinit();
        return .{ commit_id: null, err: ed_res.err };
    }
    let editor = ed_res.editor;
    defer editor.deinit();

    let hex_buf: [64]u8 = undefined;
    const hex = target_id.toHexInto(&hex_buf);

    let final_bytes = dupBytes(alloc, note_message) orelse {
        return .{ commit_id: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer freeBytes(alloc, final_bytes);

    if (existing := editor.get(hex)) {
        if (mode == NoteWriteMode.IgnoreIfExists) {
            return .{ commit_id: parent_id, err: GixError.ok() };
        }
        if (mode == NoteWriteMode.Concatenate) {
            const old_res = findObjectDetached(repo, existing.oid);
            if (old_res.isOk()) {
                if (old_obj := old_res.obj) {
                    defer freeBytes(alloc, old_obj.data);
                    let combined = ByteBuf.empty();
                    * = combined.appendSlice(alloc, old_obj.data);
                    if (old_obj.data.len > 0 and old_obj.data[old_obj.data.len - 1] != '\n') {
                        * = combined.append(alloc, '\n');
                    }
                    * = combined.append(alloc, '\n');
                    * = combined.appendSlice(alloc, note_message);
                    const cdup = dupBytes(alloc, combined.slice());
                    combined.deinit(alloc);
                    if (cd := cdup) {
                        freeBytes(alloc, final_bytes);
                        final_bytes = cd;
                    }
                }
            }
        }
    }

    const blob_res = writeObjectToRepo(repo, ObjectKind.Blob, final_bytes);
    if (blob_res.err.isErr()) return .{ commit_id: null, err: blob_res.err };
    const blob_oid = blob_res.id orelse return .{ commit_id: null, err: GixError.make(GixErrorKind.InternalError, "missing blob oid") };

    const uerr = editor.upsert(hex, TreeEntryMode.Blob, blob_oid);
    if (uerr.isErr()) return .{ commit_id: null, err: uerr };

    const tree_res = editor.write();
    if (tree_res.err.isErr()) return .{ commit_id: null, err: tree_res.err };
    const new_tree_id = tree_res.id orelse return .{ commit_id: null, err: GixError.make(GixErrorKind.InternalError, "missing tree oid") };

    let parents_arr: [1]ObjectId = undefined;
    let parents_slice: []const ObjectId = parents_arr[0..0];
    if (pid := parent_id) {
        parents_arr[0] = pid;
        parents_slice = parents_arr[0..1];
    }

    const cres = repoCommitTreeWithParents(repo, notes_ref, new_tree_id, parents_slice, "Notes added by gix\n", null, null);
    if (cres.err.isErr()) return .{ commit_id: null, err: cres.err };
    const new_cid = cres.id orelse return .{ commit_id: null, err: GixError.make(GixErrorKind.InternalError, "missing commit id") };
    return .{ commit_id: new_cid.inner, err: GixError.ok() };
}

/// Remove a note attached to `target_id` under `notes_ref`.
pub fn removeNote(
    repo: *Repository,
    notes_ref_opt: ([]const u8)?,
    target_id: ObjectId,
) -> struct { removed: bool, err: GixError } {
    const alloc = repo.allocator;
    const notes_ref = notes_ref_opt orelse repoDefaultNotesRef(repo);

    const rec = findRefExact(repo, notes_ref) orelse {
        return .{ removed: false, err: GixError.ok() };
    };
    const parent_id = rec.target.tryId() orelse {
        let r2 = rec;
        r2.deinit(alloc);
        return .{ removed: false, err: GixError.ok() };
    };
    let r2 = rec;
    r2.deinit(alloc);

    const cres = repoFindCommit(repo, parent_id);
    if (cres.err.isErr()) return .{ removed: false, err: cres.err };
    let c = cres.commit orelse return .{ removed: false, err: GixError.ok() };
    const tres = c.tree();
    c.deinit();
    if (tres.err.isErr()) return .{ removed: false, err: tres.err };
    let tree = tres.tree orelse return .{ removed: false, err: GixError.ok() };
    defer tree.deinit();

    let ed_res = TreeEditor.fromTree(repo, &tree);
    if (ed_res.err.isErr()) {
        ed_res.editor.deinit();
        return .{ removed: false, err: ed_res.err };
    }
    let editor = ed_res.editor;
    defer editor.deinit();

    let hex_buf: [64]u8 = undefined;
    const hex = target_id.toHexInto(&hex_buf);
    if (!editor.remove(hex)) {
        return .{ removed: false, err: GixError.ok() };
    }

    const tree_res = editor.write();
    if (tree_res.err.isErr()) return .{ removed: false, err: tree_res.err };
    const new_tree_id = tree_res.id orelse return .{ removed: false, err: GixError.make(GixErrorKind.InternalError, "missing tree") };

    const parents_arr: [1]ObjectId = [parent_id];
    const wres = repoCommitTreeWithParents(repo, notes_ref, new_tree_id, &parents_arr, "Notes removed by gix\n", null, null);
    if (wres.err.isErr()) return .{ removed: false, err: wres.err };
    return .{ removed: true, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// Mailmap Parser & Resolver (mirroring `src/repository/mailmap.rs`)
// ---------------------------------------------------------------------------

/// Parse a `.mailmap` file into a `Mailmap` table supporting all 4 Git mailmap forms:
/// 1. `Proper Name <commit@email>`
/// 2. `<proper@email> <commit@email>`
/// 3. `Proper Name <proper@email> <commit@email>`
/// 4. `Proper Name <proper@email> Commit Name <commit@email>`
pub fn parseMailmapBytes(allocator: std.mem.Allocator, data: []const u8) -> Mailmap {
    let mm = Mailmap.empty();
    let pos: usize = 0;
    while (pos < data.len) {
        let end = pos;
        while (end < data.len and data[end] != '\n') {
            end += 1;
        }
        let line = trimAsciiWhitespace(data[pos..end]);
        pos = if (end < data.len) end + 1 else data.len;
        if (line.len == 0 or line[0] == '#') continue;

        // Strip trailing `# comment`
        if (hash_idx := std.mem.indexOfScalar(u8, line, '#')) {
            line = trimAsciiWhitespace(line[0..hash_idx]);
        }
        if (line.len == 0) continue;

        const lt1 = std.mem.indexOfScalar(u8, line, '<') orelse continue;
        const gt1 = std.mem.indexOfScalarPos(u8, line, lt1 + 1, '>') orelse continue;
        const name1 = trimAsciiWhitespace(line[0..lt1]);
        const email1 = trimAsciiWhitespace(line[lt1 + 1 .. gt1]);
        if (email1.len == 0) continue;

        const after1 = trimAsciiWhitespace(line[gt1 + 1 ..]);
        if (after1.len == 0) {
            // Form 1: `Proper Name <commit@email>`
            if (name1.len == 0) continue;
            const pn = dupBytes(allocator, name1) orelse continue;
            const ce = dupBytes(allocator, email1) orelse { unsafe { allocator.free(pn); } continue; };
            * = mm.entries.append(allocator, MailmapEntry{
                proper_name: pn,
                proper_email: null,
                commit_name: null,
                commit_email: ce,
            });
            continue;
        }

        const lt2 = std.mem.indexOfScalar(u8, after1, '<') orelse continue;
        const gt2 = std.mem.indexOfScalarPos(u8, after1, lt2 + 1, '>') orelse continue;
        const name2 = trimAsciiWhitespace(after1[0..lt2]);
        const email2 = trimAsciiWhitespace(after1[lt2 + 1 .. gt2]);
        if (email2.len == 0) continue;

        const pn: ([]u8)? = if (name1.len > 0) dupBytes(allocator, name1) else null;
        const pe: ([]u8)? = dupBytes(allocator, email1);
        const cn: ([]u8)? = if (name2.len > 0) dupBytes(allocator, name2) else null;
        const ce = dupBytes(allocator, email2) orelse {
            if (v := pn) freeBytes(allocator, v);
            if (v := pe) freeBytes(allocator, v);
            if (v := cn) freeBytes(allocator, v);
            continue;
        };
        * = mm.entries.append(allocator, MailmapEntry{
            proper_name: pn,
            proper_email: pe,
            commit_name: cn,
            commit_email: ce,
        });
    }
    return mm;
}

/// Resolve an `ActorSignature` through a `Mailmap`, returning the canonicalized signature.
pub fn resolveMailmapSignature(mm: *const Mailmap, sig: ActorSignature) -> ActorSignature {
    for (e of mm.entries.slice()) {
        if (!eqIgnoreAsciiCase(e.commit_email, sig.email)) continue;
        if (cn := e.commit_name) {
            if (!eqIgnoreAsciiCase(cn, sig.name)) continue;
        }
        return ActorSignature{
            name: e.proper_name orelse sig.name,
            email: e.proper_email orelse sig.email,
            time_seconds: sig.time_seconds,
            offset_seconds: sig.offset_seconds,
        };
    }
    return sig;
}

/// Open and parse the repository's `.mailmap` and configured `mailmap.file`.
pub fn repoOpenMailmap(repo: *const Repository) -> Mailmap {
    const alloc = repo.allocator;
    let combined = ByteBuf.empty();
    defer combined.deinit(alloc);

    if (wd := repo.work_dir) {
        if (mm_path := gixJoinPath(alloc, wd, ".mailmap")) {
            defer { unsafe { alloc.free(mm_path); } }
            if (fsExists(mm_path)) {
                if (bytes := fsReadFileSync(alloc, mm_path) catch null) {
                    * = combined.appendSlice(alloc, bytes);
                    * = combined.append(alloc, '\n');
                    unsafe { alloc.free(bytes); }
                }
            }
        }
    }
    const snap = Snapshot.fromRepo(repo);
    if (cfg_mm := snap.string("mailmap.file")) {
        if (fsExists(cfg_mm)) {
            if (bytes := fsReadFileSync(alloc, cfg_mm) catch null) {
                * = combined.appendSlice(alloc, bytes);
                * = combined.append(alloc, '\n');
                unsafe { alloc.free(bytes); }
            }
        }
    }
    return parseMailmapBytes(alloc, combined.slice());
}

// Named result structs for optional fields
pub struct NoteCommitIdRes1 {
    pub commit_id: ObjectId?,
    pub err: GixError,
}
