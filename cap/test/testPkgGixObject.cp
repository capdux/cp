// Tests for gix-object (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { SignatureRef } from "gix-actor";
import {
    ObjList,
    ObjectKind,
    encodeLooseHeader,
    decodeLooseHeader,
    computeObjectId,
    BlobRef,
    Blob,
    ObjectData,
    EntryKind,
    EntryMode,
    TreeRefIter,
    decodeTreeRef,
    Tree,
    TreeEditor,
    validateTreePath,
    CommitMessageRef,
    CommitRefIter,
    decodeCommitRef,
    Commit,
    decodeTagRef,
    Tag,
    decodeObject,
    OwnedObject,
    SignatureFormat,
    SignatureStatus,
    detectSignatureFormat,
    extractCommitSignature,
    attachCommitSignature,
    extractTagSignature,
    attachTagSignature,
    parseGpgStatusOutput,
    AllowedSignerEntry,
    ExtraHeadersView,
    CommitFastSummary,
    MemoryObjectStore,
    diffTreeRefs,
    TreeChange,
    TreeChangeKind,
    walkTreeRecursive,
    WalkedEntry,
    freeWalkedEntries,
    CommitAncestryWalker,
    validateTreeBytes,
    validateCommitBytes,
    validateTagBytes,
    validateLooseObject,
    CommitBuilder,
    TagBuilder,
    TreeBuilder,
} from "gix-object";

