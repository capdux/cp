// cfg(...) expression parser and target triple evaluator for system-deps
// Mirrors cfg-expr / Rust target predicate evaluation used in Cargo.toml metadata.

const std = @import("std");
import { ManagedVec } from "cap:col";

pub struct TargetInfo {
    pub triple: []const u8;
    pub arch: []const u8;
    pub os: []const u8;
    pub env: []const u8;
    pub vendor: []const u8;
    pub family_unix: bool;
    pub family_windows: bool;
    pub pointer_width: []const u8;
    pub endian: []const u8;

    pub static fn fromTriple(triple: []const u8): TargetInfo {
        let arch: []const u8 = "x86_64";
        let vendor: []const u8 = "unknown";
        let os: []const u8 = "linux";
        let env: []const u8 = "";

        let parts_buf: [4][]const u8 = .{ "", "", "", "" };
        let count: usize = 0;
        let it = std.mem.splitScalar(u8, triple, '-');
        while (seg := it.next()) {
            if (count < 4) {
                parts_buf[count] = seg;
                count += 1;
            }
        }

        if (count >= 1) {
            arch = normalizeArch(parts_buf[0]);
        }
        if (count == 2) {
            os = normalizeOs(parts_buf[1]);
        } else if (count == 3) {
            vendor = parts_buf[1];
            os = normalizeOs(parts_buf[2]);
            if (std.mem.eql(u8, parts_buf[2], "gnueabi") || std.mem.eql(u8, parts_buf[2], "gnueabihf")) {
                os = "linux";
                env = "gnu";
            }
        } else if (count >= 4) {
            vendor = parts_buf[1];
            os = normalizeOs(parts_buf[2]);
            env = normalizeEnv(parts_buf[3]);
        }

        const is_windows = std.mem.eql(u8, os, "windows");
        const is_unix = std.mem.eql(u8, os, "linux")
            || std.mem.eql(u8, os, "macos")
            || std.mem.eql(u8, os, "ios")
            || std.mem.eql(u8, os, "freebsd")
            || std.mem.eql(u8, os, "netbsd")
            || std.mem.eql(u8, os, "openbsd")
            || std.mem.eql(u8, os, "dragonfly")
            || std.mem.eql(u8, os, "android")
            || std.mem.eql(u8, os, "solaris")
            || std.mem.eql(u8, os, "illumos")
            || std.mem.eql(u8, os, "haiku")
            || std.mem.eql(u8, os, "redox");

        const ptr_width: []const u8 = if (std.mem.eql(u8, arch, "x86")
            || std.mem.eql(u8, arch, "arm")
            || std.mem.eql(u8, arch, "wasm32")
            || std.mem.eql(u8, arch, "mips")
            || std.mem.eql(u8, arch, "powerpc")
            || std.mem.eql(u8, arch, "riscv32"))
            "32"
        else
            "64";

        const endian: []const u8 = if (std.mem.eql(u8, arch, "s390x")
            || std.mem.eql(u8, arch, "powerpc")
            || std.mem.eql(u8, arch, "sparc")
            || std.mem.eql(u8, arch, "sparc64"))
            "big"
        else
            "little";

        return TargetInfo{
            .triple = triple,
            .arch = arch,
            .os = os,
            .env = env,
            .vendor = vendor,
            .family_unix = is_unix,
            .family_windows = is_windows,
            .pointer_width = ptr_width,
            .endian = endian,
        };
    }

    pub static fn hostDefault(): TargetInfo {
        return TargetInfo.fromTriple("x86_64-unknown-linux-gnu");
    }
}

fn normalizeArch(raw: []const u8): []const u8 {
    if (std.mem.eql(u8, raw, "i686") || std.mem.eql(u8, raw, "i586") || std.mem.eql(u8, raw, "i386")) {
        return "x86";
    }
    if (std.mem.startsWith(u8, raw, "armv7") || std.mem.startsWith(u8, raw, "armv6") || std.mem.startsWith(u8, raw, "thumbv7")) {
        return "arm";
    }
    if (std.mem.eql(u8, raw, "arm64")) {
        return "aarch64";
    }
    if (std.mem.startsWith(u8, raw, "riscv64")) {
        return "riscv64";
    }
    if (std.mem.startsWith(u8, raw, "riscv32")) {
        return "riscv32";
    }
    return raw;
}

fn normalizeOs(raw: []const u8): []const u8 {
    if (std.mem.eql(u8, raw, "darwin")) {
        return "macos";
    }
    if (std.mem.startsWith(u8, raw, "freebsd")) {
        return "freebsd";
    }
    if (std.mem.startsWith(u8, raw, "netbsd")) {
        return "netbsd";
    }
    if (std.mem.startsWith(u8, raw, "openbsd")) {
        return "openbsd";
    }
    if (std.mem.startsWith(u8, raw, "ios")) {
        return "ios";
    }
    return raw;
}

