// Tests for packages/gix-ref (crates.io/gix-ref@0.70.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "../../packages/gix-hash/src/index.cp";
import { SignatureRef } from "../../packages/gix-actor/src/index.cp";
import { ObjectKind, MemoryObjectStore } from "../../packages/gix-object/src/index.cp";
import {
    ByteBuf,
    LockFail,
    removeDirTree,
    CategoryKind,
    Category,
    PartialNameRef,
    PartialName,
    FullNameRef,
    FullName,
    categoryToFullName,
    Namespace,
    expand,
    Kind,
    Target,
    TargetRef,
    decodeLooseTarget,
    LooseDecodeErrorKind,
    Reference,
    LooseReference,
    fullNameEqlRef,
    referenceHasName,
    refNamesEqlIgnoreAsciiCase,
    LineRef,
    Line,
    ForwardLogIter,
    ReverseLogIter,
    WriteReflog,
    PackedPeeled,
    decodePackedHeader,
    PackedBuffer,
    PackedEdit,
    PackedRefsMode,
    InitOptions,
    FileStore,
    RefLog,
    LogChange,
    PreviousValue,
    Change,
    RefEdit,
    TransactionErrorKind,
    FileTransaction,
} from "../../packages/gix-ref/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERTION FAILED: {s}\n", .{msg});
        @panic("test assertion failed");
    }
}

fn makeOid(hex: []const u8): ObjectId {
    const res = ObjectId.fromHex(hex);
    if (!res.ok) @panic("bad test hex oid");
    return res.value;
}

fn testNamesAndCategories() {
    const main_res = FullNameRef.tryFrom("refs/heads/main");
    assertTrue(main_res.ok, "refs/heads/main should be valid");
    assertTrue(std.mem.eql(u8, main_res.value.shorten(), "main"), "shorten refs/heads/main");
    assertTrue(std.mem.eql(u8, main_res.value.fileName(), "main"), "fileName refs/heads/main");
    const cat_main = main_res.value.category().?;
    assertTrue(cat_main.kind == CategoryKind.LocalBranch, "category LocalBranch");
    assertTrue(!cat_main.isWorktreePrivate(), "LocalBranch not worktree private");

    const tag_res = FullNameRef.tryFrom("refs/tags/v1.0.0");
    assertTrue(tag_res.ok, "refs/tags/v1.0.0 valid");
    assertTrue(std.mem.eql(u8, tag_res.value.shorten(), "v1.0.0"), "shorten tag");
    assertTrue(tag_res.value.category().?.kind == CategoryKind.Tag, "category Tag");

    const head_res = FullNameRef.tryFrom("HEAD");
    assertTrue(head_res.ok, "HEAD valid");
    assertTrue(head_res.value.category().?.kind == CategoryKind.PseudoRef, "HEAD is PseudoRef");
    assertTrue(head_res.value.category().?.isWorktreePrivate(), "HEAD is worktree private");

    const linked_res = FullNameRef.tryFrom("worktrees/wt1/HEAD");
    assertTrue(linked_res.ok, "worktrees/wt1/HEAD valid");
    const linked_cs = linked_res.value.categoryAndShortName().?;
    assertTrue(linked_cs.category.kind == CategoryKind.LinkedPseudoRef, "LinkedPseudoRef");
    assertTrue(std.mem.eql(u8, linked_cs.category.worktree_name, "wt1"), "worktree name wt1");
    assertTrue(std.mem.eql(u8, linked_cs.short_name, "HEAD"), "linked short_name HEAD");

    let built = categoryToFullName(Category.localBranch(), "feature/x");
    defer built.deinit();
    assertTrue(built.ok, "categoryToFullName ok");
    assertTrue(built.value.eqlBytes("refs/heads/feature/x"), "categoryToFullName value");

    let p_res = PartialName.tryFrom("origin");
    defer p_res.deinit();
    assertTrue(p_res.ok, "PartialName origin ok");
    let joined = p_res.value.join("main");
    defer joined.deinit();
    assertTrue(joined.ok, "PartialName join ok");
    assertTrue(joined.value.eqlBytes("origin/main"), "PartialName joined value");

    const bad = FullNameRef.tryFrom("refs/heads/bad..name");
    assertTrue(!bad.ok, "double dot ref name rejected");

    assertTrue(fullNameEqlRef(built.value, FullNameRef.newUnchecked("refs/heads/feature/x")), "fullNameEqlRef");
    assertTrue(refNamesEqlIgnoreAsciiCase("refs/heads/Main", "refs/heads/main"), "case-insensitive eq");
}

