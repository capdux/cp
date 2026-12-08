// `npx` / `npm exec` CLI parser, package-to-bin resolver, PATH builder, and `npm-prefix` helper.
// Ported from npm@12.2.3 (bin/npx-cli.js, bin/npm-prefix.js, lib/commands/exec.js, @npmcli/libnpmexec).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    PackageManifest,
    CommandResult,
} from "./types.cp";
import { parsePackageSpec } from "./spec.cp";
import { hashCacheKeySha256 } from "./cache_store.cp";

pub const MAX_NPX_PACKAGES: usize = 16;
pub const MAX_NPX_ARGS: usize = 32;

pub enum NpxPromptPolicy {
    prompt_user,
    auto_yes,
    auto_no,
}

pub struct NpxInvocation {
    pub packages: [MAX_NPX_PACKAGES]MedStr = std.mem.zeroes([MAX_NPX_PACKAGES]MedStr),
    pub package_count: usize = 0,
    pub command: MedStr = MedStr{},
    pub args: [MAX_NPX_ARGS]MedStr = std.mem.zeroes([MAX_NPX_ARGS]MedStr),
    pub arg_count: usize = 0,
    pub call_shell: LongStr = LongStr{},
    pub prompt_policy: NpxPromptPolicy = .prompt_user,
    pub quiet: bool = false,
    pub offline: bool = false,
    pub no_install: bool = false,
    pub valid: bool = true,
    pub error_msg: MedStr = MedStr{},

    pub fn addPackage(*_, pkg: []const u8): bool {
        if (_.package_count >= MAX_NPX_PACKAGES) return false;
        _.packages[_.package_count] = MedStr.from(pkg);
        _.package_count += 1;
        return true;
    }

    pub fn addArg(*_, arg: []const u8): bool {
        if (_.arg_count >= MAX_NPX_ARGS) return false;
        _.args[_.arg_count] = MedStr.from(arg);
        _.arg_count += 1;
        return true;
    }
}

/// Parses `npx` CLI arguments (`-y`, `--yes`, `--no`, `-p/--package`, `-c/--call`, `-q`, `--offline`, `--`).
pub fn parseNpxArgs(argv: []const []const u8): NpxInvocation {
    let inv = NpxInvocation{};
    let seen_cmd = false;
    let after_dd = false;
    let i: usize = 0;

    while (i < argv.len) {
        const arg = argv[i];
        if (after_dd or seen_cmd) {
            if (!seen_cmd) {
                inv.command.set(arg);
                seen_cmd = true;
            } else {
                * = inv.addArg(arg);
            }
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "--")) {
            after_dd = true;
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "-y") or std.mem.eql(u8, arg, "--yes")) {
            inv.prompt_policy = .auto_yes;
        } else if (std.mem.eql(u8, arg, "--no")) {
            inv.prompt_policy = .auto_no;
            inv.no_install = true;
        } else if (std.mem.eql(u8, arg, "-q") or std.mem.eql(u8, arg, "--quiet")) {
            inv.quiet = true;
        } else if (std.mem.eql(u8, arg, "--offline")) {
            inv.offline = true;
        } else if (std.mem.eql(u8, arg, "-p") or std.mem.eql(u8, arg, "--package")) {
            if (i + 1 >= argv.len) {
                inv.valid = false;
                inv.error_msg.set("Missing package argument after -p/--package");
                return inv;
            }
            i += 1;
            * = inv.addPackage(argv[i]);
        } else if (std.mem.startsWith(u8, arg, "--package=")) {
            * = inv.addPackage(arg[10..]);
        } else if (std.mem.eql(u8, arg, "-c") or std.mem.eql(u8, arg, "--call")) {
            if (i + 1 >= argv.len) {
                inv.valid = false;
                inv.error_msg.set("Missing shell string after -c/--call");
                return inv;
            }
            i += 1;
            inv.call_shell.set(argv[i]);
        } else if (std.mem.startsWith(u8, arg, "--call=")) {
            inv.call_shell.set(arg[7..]);
        } else {
            inv.command.set(arg);
            seen_cmd = true;
        }
        i += 1;
    }

    if (inv.command.isEmpty() and inv.call_shell.isEmpty()) {
        inv.valid = false;
        inv.error_msg.set("npx requires a command or --call argument");
    }
    return inv;
}

