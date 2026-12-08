// cap/test/testPkgGixConfig.cp — Comprehensive test suite for packages/gix-config@0.63.0

const std = @import("std");
import { strEq } from "cap:ascii";
import { Trust } from "gix-sec";
import { InterpolateContext, ColorName } from "gix-config-value";
import {
    Source,
    SourceKind,
    KeyRef,
    SectionKeyRef,
    Metadata,
    acceptFullTrustMeta,
    normalize,
    normalizeCow,
    escapeValue,
    needsQuoting,
    isValidSubsection,
    isValidSectionName,
    isValidValueName,
    SectionName,
    ValueName,
    Events,
    EventKind,
    FormatOptions,
    Indent,
    Newline,
    formatNormalize,
    ParseFormatOptions,
    parseFormatNormalize,
    File,
    Section,
    ConditionalContext,
    IncludeOptions,
    InitOptions,
    onbranchMatches,
    hasconfigMatches,
    includeConditionMatch,
    resolveIncludePath,
} from "gix-config";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERTION FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn mockEnvLookup(alloc: std.mem.Allocator, name: []const u8): ([]u8)? {
    if (strEq(name, "GIT_CONFIG_COUNT")) return alloc.dupe(u8, "2") catch null;
    if (strEq(name, "GIT_CONFIG_KEY_0")) return alloc.dupe(u8, "user.name") catch null;
    if (strEq(name, "GIT_CONFIG_VALUE_0")) return alloc.dupe(u8, "Alice Env") catch null;
    if (strEq(name, "GIT_CONFIG_KEY_1")) return alloc.dupe(u8, "remote.origin.url") catch null;
    if (strEq(name, "GIT_CONFIG_VALUE_1")) return alloc.dupe(u8, "https://env.example.com/repo.git") catch null;
    if (strEq(name, "HOME")) return alloc.dupe(u8, "/home/tester") catch null;
    if (strEq(name, "XDG_CONFIG_HOME")) return alloc.dupe(u8, "/home/tester/.xdg") catch null;
    return null;
}

fn testSourceAndKeys(alloc: std.mem.Allocator) {
    assertTrue(Source.GitInstallation.kind() == SourceKind.GitInstallation, "GitInstallation kind");
    assertTrue(Source.System.kind() == SourceKind.System, "System kind");
    assertTrue(Source.Git.kind() == SourceKind.Global, "Git kind");
    assertTrue(Source.User.kind() == SourceKind.Global, "User kind");
    assertTrue(Source.Local.kind() == SourceKind.Repository, "Local kind");
    assertTrue(Source.Worktree.kind() == SourceKind.Repository, "Worktree kind");
    assertTrue(Source.Env.kind() == SourceKind.Override, "Env kind");
    assertTrue(Source.Cli.overrides(Source.Local), "Cli overrides Local");
    assertTrue(SourceKind.Global.sources().len == 2, "Global has 2 sources");

    const local_loc = Source.Local.storageLocationWithEnv(alloc, mockEnvLookup) ?? unreachable;
    defer alloc.free(local_loc);
    assertTrue(strEq(local_loc, "config"), "Local storage location is config");

    const user_loc = Source.User.storageLocationWithEnv(alloc, mockEnvLookup) ?? unreachable;
    defer alloc.free(user_loc);
    assertTrue(strEq(user_loc, "/home/tester/.gitconfig"), "User storage location");

    const git_loc = Source.Git.storageLocationWithEnv(alloc, mockEnvLookup) ?? unreachable;
    defer alloc.free(git_loc);
    assertTrue(strEq(git_loc, "/home/tester/.xdg/git/config"), "Git XDG storage location");

    // KeyRef parsing
    const k1 = KeyRef.parseUnvalidated("core.bare") ?? unreachable;
    assertTrue(strEq(k1.section_name, "core"), "k1 section");
    assertTrue(k1.subsection_name == null, "k1 no subsection");
    assertTrue(strEq(k1.value_name, "bare"), "k1 value");

    const k2 = KeyRef.parseUnvalidated("remote.origin.url") ?? unreachable;
    assertTrue(strEq(k2.section_name, "remote"), "k2 section");
    assertTrue(strEq(k2.subsection_name.?, "origin"), "k2 subsection");
    assertTrue(strEq(k2.value_name, "url"), "k2 value");

    const k3 = KeyRef.parseUnvalidated("url.https://example.com.insteadOf") ?? unreachable;
    assertTrue(strEq(k3.section_name, "url"), "k3 section");
    assertTrue(strEq(k3.subsection_name.?, "https://example.com"), "k3 multi-dot subsection");
    assertTrue(strEq(k3.value_name, "insteadOf"), "k3 value");

    assertTrue(KeyRef.parseUnvalidated("nodot") == null, "nodot rejected");

    const sk1 = SectionKeyRef.parse("remote.origin") ?? unreachable;
    assertTrue(strEq(sk1.section_name, "remote"), "sk1 section");
    assertTrue(strEq(sk1.subsection_name.?, "origin"), "sk1 sub");
}

