// packages/node-gyp/src/toolchain_env.cp
// Authentic node-gyp environment, cache-dir, binding.gyp, vswhere JSON, proxy, and POSIX tar helpers.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { trim, eqIgnoreCase } from "cap:ascii";
import { VsInstallation, majorToVsYear, yearToToolset, buildMsBuildPath } from "./find_visualstudio.cp";
import { isValidTarEntry } from "./commands.cp";

/// Platform identifier for devdir / toolchain resolution.
pub enum HostPlatform {
    Linux = 0,
    Darwin = 1,
    Win32 = 2,
    FreeBsd = 3,
    SunOs = 4,
    Aix = 5,
}

/// Environment snapshot passed to cache & toolchain resolvers.
pub struct EnvSnapshot {
    pub home: string = "";
    pub xdgCacheHome: string = "";
    pub localAppData: string = "";
    pub userProfile: string = "";
    pub npmConfigDevdir: string = "";
    pub npmConfigCache: string = "";
    pub httpProxy: string = "";
    pub httpsProxy: string = "";
    pub noProxy: string = "";
    pub gypDefines: string = "";
    pub procArch: string = "AMD64";
    pub procArchW6432: string = "";
}

/// Resolve node-gyp cache directory (`devDir`) matching `lib/node-gyp.js` & `env-paths`.
pub fn resolveDevDir(alloc: std.mem.Allocator, platform: HostPlatform, cliDevdir: string, env: EnvSnapshot): []u8! {
    if (cliDevdir.len > 0) return unsafe { alloc.dupe(u8, cliDevdir) };
    if (env.npmConfigDevdir.len > 0) return unsafe { alloc.dupe(u8, env.npmConfigDevdir) };

    switch (platform) {
        HostPlatform.Win32 => {
            if (env.localAppData.len > 0) {
                return std.fmt.allocPrint(alloc, "{s}\\node-gyp\\Cache", .{ env.localAppData });
            }
            if (env.userProfile.len > 0) {
                return std.fmt.allocPrint(alloc, "{s}\\AppData\\Local\\node-gyp\\Cache", .{ env.userProfile });
            }
            return unsafe { alloc.dupe(u8, ".node-gyp") };
        },
        HostPlatform.Darwin => {
            if (env.home.len > 0) {
                return std.fmt.allocPrint(alloc, "{s}/Library/Caches/node-gyp", .{ env.home });
            }
            return unsafe { alloc.dupe(u8, ".node-gyp") };
        },
        else => {
            if (env.xdgCacheHome.len > 0) {
                return std.fmt.allocPrint(alloc, "{s}/node-gyp", .{ env.xdgCacheHome });
            }
            if (env.home.len > 0) {
                return std.fmt.allocPrint(alloc, "{s}/.cache/node-gyp", .{ env.home });
            }
            return unsafe { alloc.dupe(u8, ".node-gyp") };
        },
    }
}

/// Detect Windows host CPU architecture (`lib/find-visualstudio.js`).
pub fn detectWindowsHostArch(env: EnvSnapshot): string {
    const raw = if (env.procArchW6432.len > 0) env.procArchW6432 else env.procArch;
    if (eqIgnoreCase(raw, "ARM64")) return "arm64";
    if (eqIgnoreCase(raw, "AMD64") || eqIgnoreCase(raw, "x64")) return "x64";
    if (eqIgnoreCase(raw, "x86") || eqIgnoreCase(raw, "ia32")) return "ia32";
    return "x64";
}

/// Normalize target arch aliases (`x86_64` -> `x64`, `aarch64` -> `arm64`, `x86` -> `ia32`).
pub fn normalizeNodeArch(arch: string): string {
    const s = trim(arch);
    if (eqIgnoreCase(s, "x86_64") || eqIgnoreCase(s, "amd64") || eqIgnoreCase(s, "x64")) return "x64";
    if (eqIgnoreCase(s, "aarch64") || eqIgnoreCase(s, "arm64")) return "arm64";
    if (eqIgnoreCase(s, "x86") || eqIgnoreCase(s, "i386") || eqIgnoreCase(s, "i686") || eqIgnoreCase(s, "ia32")) return "ia32";
    if (eqIgnoreCase(s, "armv7l") || eqIgnoreCase(s, "arm")) return "arm";
    if (eqIgnoreCase(s, "ppc64le") || eqIgnoreCase(s, "ppc64")) return "ppc64";
    if (eqIgnoreCase(s, "s390x")) return "s390x";
    if (eqIgnoreCase(s, "riscv64")) return "riscv64";
    return s;
}