fn storeTreeCb(ctx: *anyopaque, _oid: ObjectId, raw_tree: []const u8) {
    * = _oid;
    let store: *MemoryObjectStore = unsafe { @ptrCast(@alignCast(ctx)) };
    * = store.putTree(raw_tree) catch return;
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Loose header encode/decode + canonical empty blob SHA-1
    // Git's well-known empty blob SHA-1 is e69de29bb2d1d6434b8b29ae775ad8c2e48c5391
    const hdr = encodeLooseHeader(ObjectKind.Blob, 0);
    if (!std.mem.eql(u8, hdr.asSlice(), "blob 0\x00")) return error.LooseHeaderEncodeFailed;
    const dec_hdr = decodeLooseHeader(hdr.asSlice());
    if (!dec_hdr.ok || dec_hdr.kind != ObjectKind.Blob || dec_hdr.size != 0) return error.LooseHeaderDecodeFailed;

    const empty_blob_oid = BlobRef.fromBytes("").objectId(HashKind.Sha1);
    let hex_buf: [64]u8 = @splat(0);
    if (!std.mem.eql(u8, empty_blob_oid.hexToBuf(&hex_buf), "e69de29bb2d1d6434b8b29ae775ad8c2e48c5391")) {
        return error.EmptyBlobSha1Mismatch;
    }

    // 2. MemoryObjectStore + TreeBuilder + TreeRefIter + validation
    let store = MemoryObjectStore.new(allocator, HashKind.Sha1);
    defer store.deinit();

    const hello_oid = try store.putBlob("hello git\n");
    const script_oid = try store.putBlob("#!/bin/sh\necho hi\n");

    let tb = TreeBuilder.new(allocator);
    defer tb.deinit();
    try tb.addExecutable("run.sh", script_oid);
    try tb.addBlob("README.md", hello_oid);
    const root_tree_oid = try tb.writeToStore(&store);

    const found_tree = store.find(root_tree_oid);
    if (!found_tree.ok) return error.TreeNotStored;
    if (!validateTreeBytes(found_tree.data.data, HashKind.Sha1).isOk()) return error.TreeValidationFailed;

    let dec_tree = decodeTreeRef(found_tree.data.data, HashKind.Sha1);
    if (!dec_tree.ok || dec_tree.tree.len() != 2) return error.TreeDecodeFailed;
    defer dec_tree.tree.deinit();
    // README.md sorts before run.sh
    if (!std.mem.eql(u8, dec_tree.tree.entries.ptr[0].filename, "README.md")) return error.TreeSortOrderFailed;
    if (!dec_tree.tree.entries.ptr[1].mode.eql(EntryMode.blobExecutable())) return error.TreeModeFailed;

    // 3. TreeEditor nested paths + lookupEntryByPath + walkTreeRecursive + diffTreeRefs
    if (!validateTreePath("../evil").isErr()) return error.BadPathAccepted;
    let editor = TreeEditor.new(allocator, HashKind.Sha1);
    defer editor.deinit();
    const uerr1 = try editor.upsert("src/main.cp", EntryKind.Blob, hello_oid);
    if (uerr1.isErr()) return error.UpsertFailed;
    const uerr2 = try editor.upsert("bin/run.sh", EntryKind.BlobExecutable, script_oid);
    if (uerr2.isErr()) return error.Upsert2Failed;

    const ed_res = try editor.writeRootTree(storeTreeCb, unsafe { @ptrCast(&store) });
    if (!ed_res.ok || ed_res.trees_written != 3) return error.TreeEditorWriteFailed;

    const lookup = store.lookupEntryByPath(ed_res.oid, "src/main.cp");
    if (!lookup.found || !lookup.entry.oid.eql(hello_oid)) return error.PathLookupFailed;

    let walked = ObjList<WalkedEntry>.new();
    defer {
        freeWalkedEntries(allocator, &walked);
        walked.deinit();
    }
    const wcount = try walkTreeRecursive(allocator, &store, ed_res.oid, false, &walked);
    if (wcount != 2) return error.WalkCountFailed;

    let ed_tree_dec = decodeTreeRef(store.find(ed_res.oid).data.data, HashKind.Sha1);
    defer ed_tree_dec.tree.deinit();
    let changes = ObjList<TreeChange>.new();
    defer changes.deinit();
    const diff_n = diffTreeRefs(&dec_tree.tree, &ed_tree_dec.tree, &changes);
    if (diff_n != 4) return error.TreeDiffFailed;

    // 4. CommitBuilder + CommitRef + trailers + GPG signature attach/extract + AncestryWalker
    const author = SignatureRef.new("Alice Dev", "alice@example.com", "1700000000 +0000");
    let cb1 = CommitBuilder.new(allocator, root_tree_oid, author);
    defer cb1.deinit();
    cb1.setMessage("Initial commit\n\nBody paragraph here.\n\nSigned-off-by: Alice Dev <alice@example.com>\nReviewed-by: Bob <bob@example.com>\n");
    const c1_oid = try cb1.writeToStore(&store);

    let cb2 = CommitBuilder.new(allocator, ed_res.oid, author);
    defer cb2.deinit();
    cb2.addParent(c1_oid);
    cb2.setMessage("Add src/main.cp\n");
    const c2_oid = try cb2.writeToStore(&store);

    const c1_raw = store.find(c1_oid).data.data;
    if (!validateCommitBytes(c1_raw).isOk()) return error.CommitValidationFailed;
    let c1_dec = decodeCommitRef(c1_raw);
    if (!c1_dec.ok) return error.CommitDecodeFailed;
    defer c1_dec.commit.deinit();

    const msg_ref = c1_dec.commit.messageRef();
    if (!std.mem.eql(u8, msg_ref.title, "Initial commit")) return error.CommitTitleFailed;
    let tr_it = msg_ref.trailers();
    const tr1 = tr_it.next() ?? return error.MissingTrailer1;
    const tr2 = tr_it.next() ?? return error.MissingTrailer2;
    if (!tr1.tokenMatchesIgnoreCase("signed-off-by") || !tr2.tokenMatchesIgnoreCase("reviewed-by")) {
        return error.TrailerParseFailed;
    }

    // Attach and extract PGP signature on commit
    const fake_sig = "-----BEGIN PGP SIGNATURE-----\n\niQEzBAABCAAdFiEEtest\n-----END PGP SIGNATURE-----\n";
    let signed_commit = ObjList<u8>.new();
    defer signed_commit.deinit();
    if (attachCommitSignature(c1_raw, fake_sig, &signed_commit).isErr()) return error.AttachSigFailed;
    let ext = extractCommitSignature(signed_commit.asSlice());
    defer ext.deinit();
    if (!ext.has_signature || ext.format != SignatureFormat.OpenPgp) return error.ExtractSigFailed;
    if (!std.mem.eql(u8, ext.payloadBytes(), c1_raw)) return error.SignedPayloadRoundtripFailed;

    // Ancestry walker
    const walker = CommitAncestryWalker.new(&store, 64);
    if (!walker.isAncestor(c1_oid, c2_oid)) return error.AncestryFailed;
    const mb = walker.findMergeBase(c1_oid, c2_oid) ?? return error.MergeBaseMissing;
    if (!mb.eql(c1_oid)) return error.MergeBaseWrong;

    // 5. Annotated Tag + peeling + GPG status parser + allowed_signers
    let tag_b = TagBuilder.new(allocator, c2_oid, ObjectKind.Commit, "v1.0.0");
    tag_b.setTagger(author);
    tag_b.setMessage("Release v1.0.0\n");
    tag_b.setSignature(fake_sig);
    const tag_oid = try tag_b.writeToStore(&store);

    const tag_raw = store.find(tag_oid).data.data;
    if (!validateTagBytes(tag_raw).isOk()) return error.TagValidationFailed;
    const tag_dec = decodeTagRef(tag_raw);
    if (!tag_dec.ok || !std.mem.eql(u8, tag_dec.tag.name, "v1.0.0") || tag_dec.tag.pgp_signature == null) {
        return error.TagDecodeFailed;
    }

    const peeled = store.peelTagToTarget(tag_oid);
    if (!peeled.ok || !peeled.oid.eql(c2_oid) || peeled.hops != 1) return error.TagPeelFailed;

    const gpg_out = "[GNUPG:] GOODSIG 1234ABCD Alice <alice@example.com>\n[GNUPG:] VALIDSIG DEADBEEF 2024-01-01\n[GNUPG:] TRUST_ULTIMATE 0 pgp\n";
    const gpg_sum = parseGpgStatusOutput(gpg_out);
    if (!gpg_sum.isTrusted() || gpg_sum.status.gitCode() != 'G') return error.GpgParseFailed;

    const signer = AllowedSignerEntry.parseLine("alice@example.com,bob@example.com namespaces=\"git\" ssh-ed25519 AAAAC3NzaC1lZDI1NTE5") ??
        return error.AllowedSignerParseFailed;
    if (!signer.matchesPrincipal("bob@example.com")) return error.PrincipalMatchFailed;

    // 6. OwnedObject loose roundtrip + validateLooseObject
    let obj_dec = decodeObject(store.find(c2_oid).data);
    if (!obj_dec.ok) return error.DecodeObjectFailed;
    defer obj_dec.object.deinit();
    let owned = try OwnedObject.fromRef(allocator, &obj_dec.object);
    defer owned.deinit();
    let loose_buf = ObjList<u8>.new();
    defer loose_buf.deinit();
    if (owned.writeLooseTo(&loose_buf).isErr()) return error.WriteLooseFailed;
    if (!validateLooseObject(loose_buf.asSlice(), HashKind.Sha1, c2_oid).isOk()) return error.ValidateLooseFailed;
}
