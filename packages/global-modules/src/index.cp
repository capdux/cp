// Source: npm/global-modules@2.0.0 (https://github.com/jonschlinkert/global-modules, MIT) | Upstream LOC: 29 -> CP LOC: 30 (103.4%)
const std = @import("std");
import { PrefixEnv, getPrefix } from "../../global-prefix/src/index.cp";

pub fn isWinPlatform(env: PrefixEnv): bool {
    if (std.mem.eql(u8, env.platform, "win32")) return true;
    if (os := env.ostype) {
        return std.mem.eql(u8, os, "msys") || std.mem.eql(u8, os, "cygwin");
    }
    return false;
}

pub fn resolveModulesFromPrefix(alloc: std.mem.Allocator, prefix: []const u8, env: PrefixEnv): ![]u8 {
    if (isWinPlatform(env)) {
        const parts: [2][]const u8 = [prefix, "node_modules"];
        return try std.fs.path.resolve(alloc, &parts);
    }
    const parts: [2][]const u8 = [prefix, "lib/node_modules"];
    return try std.fs.path.resolve(alloc, &parts);
}

pub fn getGlobalModules(alloc: std.mem.Allocator, env: PrefixEnv): ![]u8 {
    const prefix = try getPrefix(alloc, env);
    defer { unsafe { alloc.free(prefix); } }
    return try resolveModulesFromPrefix(alloc, prefix, env);
}

pub fn getPath(alloc: std.mem.Allocator): ![]u8 {
    return try getGlobalModules(alloc, PrefixEnv.fromProcess());
}