pub enum BinResolutionSource {
    local_node_modules,
    ephemeral_cache,
    not_found,
}

pub struct BinResolution {
    pub source: BinResolutionSource = .not_found,
    pub bin_name: SmallStr = SmallStr{},
    pub bin_path: PathStr = PathStr{},
    pub cache_install_dir: PathStr = PathStr{},
    pub requires_install: bool = false,
}

/// Resolves an `npx` invocation against local `manifest.bins` or plans an ephemeral `_npx` cache install.
pub fn resolveNpxBin(inv: NpxInvocation, manifest: PackageManifest, local_prefix: []const u8, cache_dir: []const u8): BinResolution {
    let res = BinResolution{};
    const cmd = inv.command.slice();
    if (cmd.len == 0) return res;

    // Extract default bin name from package spec (e.g. "@scope/create-app@1.0.0" -> "create-app")
    const spec = parsePackageSpec(cmd);
    let default_bin = SmallStr{};
    if (!spec.name.isEmpty()) {
        const s = spec.name.slice();
        if (slash := std.mem.indexOfScalar(u8, s, '/')) {
            default_bin.set(s[slash + 1 ..]);
        } else {
            default_bin.set(s);
        }
    } else {
        default_bin.set(cmd);
    }
    res.bin_name = default_bin;

    // 1. Check local project bins when no explicit remote version/package override is requested
    if (inv.package_count == 0 and spec.raw_spec.isEmpty()) {
        let i: usize = 0;
        while (i < manifest.bin_count) {
            if (manifest.bins[i].name.eql(default_bin.slice())) {
                res.source = .local_node_modules;
                res.bin_path.set(local_prefix);
                if (!std.mem.endsWith(u8, res.bin_path.slice(), "/")) res.bin_path.appendByte('/');
                res.bin_path.append("node_modules/.bin/");
                res.bin_path.append(default_bin.slice());
                res.requires_install = false;
                return res;
            }
            i += 1;
        }
    }

    // 2. If --no was passed, refuse ephemeral installation
    if (inv.no_install) {
        res.source = .not_found;
        return res;
    }

    // 3. Plan ephemeral _npx cache installation directory
    let key_input = LongStr{};
    if (inv.package_count > 0) {
        let p: usize = 0;
        while (p < inv.package_count) {
            if (p > 0) key_input.appendByte('\n');
            key_input.append(inv.packages[p].slice());
            p += 1;
        }
    } else {
        key_input.set(cmd);
    }
    let h = SmallStr{};
    hashCacheKeySha256(key_input.slice(), &h);
    res.source = .ephemeral_cache;
    res.requires_install = true;
    res.cache_install_dir.set(cache_dir);
    if (!std.mem.endsWith(u8, res.cache_install_dir.slice(), "/")) res.cache_install_dir.appendByte('/');
    res.cache_install_dir.append("_npx/");
    res.cache_install_dir.append(if (h.len > 16) h.slice()[0..16] else h.slice());
    res.bin_path = res.cache_install_dir;
    res.bin_path.append("/node_modules/.bin/");
    res.bin_path.append(default_bin.slice());
    return res;
}

/// Builds the augmented `PATH` string prepending ancestor `node_modules/.bin` directories (mirrors `npm-run-path`).
pub fn buildNodeModulesPath(prefix: []const u8, existing_path: []const u8, out: *HugeStr) {
    out.clear();
    let cur = PathStr.from(prefix);
    while (cur.len > 0) {
        if (!out.isEmpty()) out.appendByte(':');
        out.append(cur.slice());
        if (!std.mem.endsWith(u8, cur.slice(), "/")) out.appendByte('/');
        out.append("node_modules/.bin");
        if (cur.eql("/")) break;
        if (slash := std.mem.lastIndexOfScalar(u8, cur.slice(), '/')) {
            if (slash == 0) {
                cur.set("/");
            } else {
                cur.len = slash;
            }
        } else {
            break;
        }
    }
    if (existing_path.len > 0) {
        if (!out.isEmpty()) out.appendByte(':');
        out.append(existing_path);
    }
}