/// Single key=value entry for `GYP_DEFINES`.
pub struct GypDefine {
    pub key: string = "";
    pub value: string = "";
}

/// Parse space-separated `GYP_DEFINES` string into key/value entries.
pub fn parseGypDefines(alloc: std.mem.Allocator, raw: string): std.ArrayListUnmanaged(GypDefine)! {
    let out: std.ArrayListUnmanaged(GypDefine) = .empty;
    errdefer out.deinit(alloc);

    let it = std.mem.tokenizeAny(u8, raw, " \t\r\n");
    while (tok := it.next()) {
        if (eqPos := std.mem.indexOfScalar(u8, tok, '=')) {
            const k = trim(tok[0..eqPos]);
            const v = trim(tok[eqPos + 1 ..]);
            if (k.len > 0) {
                try out.append(alloc, GypDefine{ key: k, value: v });
            }
        } else {
            try out.append(alloc, GypDefine{ key: tok, value: "1" });
        }
    }
    return out;
}

/// Format `GYP_DEFINES` list back into canonical space-separated string.
pub fn formatGypDefines(alloc: std.mem.Allocator, defs: []const GypDefine): []u8! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < defs.len) {
        if (i > 0) try out.appendByte(' ');
        try out.appendSlice(defs[i].key);
        try out.appendByte('=');
        try out.appendSlice(defs[i].value);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Parsed target entry from a `binding.gyp` file.
pub struct BindingGypTarget {
    pub targetName: string = "";
    pub targetType: string = "loadable_module";
    pub sources: std.ArrayListUnmanaged(string) = .empty,
    pub includeDirs: std.ArrayListUnmanaged(string) = .empty,
    pub defines: std.ArrayListUnmanaged(string) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sources.deinit(alloc);
        _.includeDirs.deinit(alloc);
        _.defines.deinit(alloc);
    }
}

/// Lightweight parser extracting target names and source files from `binding.gyp` text.
pub fn parseBindingGypTargets(alloc: std.mem.Allocator, raw: string): std.ArrayListUnmanaged(BindingGypTarget)! {
    let targets: std.ArrayListUnmanaged(BindingGypTarget) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < targets.items.len) {
            targets.items[k].deinit(alloc);
            k += 1;
        }
        targets.deinit(alloc);
    }

    let inSources = false;
    let inIncludes = false;
    let inDefines = false;
    let currentIdx: usize? = null;

    let lines = std.mem.splitScalar(u8, raw, '\n');
    while (rawLine := lines.next()) {
        const line = trim(rawLine);
        if (line.len == 0 || line[0] == '#') continue;

        if (std.mem.indexOf(u8, line, "target_name") != null) {
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const name = extractFirstQuoted(line[colon + 1 ..]);
                if (name.len > 0) {
                    try targets.append(alloc, BindingGypTarget{ targetName: name });
                    currentIdx = targets.items.len - 1;
                    inSources = false;
                    inIncludes = false;
                    inDefines = false;
                }
            }
            continue;
        }

        if (currentIdx == null) continue;
        const idx = currentIdx.?;

        if (std.mem.indexOf(u8, line, "\"type\"") != null || std.mem.indexOf(u8, line, "'type'") != null) {
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const tval = extractFirstQuoted(line[colon + 1 ..]);
                if (tval.len > 0) targets.items[idx].targetType = tval;
            }
            continue;
        }

        if (std.mem.indexOf(u8, line, "sources") != null && std.mem.indexOfScalar(u8, line, '[') != null) {
            inSources = true;
            inIncludes = false;
            inDefines = false;
            try collectQuotedItems(alloc, &targets.items[idx].sources, line, true);
            if (std.mem.indexOfScalar(u8, line, ']') != null) inSources = false;
            continue;
        }
        if (std.mem.indexOf(u8, line, "include_dirs") != null && std.mem.indexOfScalar(u8, line, '[') != null) {
            inSources = false;
            inIncludes = true;
            inDefines = false;
            try collectQuotedItems(alloc, &targets.items[idx].includeDirs, line, true);
            if (std.mem.indexOfScalar(u8, line, ']') != null) inIncludes = false;
            continue;
        }
        if (std.mem.indexOf(u8, line, "defines") != null && std.mem.indexOfScalar(u8, line, '[') != null) {
            inSources = false;
            inIncludes = false;
            inDefines = true;
            try collectQuotedItems(alloc, &targets.items[idx].defines, line, true);
            if (std.mem.indexOfScalar(u8, line, ']') != null) inDefines = false;
            continue;
        }

        if (inSources) {
            try collectQuotedItems(alloc, &targets.items[idx].sources, line, false);
            if (std.mem.indexOfScalar(u8, line, ']') != null) inSources = false;
        } else if (inIncludes) {
            try collectQuotedItems(alloc, &targets.items[idx].includeDirs, line, false);
            if (std.mem.indexOfScalar(u8, line, ']') != null) inIncludes = false;
        } else if (inDefines) {
            try collectQuotedItems(alloc, &targets.items[idx].defines, line, false);
            if (std.mem.indexOfScalar(u8, line, ']') != null) inDefines = false;
        }
    }
    return targets;
}

