import {
    parseTuple,
    matchTuple,
    compareTuples,
    parseTags,
    matchTags,
    compareTags,
    runtimeAgnostic,
    optionalPackageName,
    resolve,
    ResolveEnv,
    formatTargetInfo
} from "node-gyp-build-optional-packages";
import { exists, mkdir, writeFileSync, remove, rmdir } from "cap:fs";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    let t1 = (try parseTuple(allocator, "darwin-x64+arm64")) orelse return error.ExpectedTuple1;
    defer t1.deinit(allocator);
    let t2 = (try parseTuple(allocator, "darwin-arm64")) orelse return error.ExpectedTuple2;
    defer t2.deinit(allocator);
    if (!matchTuple(&t1, "darwin", "arm64")) return error.ExpectedMatch1;
    if (matchTuple(&t1, "linux", "arm64")) return error.ExpectedNoMatch;
    if (compareTuples(&t2, &t1) >= 0) return error.ExpectedSingleArchPreferred;

    const tagNapi = parseTags("node.napi.glibc.node") orelse return error.ExpectedNapi;
    const tagAbi = parseTags("node.abi127.glibc.node") orelse return error.ExpectedAbi;
    const env = ResolveEnv { platform: "linux", arch: "x64", runtime: "node", abi: "127", libc: "glibc" };
    if (!runtimeAgnostic(&tagNapi)) return error.ExpectedAgnostic;
    if (!matchTags(&tagNapi, &env) || !matchTags(&tagAbi, &env)) return error.ExpectedTagsMatch;
    if (compareTags(&tagAbi, &tagNapi, "node") >= 0) return error.ExpectedAbiPreferred;

    const optPkg = try optionalPackageName(allocator, "sharp", "linux", "x64");
    defer allocator.free(optPkg);
    if (!std.mem.eql(u8, optPkg, "@sharp/sharp-linux-x64")) return error.BadOptionalPkg;

    const root = "/tmp/cp_test_ngb_opt";
    const pb = "/tmp/cp_test_ngb_opt/prebuilds";
    const platDir = "/tmp/cp_test_ngb_opt/prebuilds/linux-x64";
    const f1 = "/tmp/cp_test_ngb_opt/prebuilds/linux-x64/node.napi.node";
    const f2 = "/tmp/cp_test_ngb_opt/prebuilds/linux-x64/node.abi127.glibc.node";
    if (!exists(root)) mkdir(root);
    if (!exists(pb)) mkdir(pb);
    if (!exists(platDir)) mkdir(platDir);
    writeFileSync(f1, "napi");
    writeFileSync(f2, "abi");
    defer {
        if (exists(f1)) remove(f1);
        if (exists(f2)) remove(f2);
        if (exists(platDir)) rmdir(platDir);
        if (exists(pb)) rmdir(pb);
        if (exists(root)) rmdir(root);
    }

    const found = (try resolve(allocator, root, &env)) orelse return error.ExpectedResolved;
    defer allocator.free(found);
    if (!std.mem.eql(u8, found, f2)) return error.ExpectedBestPrebuild;

    const info = try formatTargetInfo(allocator, &env);
    defer allocator.free(info);
    if (std.mem.indexOf(u8, info, "platform=linux") == null) return error.BadTargetInfo;
}