fn testValueNormalization(alloc: std.mem.Allocator) {
    let cow1 = normalizeCow(alloc, "\"hello world\"") ?? unreachable;
    defer cow1.deinit(alloc);
    assertTrue(!cow1.isOwned(), "simple quoted borrows");
    assertTrue(strEq(cow1.bytes, "hello world"), "strips enclosing quotes");

    const n2 = normalize(alloc, "hello \"world\\\"\"") ?? unreachable;
    defer alloc.free(n2);
    assertTrue(strEq(n2, "hello world\""), "unescapes embedded quotes");

    const n3 = normalize(alloc, "a\\nb\\tc\\bd\\\\e") ?? unreachable;
    defer alloc.free(n3);
    assertTrue(strEq(n3, "a\nb\tc\x08d\\e"), "unescapes \\n \\t \\b \\\\");

    const esc1 = escapeValue(alloc, " leading") ?? unreachable;
    defer alloc.free(esc1);
    assertTrue(strEq(esc1, "\" leading\""), "quotes leading space");

    const esc2 = escapeValue(alloc, "val # comment") ?? unreachable;
    defer alloc.free(esc2);
    assertTrue(strEq(esc2, "\"val # comment\""), "quotes comment indicator");

    assertTrue(needsQuoting("a;b"), "needsQuoting semicolon");
    assertTrue(!needsQuoting("plain"), "plain does not need quoting");
    assertTrue(isValidSubsection("origin"), "valid subsection");
    assertTrue(!isValidSubsection("bad\nline"), "newline invalid in subsection");
    assertTrue(isValidSectionName("core-1"), "valid section name");
    assertTrue(isValidValueName("auto-crlf"), "valid value name");
    assertTrue(!isValidValueName("1bad"), "value name must start with alpha");

    const sn1 = SectionName.fromStrUnchecked("Core");
    const sn2 = SectionName.fromStrUnchecked("core");
    assertTrue(sn1.eql(sn2), "SectionName case-insensitive");
    assertTrue(sn1.hash() == sn2.hash(), "SectionName hash case-insensitive");

    const vn1 = ValueName.fromStrUnchecked("AutoCRLF");
    const vn2 = ValueName.fromStrUnchecked("autocrlf");
    assertTrue(vn1.eql(vn2), "ValueName case-insensitive");
}

fn testParseEventsAndFormat(alloc: std.mem.Allocator) {
    const sample =
        "\xEF\xBB\xBF# leading comment\n" ++
        "[core]\n" ++
        "\teditor = vim\n" ++
        "\tbare\n" ++
        "\tmulti = hello \\\n" ++
        "    world\n" ++
        "[remote \"origin\"]\n" ++
        "\turl = https://example.com/gitoxide.git ; inline\n" ++
        "[legacy.SubSec]\n" ++
        "\tkey = val\n";

    let ev_res = Events.fromStr(alloc, sample);
    assertTrue(ev_res.isOk(), "Events.fromStr succeeds");
    defer ev_res.value.deinit(alloc);

    assertTrue(ev_res.value.sectionsLen() == 3, "parsed 3 sections");
    assertTrue(ev_res.value.frontmatterLen() >= 2, "parsed frontmatter comment+newline");

    const rebuilt = ev_res.value.toOwnedBytes(alloc) ?? unreachable;
    defer alloc.free(rebuilt);
    assertTrue(strEq(rebuilt, sample[3..]), "lossless round-trip without BOM");

    // Parse error check
    let bad_res = Events.fromStr(alloc, "[core]\n\tkey = \"unterminated\n");
    assertTrue(!bad_res.isOk(), "unterminated quote fails");
    assertTrue(bad_res.err.lineNumber() == 2, "error on line 2");
    bad_res.err.deinit(alloc);

    // Format normalization
    const messy = "[core]\n   a=1   \n\n\n   b   =   2\n";
    let fmt_opts = FormatOptions.defaultOptions();
    fmt_opts.max_consecutive_blank_lines = 1;
    let fmt_res = formatNormalize(alloc, messy, fmt_opts);
    assertTrue(fmt_res.isOk(), "formatNormalize succeeds");
    defer fmt_res.deinit(alloc);
    assertTrue(strEq(fmt_res.bytes.?, "[core]\n\ta = 1\n\n\tb = 2\n"), "formatted output matches");

    let pfmt_res = parseFormatNormalize(alloc, "[core]\n\ta=1\n", ParseFormatOptions.defaultOptions());
    assertTrue(pfmt_res.isOk(), "parseFormatNormalize succeeds");
    defer pfmt_res.deinit(alloc);
    assertTrue(strEq(pfmt_res.bytes.?, "[core]\n  a = 1\n"), "parseFormatNormalize uses 2 spaces");
}