fn extractFirstQuoted(s: string): string {
    let i: usize = 0;
    while (i < s.len) {
        const q = s[i];
        if (q == '"' || q == '\'') {
            let j = i + 1;
            while (j < s.len && s[j] != q) {
                j += 1;
            }
            if (j < s.len) return s[i + 1 .. j];
            return "";
        }
        i += 1;
    }
    return "";
}

fn collectQuotedItems(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(string), line: string, afterBracket: bool): void! {
    let start: usize = 0;
    if (afterBracket) {
        if (b := std.mem.indexOfScalar(u8, line, '[')) {
            start = b + 1;
        } else {
            return;
        }
    }
    let i = start;
    while (i < line.len) {
        const ch = line[i];
        if (ch == ']') break;
        if (ch == '"' || ch == '\'') {
            let j = i + 1;
            while (j < line.len && line[j] != ch) {
                j += 1;
            }
            if (j < line.len) {
                const item = line[i + 1 .. j];
                if (item.len > 0) try list.append(alloc, item);
                i = j + 1;
                continue;
            }
            break;
        }
        i += 1;
    }
}

/// Parse `vswhere.exe -format json` output into `VsInstallation` entries (`lib/find-visualstudio.js`).
pub fn parseVsWhereJson(alloc: std.mem.Allocator, jsonText: string, isArm64Host: bool): std.ArrayListUnmanaged(VsInstallation)! {
    let out: std.ArrayListUnmanaged(VsInstallation) = .empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < jsonText.len) {
        const objStart = std.mem.indexOfPos(u8, jsonText, pos, "\"installationPath\"") orelse break;
        const pathVal = extractJsonStringValue(jsonText, objStart + "\"installationPath\"".len);
        const nextObj = std.mem.indexOfPos(u8, jsonText, objStart + 18, "\"installationPath\"") orelse jsonText.len;
        const block = jsonText[objStart..nextObj];

        let verVal: string = "";
        if (vPos := std.mem.indexOf(u8, block, "\"installationVersion\"")) {
            verVal = extractJsonStringValue(block, vPos + "\"installationVersion\"".len);
        }
        let sdkVal: string = "";
        if (sPos := std.mem.indexOf(u8, block, "\"windowsSdk\"")) {
            sdkVal = extractJsonStringValue(block, sPos + "\"windowsSdk\"".len);
        }

        let major: u32 = 0;
        if (dot := std.mem.indexOfScalar(u8, verVal, '.')) {
            major = std.fmt.parseInt(u32, verVal[0..dot], 10) catch 0;
        }
        const year = majorToVsYear(major);
        const toolset = yearToToolset(year);
        const hasVc = std.mem.indexOf(u8, block, "Microsoft.VisualStudio.Component.VC.Tools") != null ||
            std.mem.indexOf(u8, block, "\"hasVcTools\": true") != null;
        const hasMsBuild = std.mem.indexOf(u8, block, "Microsoft.Component.MSBuild") != null ||
            std.mem.indexOf(u8, block, "\"hasMsBuild\": true") != null;

        const msBuildPath = if (pathVal.len > 0 && year != 0)
            try buildMsBuildPath(alloc, pathVal, year, isArm64Host)
        else
            try unsafe { alloc.dupe(u8, "") };

        try out.append(alloc, VsInstallation{
            version: verVal,
            versionMajor: major,
            versionYear: year,
            path: pathVal,
            msBuild: msBuildPath,
            toolset: toolset,
            sdk: if (sdkVal.len > 0) sdkVal else "10.0.19041.0",
            hasVcTools: hasVc,
            hasMsBuild: hasMsBuild,
            hasWindowsSdk: true,
        });
        pos = nextObj;
    }
    return out;
}

fn extractJsonStringValue(text: string, startPos: usize): string {
    let i = startPos;
    while (i < text.len && text[i] != ':') i += 1;
    if (i >= text.len) return "";
    i += 1;
    while (i < text.len && (text[i] == ' ' || text[i] == '\t' || text[i] == '\n' || text[i] == '\r')) i += 1;
    if (i >= text.len || text[i] != '"') return "";
    i += 1;
    const start = i;
    while (i < text.len) {
        if (text[i] == '\\' && i + 1 < text.len) {
            i += 2;
            continue;
        }
        if (text[i] == '"') return text[start..i];
        i += 1;
    }
    return "";
}