fn testNamespaces() {
    let ns1 = expand("foo");
    defer ns1.deinit();
    assertTrue(ns1.ok, "expand foo ok");
    assertTrue(ns1.value.eqlBytes("refs/namespaces/foo/"), "expand foo value");

    let ns2 = expand("foo/bar");
    defer ns2.deinit();
    assertTrue(ns2.ok, "expand foo/bar ok");
    assertTrue(ns2.value.eqlBytes("refs/namespaces/foo/refs/namespaces/bar/"), "expand foo/bar value");

    let namespaced = ns1.value.intoNamespacedName(FullNameRef.newUnchecked("refs/heads/main"));
    defer namespaced.deinit();
    assertTrue(namespaced.eqlBytes("refs/namespaces/foo/refs/heads/main"), "intoNamespacedName");

    const stripped = ns1.value.stripFromRef(namespaced.asRef()).?;
    assertTrue(stripped.eqlBytes("refs/heads/main"), "stripFromRef");

    let pfx = ns1.value.intoNamespacedPrefix("refs/heads/");
    defer pfx.deinit();
    assertTrue(std.mem.eql(u8, pfx.asSlice(), "refs/namespaces/foo/refs/heads/"), "intoNamespacedPrefix");
}

fn testTargetAndLooseDecode() {
    const expected_oid = makeOid("a5828ae6b52137b913b978e16cd2334482eb4c1f");
    let d1 = decodeLooseTarget("a5828ae6b52137b913b978e16cd2334482eb4c1f\n", HashKind.Sha1);
    defer d1.deinit();
    assertTrue(d1.ok, "decode direct sha1");
    assertTrue(d1.value.kind() == Kind.Object, "kind Object");
    assertTrue(d1.value.id().eql(expected_oid), "oid matches");

    let d2 = decodeLooseTarget("ref:   refs/heads/main\n", HashKind.Sha1);
    defer d2.deinit();
    assertTrue(d2.ok, "decode symbolic ref");
    assertTrue(d2.value.kind() == Kind.Symbolic, "kind Symbolic");
    assertTrue(d2.value.tryName().?.eqlBytes("refs/heads/main"), "symbolic target");

    let d3 = decodeLooseTarget("ref: refs/heads/.invalid\n", HashKind.Sha1);
    defer d3.deinit();
    assertTrue(!d3.ok && d3.err.kind == LooseDecodeErrorKind.UnsupportedBackend, "reftable sentinel");

    let d4 = decodeLooseTarget("not-a-valid-ref", HashKind.Sha1);
    defer d4.deinit();
    assertTrue(!d4.ok && d4.err.kind == LooseDecodeErrorKind.CorruptContent, "corrupt content");
}

