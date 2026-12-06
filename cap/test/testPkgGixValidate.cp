// cap/test/testPkgGixValidate.cp — Comprehensive tests for gix-validate package
import { test, expect } from "cap:test";
import {
    TagNameErrorKind,
    tagName,
    ReferenceNameErrorKind,
    referenceName,
    referenceBranchName,
    referenceNamePartial,
    referenceNamePartialOrSanitize,
    SubmoduleNameErrorKind,
    submoduleName,
    PathComponentErrorKind,
    PathComponentOptions,
    PathComponentMode,
    pathComponent,
    componentIsWindowsDevice,
} from "gix-validate";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("gix-validate: tag name validation", () => {
    expect(tagName("v1.2.3").isOk()).toBe(true);
    expect(tagName("alpha-1").isOk()).toBe(true);
    expect(tagName("@").isOk()).toBe(true);

    const e_empty = tagName("");
    expect(e_empty.isErr()).toBe(true);
    expect(e_empty.err.kind == TagNameErrorKind.Empty).toBe(true);

    const e_lock = tagName("v1.0.lock");
    expect(e_lock.isErr()).toBe(true);
    expect(e_lock.err.kind == TagNameErrorKind.LockFileSuffix).toBe(true);

    const e_dots = tagName("v1..2");
    expect(e_dots.isErr()).toBe(true);
    expect(e_dots.err.kind == TagNameErrorKind.RepeatedDot).toBe(true);

    const e_reflog = tagName("v1@{0}");
    expect(e_reflog.isErr()).toBe(true);
    expect(e_reflog.err.kind == TagNameErrorKind.ReflogPortion).toBe(true);

    const e_star = tagName("v1*");
    expect(e_star.isErr()).toBe(true);
    expect(e_star.err.kind == TagNameErrorKind.Asterisk).toBe(true);
});

test("gix-validate: reference & branch name validation and sanitization", () => {
    expect(referenceName("refs/heads/main").isOk()).toBe(true);
    expect(referenceName("HEAD").isOk()).toBe(true);
    expect(referenceName("FETCH_HEAD").isOk()).toBe(true);

    const e_lower = referenceName("main");
    expect(e_lower.isErr()).toBe(true);
    expect(e_lower.err.kind == ReferenceNameErrorKind.SomeLowercase).toBe(true);

    expect(referenceNamePartial("main").isOk()).toBe(true);
    expect(referenceNamePartial("some-name").isOk()).toBe(true);

    const e_at = referenceName("@");
    expect(e_at.isErr()).toBe(true);
    expect(e_at.err.kind == ReferenceNameErrorKind.Reserved).toBe(true);

    expect(referenceBranchName("refs/heads/main").isOk()).toBe(true);
    const e_head_branch = referenceBranchName("refs/heads/HEAD");
    expect(e_head_branch.isErr()).toBe(true);
    expect(e_head_branch.err.kind == ReferenceNameErrorKind.Reserved).toBe(true);

    let s1 = referenceNamePartialOrSanitize("");
    defer s1.deinit();
    expect(bytesEq(s1.asSlice(), "-")).toBe(true);

    let s2 = referenceNamePartialOrSanitize("@");
    defer s2.deinit();
    expect(bytesEq(s2.asSlice(), "-")).toBe(true);

    let s3 = referenceNamePartialOrSanitize("/refs//heads/foo.lock");
    defer s3.deinit();
    expect(bytesEq(s3.asSlice(), "refs/heads/foo")).toBe(true);
});

test("gix-validate: submodule name validation", () => {
    expect(submoduleName("vendor/package").isOk()).toBe(true);
    expect(submoduleName("sub-1").isOk()).toBe(true);

    const e_empty = submoduleName("");
    expect(e_empty.isErr()).toBe(true);
    expect(e_empty.err.kind == SubmoduleNameErrorKind.Empty).toBe(true);

    const e_parent = submoduleName("vendor/../evil");
    expect(e_parent.isErr()).toBe(true);
    expect(e_parent.err.kind == SubmoduleNameErrorKind.ParentComponent).toBe(true);
});

test("gix-validate: path component validation (Windows, HFS+, NTFS)", () => {
    const opts = PathComponentOptions.defaultOptions();

    expect(pathComponent("src", null, opts).isOk()).toBe(true);
    expect(pathComponent("Cargo.toml", null, opts).isOk()).toBe(true);

    const e_git = pathComponent(".git", null, opts);
    expect(e_git.isErr()).toBe(true);
    expect(e_git.err.kind == PathComponentErrorKind.DotGitDir).toBe(true);

    const e_git_ntfs = pathComponent("GIT~1", null, opts);
    expect(e_git_ntfs.isErr()).toBe(true);
    expect(e_git_ntfs.err.kind == PathComponentErrorKind.DotGitDir).toBe(true);

    const e_sym_mod = pathComponent(".gitmodules", PathComponentMode.Symlink, opts);
    expect(e_sym_mod.isErr()).toBe(true);
    expect(e_sym_mod.err.kind == PathComponentErrorKind.SymlinkedGitModules).toBe(true);

    expect(pathComponent(".gitmodules", null, opts).isOk()).toBe(true);

    const e_rel = pathComponent("..", null, opts);
    expect(e_rel.isErr()).toBe(true);
    expect(e_rel.err.kind == PathComponentErrorKind.Relative).toBe(true);

    expect(componentIsWindowsDevice("CON")).toBe(true);
    expect(componentIsWindowsDevice("conin$.txt")).toBe(true);
    expect(componentIsWindowsDevice("LPT1")).toBe(true);
    expect(componentIsWindowsDevice("COM9")).toBe(true);
    expect(componentIsWindowsDevice("COM0")).toBe(false);
    expect(componentIsWindowsDevice("normal.txt")).toBe(false);
});