fn normalizeEnv(raw: []const u8): []const u8 {
    if (std.mem.startsWith(u8, raw, "gnu")) {
        return "gnu";
    }
    if (std.mem.startsWith(u8, raw, "musl")) {
        return "musl";
    }
    if (std.mem.startsWith(u8, raw, "msvc")) {
        return "msvc";
    }
    if (std.mem.startsWith(u8, raw, "android")) {
        return "";
    }
    return raw;
}

pub enum CfgNodeKind {
    Ident,
    KeyValue,
    All,
    Any,
    Not,
}

pub struct CfgNode {
    pub kind: CfgNodeKind;
    pub key: []u8;
    pub val: []u8;
    pub children: ManagedVec<*CfgNode>;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) {
            unsafe { alloc.free(_.key); }
            _.key = "";
        }
        if (_.val.len > 0) {
            unsafe { alloc.free(_.val); }
            _.val = "";
        }
        for (ch of _.children.items) {
            ch.deinit(alloc);
            unsafe { alloc.destroy(ch); }
        }
        _.children.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !*CfgNode {
        let node = try unsafe { alloc.create(CfgNode) };
        node.* = CfgNode{
            .kind = _.kind,
            .key = if (_.key.len > 0) try unsafe { alloc.dupe(u8, _.key) } else "",
            .val = if (_.val.len > 0) try unsafe { alloc.dupe(u8, _.val) } else "",
            .children = ManagedVec<*CfgNode>.init(alloc),
        };
        errdefer {
            node.deinit(alloc);
            unsafe { alloc.destroy(node); }
        }
        for (ch of _.children.items) {
            const c = try ch.clone(alloc);
            try node.children.push(c);
        }
        return node;
    }

    pub fn eval(target: TargetInfo): !bool {
        switch (_.kind) {
            CfgNodeKind.Ident => {
                if (std.mem.eql(u8, _.key, "unix")) {
                    return target.family_unix;
                }
                if (std.mem.eql(u8, _.key, "windows")) {
                    return target.family_windows;
                }
                return error.UnsupportedCfgPredicate;
            },
            CfgNodeKind.KeyValue => {
                if (std.mem.eql(u8, _.key, "target_os")) {
                    return std.mem.eql(u8, target.os, _.val);
                }
                if (std.mem.eql(u8, _.key, "target_arch")) {
                    return std.mem.eql(u8, target.arch, _.val);
                }
                if (std.mem.eql(u8, _.key, "target_env")) {
                    return std.mem.eql(u8, target.env, _.val);
                }
                if (std.mem.eql(u8, _.key, "target_vendor")) {
                    return std.mem.eql(u8, target.vendor, _.val);
                }
                if (std.mem.eql(u8, _.key, "target_endian")) {
                    return std.mem.eql(u8, target.endian, _.val);
                }
                if (std.mem.eql(u8, _.key, "target_pointer_width")) {
                    return std.mem.eql(u8, target.pointer_width, _.val);
                }
                if (std.mem.eql(u8, _.key, "target_family")) {
                    if (std.mem.eql(u8, _.val, "unix")) {
                        return target.family_unix;
                    }
                    if (std.mem.eql(u8, _.val, "windows")) {
                        return target.family_windows;
                    }
                    return false;
                }
                return error.UnsupportedCfgPredicate;
            },
            CfgNodeKind.All => {
                for (ch of _.children.items) {
                    const ok = try ch.eval(target);
                    if (!ok) {
                        return false;
                    }
                }
                return true;
            },
            CfgNodeKind.Any => {
                for (ch of _.children.items) {
                    const ok = try ch.eval(target);
                    if (ok) {
                        return true;
                    }
                }
                return false;
            },
            CfgNodeKind.Not => {
                if (_.children.items.len != 1) {
                    return error.InvalidCfgExpr;
                }
                const ok = try _.children.items[0].eval(target);
                return !ok;
            },
        }
    }
}

pub struct CfgExpression {
    pub raw: []u8;
    pub root: *CfgNode;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.raw.len > 0) {
            unsafe { alloc.free(_.raw); }
            _.raw = "";
        }
        _.root.deinit(alloc);
        unsafe { alloc.destroy(_.root); }
    }

    pub fn clone(alloc: std.mem.Allocator): !CfgExpression {
        return CfgExpression{
            .raw = try unsafe { alloc.dupe(u8, _.raw) },
            .root = try _.root.clone(alloc),
        };
    }

    pub fn eval(target: TargetInfo): !bool {
        return try _.root.eval(target);
    }
}