fn testFileAccessAndMutation(alloc: std.mem.Allocator) {
    const sample =
        "[core]\n" ++
        "\teditor = vim\n" ++
        "\tbare = false\n" ++
        "\timplicitFlag\n" ++
        "\tpackSize = 10k\n" ++
        "\ta = first\n" ++
        "[core]\n" ++
        "\ta = second\n" ++
        "\ta = third\n" ++
        "[remote \"origin\"]\n" ++
        "\turl = https://example.com/gitoxide.git\n" ++
        "[color \"status\"]\n" ++
        "\tadded = brightgreen bold\n" ++
        "[paths]\n" ++
        "\texcludes = :(optional)~/.gitignore\n";

    let f_res = File.fromStr(alloc, sample);
    assertTrue(f_res.isOk(), "File.fromStr succeeds");
    defer f_res.deinit();
    let cfg = &f_res.file.?;

    // String & raw lookups
    const ed = cfg.string("core.editor") ?? unreachable;
    defer alloc.free(ed);
    assertTrue(strEq(ed, "vim"), "core.editor == vim");

    const last_a = cfg.string("core.a") ?? unreachable;
    defer alloc.free(last_a);
    assertTrue(strEq(last_a, "third"), "last-one-wins core.a == third");

    let all_a = cfg.strings("core.a") ?? unreachable;
    defer {
        for (i of 0..all_a.items.len) alloc.free(all_a.items[i]);
        all_a.deinit(alloc);
    }
    assertTrue(all_a.items.len == 3, "core.a has 3 values");
    assertTrue(strEq(all_a.items[0], "first"), "a[0] == first");
    assertTrue(strEq(all_a.items[1], "second"), "a[1] == second");
    assertTrue(strEq(all_a.items[2], "third"), "a[2] == third");

    // Booleans (explicit and implicit)
    const bare_res = cfg.boolean("core.bare");
    assertTrue(bare_res.isOk() && bare_res.value.? == false, "core.bare == false");

    const imp_bool = cfg.boolean("core.implicitFlag");
    assertTrue(imp_bool.isOk() && imp_bool.value.? == true, "implicitFlag == true");

    let imp_str = cfg.stringImplicit("core.implicitFlag");
    defer imp_str.deinit(alloc);
    assertTrue(imp_str.found && imp_str.value == null, "stringImplicit sees implicit key");

    // Integer with suffix
    const pack_res = cfg.integer("core.packSize");
    assertTrue(pack_res.isOk() && pack_res.value.? == 10240, "core.packSize == 10k == 10240");

    // Color
    const col_res = cfg.color("color.status.added");
    assertTrue(col_res.isOk() && col_res.value != null, "color parsed");
    assertTrue(col_res.value.?.foreground.?.eql(ColorName.brightGreen()), "color fg brightgreen");

    // Path
    let p_opt = cfg.path("paths.excludes") ?? unreachable;
    defer p_opt.deinit(alloc);
    assertTrue(p_opt.path.is_optional, "path is optional");
    assertTrue(strEq(p_opt.path.value, "~/.gitignore"), "path value");

    // Mutation: setRawValue (operates on the last matching [core] section per upstream gix-config)
    let prev_a = cfg.setRawValue("core.a", "fourth");
    assertTrue(prev_a.isOk() && strEq(prev_a.value.?, "third"), "setRawValue returns previous third");
    prev_a.deinit(alloc);

    let prev = cfg.setRawValue("core.editor", "nvim");
    assertTrue(prev.isOk() && prev.value == null, "setRawValue appends editor in last [core]");
    prev.deinit(alloc);

    const ed2 = cfg.string("core.editor") ?? unreachable;
    defer alloc.free(ed2);
    assertTrue(strEq(ed2, "nvim"), "core.editor updated to nvim");

    // Mutation: newSection & SectionMut
    let ns = cfg.newSection("user", null);
    assertTrue(ns.isOk(), "newSection user");
    assertTrue(ns.section.?.push("name", "Antigravity").isOk(), "push user.name");
    assertTrue(ns.section.?.pushWithComment("email", "bot@example.com", "primary").isOk(), "pushWithComment");
    ns.deinit();

    const uname = cfg.string("user.name") ?? unreachable;
    defer alloc.free(uname);
    assertTrue(strEq(uname, "Antigravity"), "user.name == Antigravity");

    // Mutation: MultiValueMut
    let mv_res = cfg.rawValuesMut("core.a");
    assertTrue(mv_res.isOk(), "rawValuesMut core.a");
    assertTrue(mv_res.multi.?.len() == 3, "multivar len 3");
    assertTrue(mv_res.multi.?.setAll("x").isOk(), "setAll x");
    mv_res.deinit();

    let all_a2 = cfg.strings("core.a") ?? unreachable;
    defer {
        for (i of 0..all_a2.items.len) alloc.free(all_a2.items[i]);
        all_a2.deinit(alloc);
    }
    assertTrue(strEq(all_a2.items[0], "x") && strEq(all_a2.items[2], "x"), "all core.a updated to x");

    // Mutation: renameSection & removeSection & pushSection
    assertTrue(cfg.renameSection("remote", "origin", "remote", "upstream").isOk(), "renameSection");
    const up_url = cfg.string("remote.upstream.url") ?? unreachable;
    defer alloc.free(up_url);
    assertTrue(strEq(up_url, "https://example.com/gitoxide.git"), "renamed remote URL accessible");

    let removed = cfg.removeSection("user", null) ?? unreachable;
    assertTrue(cfg.string("user.name") == null, "removed section no longer present");
    let pushed = cfg.pushSection(&removed);
    assertTrue(pushed.isOk(), "pushSection re-inserts section");
    pushed.deinit();
    const uname2 = cfg.string("user.name") ?? unreachable;
    defer alloc.free(uname2);
    assertTrue(strEq(uname2, "Antigravity"), "re-inserted user.name restored");

    // Semantic equality
    const serialized = cfg.toBstring(alloc) ?? unreachable;
    defer alloc.free(serialized);
    let reparsed = File.fromStr(alloc, serialized);
    assertTrue(reparsed.isOk(), "reparsed serialized config");
    defer reparsed.deinit();
    assertTrue(cfg.eql(&reparsed.file.?), "round-trip semantic equality");

    // Metadata trust filter
    let untrusted = File.new(alloc, Metadata.fromSource(Source.Local).withTrust(Trust.Reduced));
    defer untrusted.deinit();
    let set_u = untrusted.setRawValue("core.editor", "evil");
    set_u.deinit(alloc);
    assertTrue(cfg.append(&untrusted).isOk(), "append untrusted file");
    const ed_all = cfg.string("core.editor") ?? unreachable;
    defer alloc.free(ed_all);
    assertTrue(strEq(ed_all, "evil"), "unfiltered sees appended untrusted value");
    const ed_trusted = cfg.stringFilter("core.editor", acceptFullTrustMeta) ?? unreachable;
    defer alloc.free(ed_trusted);
    assertTrue(strEq(ed_trusted, "nvim"), "trust filter skips reduced-trust section");
}