fn testReflogParsingAndIter() {
    const raw =
        "0000000000000000000000000000000000000000 a5828ae6b52137b913b978e16cd2334482eb4c1f Alice <alice@example.com> 1700000000 +0000\tbranch: Created\n" ++
        "a5828ae6b52137b913b978e16cd2334482eb4c1f 89b43f80a514aee58b662ad606e6352e03eaeee4 Bob <bob@example.com> 1700000100 +0800\tcommit: second\n";

    let fwd = ForwardLogIter.init(raw);
    const l1 = fwd.next().?;
    assertTrue(l1.ok, "fwd line 1 ok");
    assertTrue(l1.value.previousOid().isNull(), "line 1 prev is null");
    assertTrue(std.mem.eql(u8, l1.value.message, "branch: Created"), "line 1 msg");

    const l2 = fwd.next().?;
    assertTrue(l2.ok, "fwd line 2 ok");
    assertTrue(std.mem.eql(u8, l2.value.signature.name, "Bob"), "line 2 sig name");
    assertTrue(std.mem.eql(u8, l2.value.message, "commit: second"), "line 2 msg");
    assertTrue(fwd.next() == null, "fwd exhausted");

    let owned_line = l2.value.toOwned();
    defer owned_line.deinit();
    let serialized = ByteBuf.new();
    defer serialized.deinit();
    const w_err = owned_line.writeTo(&serialized);
    assertTrue(w_err.isOk(), "Line.writeTo ok");
    const reparsed = LineRef.fromBytes(serialized.asSlice());
    assertTrue(reparsed.ok, "reparsed line ok");
    assertTrue(reparsed.value.eql(l2.value), "round-trip equality");

    let rev = ReverseLogIter.init(raw);
    let r1 = rev.next().?;
    defer r1.deinit();
    assertTrue(r1.ok, "rev line 1 ok");
    assertTrue(std.mem.eql(u8, r1.value.messageBytes(), "commit: second"), "rev newest first");
    let r2 = rev.next().?;
    defer r2.deinit();
    assertTrue(r2.ok, "rev line 2 ok");
    assertTrue(std.mem.eql(u8, r2.value.messageBytes(), "branch: Created"), "rev oldest second");
    assertTrue(rev.next() == null, "rev exhausted");
}

fn testPackedBuffer() {
    const oid_main = makeOid("a5828ae6b52137b913b978e16cd2334482eb4c1f");
    const unsorted_bytes =
        "# pack-refs with: peeled fully-peeled \n" ++
        "89b43f80a514aee58b662ad606e6352e03eaeee4 refs/tags/v2.0\n" ++
        "^a5828ae6b52137b913b978e16cd2334482eb4c1f\n" ++
        "a5828ae6b52137b913b978e16cd2334482eb4c1f refs/heads/main\n";

    let hdr_slice: []const u8 = "# pack-refs with: peeled fully-peeled sorted \n";
    const hdr = decodePackedHeader(&hdr_slice).?;
    assertTrue(hdr.peeled == PackedPeeled.Fully && hdr.sorted, "decodePackedHeader");

    let pb_res = PackedBuffer.fromBytes(unsorted_bytes, HashKind.Sha1);
    defer pb_res.deinit();
    assertTrue(pb_res.ok, "PackedBuffer.fromBytes ok");

    const found_main = pb_res.value.find("main");
    assertTrue(found_main.ok, "find main in packed");
    assertTrue(found_main.value.name.eqlBytes("refs/heads/main"), "packed main name");

    const found_tag = pb_res.value.find("v2.0");
    assertTrue(found_tag.ok, "find v2.0 in packed");
    assertTrue(found_tag.value.object().eql(oid_main), "peeled tag oid");

    let it_res = pb_res.value.iter();
    assertTrue(it_res.ok, "packed iter ok");
    const first = it_res.value.next().?;
    assertTrue(first.ok && first.value.name.eqlBytes("refs/heads/main"), "sorted first is heads/main");
    const second = it_res.value.next().?;
    assertTrue(second.ok && second.value.name.eqlBytes("refs/tags/v2.0"), "sorted second is tags/v2.0");
    assertTrue(it_res.value.next() == null, "packed iter done");

    let pfx_it = pb_res.value.iterPrefixed("refs/tags/");
    assertTrue(pfx_it.ok, "packed iterPrefixed ok");
    const only_tag = pfx_it.value.next().?;
    assertTrue(only_tag.ok && only_tag.value.name.eqlBytes("refs/tags/v2.0"), "prefixed tag");
    assertTrue(pfx_it.value.next() == null, "prefixed iter done");
}