struct CfgParser {
    src: []const u8;
    pos: usize;
    alloc: std.mem.Allocator;

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn isIdentChar(c: u8): bool {
        return (c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9')
            || c == '_'
            || c == '-';
    }

    fn parseIdent(*_): ![]const u8 {
        _.skipWs();
        const start = _.pos;
        while (_.pos < _.src.len && _.isIdentChar(_.src[_.pos])) {
            _.pos += 1;
        }
        if (_.pos == start) {
            return error.InvalidCfgExpr;
        }
        return _.src[start.._.pos];
    }

    fn parseQuotedString(*_): ![]const u8 {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return error.InvalidCfgExpr;
        }
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.src.len && _.src[_.pos] != '"') {
            _.pos += 1;
        }
        if (_.pos >= _.src.len) {
            return error.InvalidCfgExpr;
        }
        const s = _.src[start.._.pos];
        _.pos += 1;
        return s;
    }

    fn parseExpr(*_): !*CfgNode {
        _.skipWs();
        const ident = try _.parseIdent();
        _.skipWs();

        if (_.pos < _.src.len && _.src[_.pos] == '(') {
            let kind: CfgNodeKind = undefined;
            if (std.mem.eql(u8, ident, "all")) {
                kind = CfgNodeKind.All;
            } else if (std.mem.eql(u8, ident, "any")) {
                kind = CfgNodeKind.Any;
            } else if (std.mem.eql(u8, ident, "not")) {
                kind = CfgNodeKind.Not;
            } else {
                return error.InvalidCfgExpr;
            }

            _.pos += 1; // '('
            let node = try unsafe { _.alloc.create(CfgNode) };
            node.* = CfgNode{
                .kind = kind,
                .key = "",
                .val = "",
                .children = ManagedVec<*CfgNode>.init(_.alloc),
            };
            errdefer {
                node.deinit(_.alloc);
                unsafe { _.alloc.destroy(node); }
            }

            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ')') {
                _.pos += 1;
                if (kind == CfgNodeKind.Not) {
                    return error.InvalidCfgExpr;
                }
                return node;
            }

            while (true) {
                const child = try _.parseExpr();
                try node.children.push(child);
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return error.InvalidCfgExpr;
                }
                if (_.src[_.pos] == ',') {
                    _.pos += 1;
                    _.skipWs();
                    if (_.pos < _.src.len && _.src[_.pos] == ')') {
                        _.pos += 1;
                        break;
                    }
                    continue;
                }
                if (_.src[_.pos] == ')') {
                    _.pos += 1;
                    break;
                }
                return error.InvalidCfgExpr;
            }

            if (kind == CfgNodeKind.Not && node.children.items.len != 1) {
                return error.InvalidCfgExpr;
            }
            return node;
        }

        if (_.pos < _.src.len && _.src[_.pos] == '=') {
            _.pos += 1;
            const val = try _.parseQuotedString();
            let node = try unsafe { _.alloc.create(CfgNode) };
            node.* = CfgNode{
                .kind = CfgNodeKind.KeyValue,
                .key = try unsafe { _.alloc.dupe(u8, ident) },
                .val = try unsafe { _.alloc.dupe(u8, val) },
                .children = ManagedVec<*CfgNode>.init(_.alloc),
            };
            return node;
        }

        let node = try unsafe { _.alloc.create(CfgNode) };
        node.* = CfgNode{
            .kind = CfgNodeKind.Ident,
            .key = try unsafe { _.alloc.dupe(u8, ident) },
            .val = "",
            .children = ManagedVec<*CfgNode>.init(_.alloc),
        };
        return node;
    }
}

pub fn parseCfgExpr(alloc: std.mem.Allocator, raw: []const u8): !CfgExpression {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    let inner = trimmed;
    if (std.mem.startsWith(u8, trimmed, "cfg(") && std.mem.endsWith(u8, trimmed, ")")) {
        inner = trimmed[4 .. trimmed.len - 1];
    }

    let parser = CfgParser{
        .src = inner,
        .pos = 0,
        .alloc = alloc,
    };
    let root = try parser.parseExpr();
    errdefer {
        root.deinit(alloc);
        unsafe { alloc.destroy(root); }
    }
    parser.skipWs();
    if (parser.pos != parser.src.len) {
        return error.InvalidCfgExpr;
    }

    return CfgExpression{
        .raw = try unsafe { alloc.dupe(u8, trimmed) },
        .root = root,
    };
}