/// Resolve effective proxy URL for a target download URL (`lib/download.js`).
pub fn resolveProxyUrl(targetUrl: string, env: EnvSnapshot, cliProxy: string): string {
    if (cliProxy.len > 0) return cliProxy;
    if (std.mem.startsWith(u8, targetUrl, "https://")) {
        if (env.httpsProxy.len > 0) return env.httpsProxy;
        if (env.httpProxy.len > 0) return env.httpProxy;
    } else if (std.mem.startsWith(u8, targetUrl, "http://")) {
        if (env.httpProxy.len > 0) return env.httpProxy;
    }
    return "";
}

/// Build HTTP User-Agent string matching `node-gyp` download requests.
pub fn buildUserAgent(alloc: std.mem.Allocator, nodeVersion: string, gypVersion: string): []u8! {
    return std.fmt.allocPrint(alloc, "node-gyp v{s} (node {s})", .{ gypVersion, nodeVersion });
}

/// Parsed POSIX ustar tar entry metadata (`lib/install.js` tarball extraction filter).
pub struct TarEntryMeta {
    pub rawPath: string = "";
    pub strippedPath: string = "";
    pub size: u64 = 0;
    pub typeFlag: u8 = '0';
    pub accepted: bool = false;
}

/// Strip `count` leading path components from a tar entry path (`strip: 1` in `node-gyp install`).
pub fn stripPathComponents(path: string, count: usize): string {
    let cur = path;
    let c: usize = 0;
    while (c < count) {
        if (slash := std.mem.indexOfScalar(u8, cur, '/')) {
            cur = cur[slash + 1 ..];
        } else {
            return "";
        }
        c += 1;
    }
    return cur;
}

/// Parse an octal field from a 512-byte POSIX tar header.
pub fn parseTarOctal(field: []const u8): u64 {
    let val: u64 = 0;
    let i: usize = 0;
    while (i < field.len) {
        const ch = field[i];
        if (ch == 0 || ch == ' ') {
            if (val > 0) break;
            i += 1;
            continue;
        }
        if (ch < '0' || ch > '7') break;
        val = (val << 3) | u64(ch - '0');
        i += 1;
    }
    return val;
}

/// Scan an in-memory POSIX ustar tar buffer and index entries filtered by `isValidTarEntry`.
pub fn indexTarEntries(alloc: std.mem.Allocator, tarBytes: []const u8, stripCount: usize): std.ArrayListUnmanaged(TarEntryMeta)! {
    let out: std.ArrayListUnmanaged(TarEntryMeta) = .empty;
    errdefer out.deinit(alloc);

    let offset: usize = 0;
    while (offset + 512 <= tarBytes.len) {
        const hdr = tarBytes[offset .. offset + 512];
        // Two consecutive zero blocks mark end-of-archive
        let allZero = true;
        let z: usize = 0;
        while (z < 512) {
            if (hdr[z] != 0) {
                allZero = false;
                break;
            }
            z += 1;
        }
        if (allZero) break;

        let nameEnd: usize = 0;
        while (nameEnd < 100 && hdr[nameEnd] != 0) nameEnd += 1;
        const rawPath = hdr[0..nameEnd];
        const size = parseTarOctal(hdr[124..136]);
        const typeFlag = hdr[156];
        const stripped = stripPathComponents(rawPath, stripCount);
        const accepted = isValidTarEntry(rawPath) && stripped.len > 0;

        try out.append(alloc, TarEntryMeta{
            rawPath: rawPath,
            strippedPath: stripped,
            size: size,
            typeFlag: typeFlag,
            accepted: accepted,
        });

        const blocks = (usize(size) + 511) / 512;
        offset += 512 + blocks * 512;
    }
    return out;
}

/// Rollback ledger tracking files created during `node-gyp install` for atomic cleanup on error.
pub struct InstallRollbackLedger {
    pub createdPaths: std.ArrayListUnmanaged(string);
    pub committed: bool;

    pub static fn init(): InstallRollbackLedger {
        return InstallRollbackLedger{
            createdPaths: .empty,
            committed: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.createdPaths.deinit(alloc);
    }

    pub fn record(*_, alloc: std.mem.Allocator, path: string): void! {
        try _.createdPaths.append(alloc, path);
    }

    pub fn commit(*_) {
        _.committed = true;
    }

    pub fn pendingCleanupCount(): usize {
        if (_.committed) return 0;
        return _.createdPaths.items.len;
    }
}
