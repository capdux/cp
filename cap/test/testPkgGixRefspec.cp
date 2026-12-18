// cap/test/testPkgGixRefspec.cp — Comprehensive tests for gix-refspec package
import { test, expect } from "cap:test";
import { CpVec } from "cap:col";
import {
    ByteBuf,
    Operation,
    Mode,
    PushKind,
    FetchKind,
    InstructionKind,
    ParseErrorKind,
    RefSpecRef,
    parse,
    Item,
    SourceKind,
    MatchGroup,
} from "gix-refspec";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("gix-refspec: parse fetch refspec, accessors, prefix, and serialization", () => {
    const res = parse("+refs/heads/*:refs/remotes/origin/*", Operation.Fetch);
    expect(res.isOk()).toBe(true);
    const spec = res.value;
    expect(spec.allowNonFastForward()).toBe(true);

    if (r := spec.remote()) {
        expect(bytesEq(r, "refs/heads/*")).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    if (l := spec.local()) {
        expect(bytesEq(l, "refs/remotes/origin/*")).toBe(true);
    } else {
        expect(false).toBe(true);
    }
    if (p := spec.prefix()) {
        expect(bytesEq(p, "refs/heads/")).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    let rendered = spec.toBString();
    defer rendered.deinit();
    expect(bytesEq(rendered.asSlice(), "+refs/heads/*:refs/remotes/origin/*")).toBe(true);

    const inst = spec.instruction();
    expect(inst.kind == InstructionKind.Fetch).toBe(true);
    expect(inst.fetch.kind == FetchKind.AndUpdate).toBe(true);
    expect(inst.fetch.allow_non_fast_forward).toBe(true);
});

test("gix-refspec: parse push specs, delete, all-matching, and error cases", () => {
    // Delete remote branch
    const del = parse(":refs/heads/old", Operation.Push);
    expect(del.isOk()).toBe(true);
    expect(del.value.instruction().push.kind == PushKind.Delete).toBe(true);

    // Push all matching branches
    const allM = parse("+:", Operation.Push);
    expect(allM.isOk()).toBe(true);
    expect(allM.value.instruction().push.kind == PushKind.AllMatchingBranches).toBe(true);
    expect(allM.value.instruction().push.allow_non_fast_forward).toBe(true);

    // @ expands to HEAD
    const atSpec = parse("@:refs/heads/main", Operation.Fetch);
    expect(atSpec.isOk()).toBe(true);
    if (s := atSpec.value.source()) {
        expect(bytesEq(s, "HEAD")).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    // Error cases
    expect(parse("", Operation.Push).err.kind == ParseErrorKind.EmptyPushSpec).toBe(true);
    expect(parse("^refs/heads/a:refs/heads/b", Operation.Fetch).err.kind == ParseErrorKind.NegativeHasDestination).toBe(true);
    expect(parse("refs/heads/a:", Operation.Push).err.kind == ParseErrorKind.PushEmptyDestination).toBe(true);
    expect(parse("refs/heads/*:refs/remotes/origin/main", Operation.Fetch).err.kind == ParseErrorKind.MismatchedPattern).toBe(true);
    expect(parse("refs/*/*:refs/remotes/*/*", Operation.Fetch).err.kind == ParseErrorKind.MultipleGlobs).toBe(true);
});

test("gix-refspec: expandPrefixes for partial names", () => {
    const res = parse("main", Operation.Fetch);
    expect(res.isOk()).toBe(true);
    let prefixes: CpVec<ByteBuf> = CpVec<ByteBuf>.new();
    res.value.expandPrefixes(&prefixes);
    const sl = prefixes.asSlice();
    expect(sl.len == 6).toBe(true);
    expect(bytesEq(sl[0].asSlice(), "main")).toBe(true);
    expect(bytesEq(sl[3].asSlice(), "refs/heads/main")).toBe(true);
    expect(bytesEq(sl[5].asSlice(), "refs/remotes/main/HEAD")).toBe(true);
    let i: usize = 0;
    while (i < sl.len) {
        let p = sl[i];
        p.deinit();
        i += 1;
    }
    prefixes.deinit();
});

test("gix-refspec: MatchGroup matchLhs with glob, negation, and validation", () => {
    const s1 = parse("+refs/heads/*:refs/remotes/origin/*", Operation.Fetch).value;
    const s2 = parse("^refs/heads/secret", Operation.Fetch).value;
    const specs: [2]RefSpecRef = [s1, s2];

    let group = MatchGroup.fromFetchSpecs(specs[0..]);
    defer group.deinit();

    const items: [3]Item = [
        Item.fromName("refs/heads/main"),
        Item.fromName("refs/heads/secret"),
        Item.fromName("refs/tags/v1.0"),
    ];

    let outcome = group.matchLhs(items[0..]);
    defer outcome.deinit();

    // Only refs/heads/main should remain (secret excluded by ^refs/heads/secret, tag didn't match)
    expect(outcome.mappings.asSlice().len == 1).toBe(true);
    const m = outcome.mappings.asSlice()[0];
    expect(m.lhs.kind == SourceKind.FullName).toBe(true);
    expect(bytesEq(m.lhs.asSlice(), "refs/heads/main")).toBe(true);
    if (rhs := m.rhsSlice()) {
        expect(bytesEq(rhs, "refs/remotes/origin/main")).toBe(true);
    } else {
        expect(false).toBe(true);
    }

    let valRes = outcome.validated();
    defer valRes.deinit();
    expect(valRes.isOk()).toBe(true);
    expect(valRes.mappings.asSlice().len == 1).toBe(true);
    expect(valRes.fixes.asSlice().len == 0).toBe(true);
});

test("gix-refspec: MatchGroup matchRhs reverse mapping and conflict detection", () => {
    const s1 = parse("refs/heads/*:refs/remotes/origin/*", Operation.Fetch).value;
    const specs: [1]RefSpecRef = [s1];
    let group = MatchGroup.fromFetchSpecs(specs[0..]);
    defer group.deinit();

    const tracking: [1]Item = [Item.fromName("refs/remotes/origin/dev")];
    let rev = group.matchRhs(tracking[0..]);
    defer rev.deinit();
    expect(rev.mappings.asSlice().len == 1).toBe(true);
    expect(bytesEq(rev.mappings.asSlice()[0].lhs.asSlice(), "refs/heads/dev")).toBe(true);

    // Conflict detection: two distinct sources mapping to the same destination
    const c1 = parse("refs/heads/a:refs/remotes/origin/shared", Operation.Fetch).value;
    const c2 = parse("refs/heads/b:refs/remotes/origin/shared", Operation.Fetch).value;
    const cSpecs: [2]RefSpecRef = [c1, c2];
    let cGroup = MatchGroup.fromFetchSpecs(cSpecs[0..]);
    defer cGroup.deinit();
    const cItems: [2]Item = [
        Item.fromName("refs/heads/a"),
        Item.fromName("refs/heads/b"),
    ];
    let cOut = cGroup.matchLhs(cItems[0..]);
    defer cOut.deinit();
    let cVal = cOut.validated();
    defer cVal.deinit();
    expect(cVal.isErr()).toBe(true);
    expect(cVal.err.issues.asSlice().len == 1).toBe(true);
});