fn testEnvAndConditionalIncludes(alloc: std.mem.Allocator) {
    // fromEnvWithLookup
    let env_res = File.fromEnvWithLookup(alloc, InitOptions.defaultOptions(), mockEnvLookup);
    assertTrue(env_res.isOk() && env_res.file != null, "fromEnvWithLookup succeeded");
    defer env_res.deinit();
    const env_name = env_res.file.?.string("user.name") ?? unreachable;
    defer alloc.free(env_name);
    assertTrue(strEq(env_name, "Alice Env"), "env user.name");
    const env_url = env_res.file.?.string("remote.origin.url") ?? unreachable;
    defer alloc.free(env_url);
    assertTrue(strEq(env_url, "https://env.example.com/repo.git"), "env remote.origin.url");

    // Conditional matchers
    const b_ctx = ConditionalContext {
        git_dir: "/work/myrepo/.git",
        branch_name: "refs/heads/feature/login",
    };
    assertTrue(onbranchMatches(alloc, "feature/", b_ctx), "onbranch trailing slash matches");
    assertTrue(!onbranchMatches(alloc, "main", b_ctx), "onbranch main does not match");
    assertTrue(hasconfigMatches(&env_res.file.?.storage, "remote.*.url:https://env.example.com/*"), "hasconfig matches");

    const inc_opts = IncludeOptions.follow(
        InterpolateContext { git_install_dir: null, home_dir: "/home/tester", home_for_user: null },
        b_ctx,
    );
    const gd_match = includeConditionMatch(alloc, "gitdir:/work/myrepo/", null, &env_res.file.?.storage, inc_opts);
    assertTrue(gd_match.isOk() && gd_match.matched, "gitdir condition matches");

    const gdi_match = includeConditionMatch(alloc, "gitdir/i:/WORK/MYREPO/", null, &env_res.file.?.storage, inc_opts);
    assertTrue(gdi_match.isOk() && gdi_match.matched, "gitdir/i case-insensitive matches");

    const rp = resolveIncludePath(alloc, "extra.inc", "/tmp/base/config", inc_opts);
    assertTrue(rp.isOk() && rp.path != null, "resolveIncludePath relative");
    assertTrue(strEq(rp.path.?, "/tmp/base/extra.inc"), "relative include resolved against config parent");
    alloc.free(rp.path.?);

    // Real filesystem include.path + includeIf resolution (using Zig 0.17 std.Io.Dir)
    const io = std.Io.Threaded.global_single_threaded.io();
    const test_dir = "/tmp/gix_config_cp_test";
    std.Io.Dir.createDirPath(.cwd(), io, test_dir) catch {};

    const inc_file_path = "/tmp/gix_config_cp_test/included.gitconfig";
    const main_file_path = "/tmp/gix_config_cp_test/main.gitconfig";
    defer {
        std.Io.Dir.deleteFile(.cwd(), io, inc_file_path) catch {};
        std.Io.Dir.deleteFile(.cwd(), io, main_file_path) catch {};
        std.Io.Dir.deleteDir(.cwd(), io, test_dir) catch {};
    }

    const inc_content = "[core]\n\teditor = included-ed\n[extra]\n\tfromInclude = yes\n";
    {
        const f = std.Io.Dir.createFile(.cwd(), io, inc_file_path, .{ .truncate = true }) catch unreachable;
        defer f.close(io);
        f.writeStreamingAll(io, inc_content) catch unreachable;
    }
    const main_content =
        "[core]\n" ++
        "\teditor = base-ed\n" ++
        "[include]\n" ++
        "\tpath = included.gitconfig\n";
    {
        const f = std.Io.Dir.createFile(.cwd(), io, main_file_path, .{ .truncate = true }) catch unreachable;
        defer f.close(io);
        f.writeStreamingAll(io, main_content) catch unreachable;
    }

    const meta = Metadata.fromSource(Source.Local).atBorrowed(main_file_path);
    const init_opts = InitOptions {
        includes: IncludeOptions.follow(
            InterpolateContext { git_install_dir: null, home_dir: "/home/tester", home_for_user: null },
            b_ctx,
        ),
        lossy: false,
        ignore_io_errors: false,
    };
    let loaded = File.fromBytesOwned(alloc, main_content, meta, init_opts);
    assertTrue(loaded.isOk(), "File.fromBytesOwned with include succeeded");
    defer loaded.deinit();

    const inc_ed = loaded.file.?.string("core.editor") ?? unreachable;
    defer alloc.free(inc_ed);
    assertTrue(strEq(inc_ed, "included-ed"), "included file overrode core.editor");

    const inc_flag = loaded.file.?.boolean("extra.fromInclude");
    assertTrue(inc_flag.isOk() && inc_flag.value.? == true, "extra.fromInclude == true");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    testSourceAndKeys(alloc);
    testValueNormalization(alloc);
    testParseEventsAndFormat(alloc);
    testFileAccessAndMutation(alloc);
    testEnvAndConditionalIncludes(alloc);
    std.debug.print("testPkgGixConfig: ALL TESTS PASSED\n", .{});
}