fn testFileStoreAndTransactions(alloc: std.mem.Allocator) {
    const tmp_dir = "/tmp/test_gix_ref_store_cp";
    * = removeDirTree(tmp_dir);
    defer * = removeDirTree(tmp_dir);

    let opts = InitOptions.default();
    opts.write_reflog = WriteReflog.Normal;
    let store = FileStore.at(alloc, tmp_dir, opts);
    defer store.deinit();

    const oid1 = makeOid("a5828ae6b52137b913b978e16cd2334482eb4c1f");
    const oid2 = makeOid("89b43f80a514aee58b662ad606e6352e03eaeee4");
    const committer = SignatureRef.new("Test User", "test@example.com", "1700000000 +0000");

    let edit_main = RefEdit.update(
        FullName.fromUnchecked("refs/heads/main"),
        Target.object(oid1),
        PreviousValue.mustNotExist(),
        "initial commit",
    );
    defer edit_main.deinit();
    let edit_head = RefEdit.update(
        FullName.fromUnchecked("HEAD"),
        Target.symbolic(FullName.fromUnchecked("refs/heads/main")),
        PreviousValue.any(),
        "symbolic head",
    );
    defer edit_head.deinit();

    let tx1 = FileTransaction.init(&store);
    defer tx1.deinit();
    const edits1: [2]RefEdit = [ edit_main, edit_head ];
    const prep1 = tx1.prepare(&edits1, LockFail.immediately(), LockFail.immediately());
    assertTrue(prep1.isOk(), "tx1 prepare ok");
    let commit1 = tx1.commit(committer);
    defer commit1.deinit();
    assertTrue(commit1.ok, "tx1 commit ok");
    assertTrue(commit1.edits.len == 2, "tx1 committed 2 edits");

    let head_find = store.find("HEAD");
    defer head_find.deinit();
    assertTrue(head_find.ok && head_find.found, "find HEAD");
    assertTrue(head_find.value.kind() == Kind.Symbolic, "HEAD is symbolic");
    assertTrue(referenceHasName(head_find.value, "HEAD"), "referenceHasName HEAD");

    let head_copy = head_find.value.clone();
    defer head_copy.deinit();
    const followed = store.followToObject(&head_copy);
    assertTrue(followed.ok && followed.value.eql(oid1), "followToObject resolves to oid1");

    assertTrue(store.reflogExists(FullNameRef.newUnchecked("refs/heads/main")), "main reflog exists");
    let log_buf = ByteBuf.new();
    defer log_buf.deinit();
    let log_it = store.reflogIter(FullNameRef.newUnchecked("refs/heads/main"), &log_buf).?;
    const log_line = log_it.next().?;
    assertTrue(log_line.ok && log_line.value.newOid().eql(oid1), "reflog new_oid is oid1");
    assertTrue(std.mem.eql(u8, log_line.value.message, "initial commit"), "reflog message");

    let edit_conflict = RefEdit.update(
        FullName.fromUnchecked("refs/heads/main"),
        Target.object(oid2),
        PreviousValue.mustNotExist(),
        "should fail",
    );
    defer edit_conflict.deinit();
    let tx_fail = FileTransaction.init(&store);
    defer tx_fail.deinit();
    const edits_fail: [1]RefEdit = [ edit_conflict ];
    const prep_fail = tx_fail.prepare(&edits_fail, LockFail.immediately(), LockFail.immediately());
    assertTrue(prep_fail.kind == TransactionErrorKind.MustNotExist, "MustNotExist enforced");

    let edit_deref = RefEdit.update(
        FullName.fromUnchecked("HEAD"),
        Target.object(oid2),
        PreviousValue.mustExistAndMatch(Target.object(oid1)),
        "advance via HEAD",
    ).withDeref(true);
    defer edit_deref.deinit();
    let tx2 = FileTransaction.init(&store);
    defer tx2.deinit();
    const edits2: [1]RefEdit = [ edit_deref ];
    const prep2 = tx2.prepare(&edits2, LockFail.immediately(), LockFail.immediately());
    assertTrue(prep2.isOk(), "tx2 deref prepare ok");
    let commit2 = tx2.commit(committer);
    defer commit2.deinit();
    assertTrue(commit2.ok, "tx2 deref commit ok");

    let main_after = store.find("main");
    defer main_after.deinit();
    assertTrue(main_after.ok && main_after.value.target.id().eql(oid2), "main advanced to oid2");

    let obj_store = MemoryObjectStore.new(alloc, HashKind.Sha1);
    defer obj_store.deinit();
    const commit_id = obj_store.put(ObjectKind.Commit, "tree 0000000000000000000000000000000000000000\n\nhi\n") catch @panic("put commit failed");
    let tag_payload = ByteBuf.new();
    defer tag_payload.deinit();
    tag_payload.pushSlice("object ");
    tag_payload.writeOidHex(commit_id);
    tag_payload.pushSlice("\ntype commit\ntag v1.0\ntagger A <a@b> 0 +0000\n\nrelease\n");
    const tag_id = obj_store.put(ObjectKind.Tag, tag_payload.asSlice()) catch @panic("put tag failed");

    let edit_tag = RefEdit.update(
        FullName.fromUnchecked("refs/tags/v1.0"),
        Target.object(tag_id),
        PreviousValue.mustNotExist(),
        "create tag",
    );
    defer edit_tag.deinit();
    let tx_tag = FileTransaction.init(&store);
    defer tx_tag.deinit();
    const edits_tag: [1]RefEdit = [ edit_tag ];
    assertTrue(tx_tag.prepare(&edits_tag, LockFail.immediately(), LockFail.immediately()).isOk(), "tag tx prepare");
    let commit_tag = tx_tag.commit(committer);
    defer commit_tag.deinit();
    assertTrue(commit_tag.ok, "tag tx commit");

    let tag_ref_res = store.find("v1.0");
    defer tag_ref_res.deinit();
    assertTrue(tag_ref_res.ok, "find tag v1.0");
    const peeled = store.peelToId(&tag_ref_res.value, &obj_store);
    assertTrue(peeled.ok && peeled.value.eql(commit_id), "peelToId peels tag to commit");

    let iter = store.iterAll();
    defer iter.deinit();
    let count: usize = 0;
    while (item := iter.next()) {
        let mut_item = item;
        defer mut_item.deinit();
        assertTrue(mut_item.ok && mut_item.found, "iter item ok");
        count += 1;
    }
    assertTrue(count == 2, "iterAll yields refs/heads/main and refs/tags/v1.0");

    let edit_del = RefEdit.delete(
        FullName.fromUnchecked("refs/tags/v1.0"),
        PreviousValue.mustExistAndMatch(Target.object(tag_id)),
    );
    defer edit_del.deinit();
    let tx_del = FileTransaction.init(&store);
    defer tx_del.deinit();
    const edits_del: [1]RefEdit = [ edit_del ];
    assertTrue(tx_del.prepare(&edits_del, LockFail.immediately(), LockFail.immediately()).isOk(), "del prepare");
    let commit_del = tx_del.commit(committer);
    defer commit_del.deinit();
    assertTrue(commit_del.ok, "del commit");

    let tag_gone = store.tryFind("refs/tags/v1.0");
    defer tag_gone.deinit();
    assertTrue(tag_gone.ok && !tag_gone.found, "deleted tag no longer found");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    testNamesAndCategories();
    testNamespaces();
    testTargetAndLooseDecode();
    testReflogParsingAndIter();
    testPackedBuffer();
    testFileStoreAndTransactions(alloc);
    std.debug.print("testPkgGixRef: ALL PASSED\n", .{});
}
