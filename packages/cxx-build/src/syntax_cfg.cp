// Conditional compilation (`#[cfg(...)]`) and attribute (`#[namespace]`, `#[cxx_name]`,
// `#[rust_name]`, `#[derive]`, `#[repr]`, `#[doc]`) parser & evaluator for CXX bridges.
// 1:1 port of dtolnay/cxx syntax/{cfg,attrs}.rs and bridge/cfg.rs.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { Atom, DeriveTrait, Doc, ForeignName, Namespace } from "./syntax_atom.cp";

pub enum CfgExprKind {
    Unconditional,
    Eq,
    All,
    Any,
    Not,
}

pub struct CfgExpr {
    pub kind: CfgExprKind;
    pub ident: []u8;
    pub value: ([]u8)?;
    pub children: ManagedVec<*CfgExpr>;

    pub static fn unconditional(): CfgExpr {
        return CfgExpr{
            .kind = CfgExprKind.Unconditional,
            .ident = "",
            .value = null,
            .children = ManagedVec<*CfgExpr>.init(std.heap.page_allocator),
        };
    }

    pub static fn eq(alloc: std.mem.Allocator, ident: []const u8, value: ([]const u8)?): !CfgExpr {
        return CfgExpr{
            .kind = CfgExprKind.Eq,
            .ident = try unsafe { alloc.dupe(u8, ident) },
            .value = if (value != null) try unsafe { alloc.dupe(u8, value.?) } else null,
            .children = ManagedVec<*CfgExpr>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ident.len > 0) {
            unsafe { alloc.free(_.ident); }
            _.ident = "";
        }
        if (v := _.value) {
            unsafe { alloc.free(v); }
            _.value = null;
        }
        for (ch of _.children.items) {
            ch.deinit(alloc);
            unsafe { alloc.destroy(ch); }
        }
        _.children.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !CfgExpr {
        let out = CfgExpr{
            .kind = _.kind,
            .ident = if (_.ident.len > 0) try unsafe { alloc.dupe(u8, _.ident) } else "",
            .value = if (_.value != null) try unsafe { alloc.dupe(u8, _.value.?) } else null,
            .children = ManagedVec<*CfgExpr>.init(alloc),
        };
        errdefer out.deinit(alloc);
        for (ch of _.children.items) {
            let child_ptr = try unsafe { alloc.create(CfgExpr) };
            child_ptr.* = try ch.clone(alloc);
            try out.children.push(child_ptr);
        }
        return out;
    }

    pub fn isUnconditional(): bool {
        return _.kind == CfgExprKind.Unconditional;
    }

    pub fn merge(*_, alloc: std.mem.Allocator, other: CfgExpr): !void {
        if (other.isUnconditional()) {
            return;
        }
        if (_.isUnconditional()) {
            _.deinit(alloc);
            _.* = try other.clone(alloc);
            return;
        }
        if (_.kind == CfgExprKind.All) {
            let child_ptr = try unsafe { alloc.create(CfgExpr) };
            child_ptr.* = try other.clone(alloc);
            if (_.children.buf.len == 0) _.children.alloc = alloc;
            try _.children.push(child_ptr);
            return;
        }
        let prev = try unsafe { alloc.create(CfgExpr) };
        prev.* = try _.clone(alloc);
        let next = try unsafe { alloc.create(CfgExpr) };
        next.* = try other.clone(alloc);
        _.deinit(alloc);
        _.* = CfgExpr{
            .kind = CfgExprKind.All,
            .ident = "",
            .value = null,
            .children = ManagedVec<*CfgExpr>.init(alloc),
        };
        try _.children.push(prev);
        try _.children.push(next);
    }

    pub fn eval(evaluator: CfgEvaluator): bool {
        switch (_.kind) {
            CfgExprKind.Unconditional => return true,
            CfgExprKind.Eq => return evaluator.matches(_.ident, _.value),
            CfgExprKind.All => {
                for (ch of _.children.items) {
                    if (!ch.eval(evaluator)) {
                        return false;
                    }
                }
                return true;
            },
            CfgExprKind.Any => {
                for (ch of _.children.items) {
                    if (ch.eval(evaluator)) {
                        return true;
                    }
                }
                return false;
            },
            CfgExprKind.Not => {
                if (_.children.items.len == 0) return true;
                return !_.children.items[0].eval(evaluator);
            },
        }
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(alloc);
        try _.writeTo(alloc, &buf);
        return try buf.toOwnedSlice();
    }

    fn writeTo(alloc: std.mem.Allocator, buf: *OwnedBytes): !void {
        * = alloc;
        switch (_.kind) {
            CfgExprKind.Unconditional => try buf.appendSlice("all()"),
            CfgExprKind.Eq => {
                try buf.appendSlice(_.ident);
                if (v := _.value) {
                    try buf.appendSlice(" = \"");
                    try buf.appendSlice(v);
                    try buf.appendByte('"');
                }
            },
            CfgExprKind.All => {
                try buf.appendSlice("all(");
                let i: usize = 0;
                while (i < _.children.items.len) {
                    if (i > 0) try buf.appendSlice(", ");
                    try _.children.items[i].writeTo(alloc, buf);
                    i += 1;
                }
                try buf.appendByte(')');
            },
            CfgExprKind.Any => {
                try buf.appendSlice("any(");
                let i: usize = 0;
                while (i < _.children.items.len) {
                    if (i > 0) try buf.appendSlice(", ");
                    try _.children.items[i].writeTo(alloc, buf);
                    i += 1;
                }
                try buf.appendByte(')');
            },
            CfgExprKind.Not => {
                try buf.appendSlice("not(");
                if (_.children.items.len > 0) {
                    try _.children.items[0].writeTo(alloc, buf);
                }
                try buf.appendByte(')');
            },
        }
    }
}

pub struct CfgEntry {
    pub key: []u8;
    pub val: ([]u8)?;
}

pub struct CfgEvaluator {
    pub entries: ManagedVec<CfgEntry>;
    pub default_true_if_unknown: bool;

    pub static fn init(): CfgEvaluator {
        return CfgEvaluator{
            .entries = ManagedVec<CfgEntry>.init(std.heap.page_allocator),
            .default_true_if_unknown = false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (e of _.entries.items) {
            unsafe { alloc.free(e.key); }
            if (v := e.val) unsafe { alloc.free(v); }
        }
        _.entries.deinit();
    }

    pub fn setFlag(*_, alloc: std.mem.Allocator, key: []const u8): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        try _.entries.push(CfgEntry{
            .key = try unsafe { alloc.dupe(u8, key) },
            .val = null,
        });
    }

    pub fn setKeyValue(*_, alloc: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        try _.entries.push(CfgEntry{
            .key = try unsafe { alloc.dupe(u8, key) },
            .val = try unsafe { alloc.dupe(u8, val) },
        });
    }

    pub fn parseAndAddFlag(*_, alloc: std.mem.Allocator, spec: []const u8): !void {
        if (eq := std.mem.indexOfScalar(u8, spec, '=')) {
            const k = std.mem.trim(u8, spec[0..eq], " \t");
            const raw_v = std.mem.trim(u8, spec[eq + 1 ..], " \t\"");
            try _.setKeyValue(alloc, k, raw_v);
        } else {
            const k = std.mem.trim(u8, spec, " \t");
            if (k.len > 0) {
                try _.setFlag(alloc, k);
            }
        }
    }

    pub fn matches(key: []const u8, expected_val: ([]const u8)?): bool {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) {
                if (ev := expected_val) {
                    if (av := e.val) {
                        if (std.mem.eql(u8, av, ev)) return true;
                    }
                } else {
                    if (e.val == null) return true;
                }
            }
        }
        return _.default_true_if_unknown;
    }
}

struct CfgExprParser {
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

    fn parseIdent(*_): ![]const u8 {
        _.skipWs();
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') {
                _.pos += 1;
            } else {
                break;
            }
        }
        if (_.pos == start) {
            return error.InvalidCfgExpr;
        }
        return _.src[start.._.pos];
    }

    fn parseString(*_): ![]const u8 {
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

    fn parse(*_): !CfgExpr {
        _.skipWs();
        const ident = try _.parseIdent();
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == '(') {
            let kind = CfgExprKind.All;
            if (std.mem.eql(u8, ident, "all")) {
                kind = CfgExprKind.All;
            } else if (std.mem.eql(u8, ident, "any")) {
                kind = CfgExprKind.Any;
            } else if (std.mem.eql(u8, ident, "not")) {
                kind = CfgExprKind.Not;
            } else {
                return error.InvalidCfgExpr;
            }
            _.pos += 1;
            let node = CfgExpr{
                .kind = kind,
                .ident = "",
                .value = null,
                .children = ManagedVec<*CfgExpr>.init(_.alloc),
            };
            errdefer node.deinit(_.alloc);

            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ')') {
                _.pos += 1;
                return node;
            }

            while (true) {
                let child = try unsafe { _.alloc.create(CfgExpr) };
                child.* = try _.parse();
                try node.children.push(child);
                _.skipWs();
                if (_.pos >= _.src.len) return error.InvalidCfgExpr;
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
            return node;
        }
        if (_.pos < _.src.len && _.src[_.pos] == '=') {
            _.pos += 1;
            const val = try _.parseString();
            return try CfgExpr.eq(_.alloc, ident, val);
        }
        return try CfgExpr.eq(_.alloc, ident, null);
    }
}

pub fn parseCfgExpr(alloc: std.mem.Allocator, raw: []const u8): !CfgExpr {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) {
        return CfgExpr.unconditional();
    }
    let parser = CfgExprParser{
        .src = trimmed,
        .pos = 0,
        .alloc = alloc,
    };
    return try parser.parse();
}

pub struct ParsedAttrs {
    pub doc: Doc;
    pub derives: ManagedVec<DeriveTrait>;
    pub repr: Atom?;
    pub namespace: Namespace?;
    pub cxx_name: ForeignName?;
    pub rust_name: ([]u8)?;
    pub cfg: CfgExpr;
    pub must_use: bool;
    pub self_type: ([]u8)?;

    pub static fn empty(): ParsedAttrs {
        let out = ParsedAttrs{
            .doc = Doc.empty(),
            .derives = ManagedVec<DeriveTrait>.init(std.heap.page_allocator),
            .repr = null,
            .namespace = null,
            .cxx_name = null,
            .rust_name = null,
            .cfg = CfgExpr.unconditional(),
            .must_use = false,
            .self_type = null,
        };
        out.namespace = null;
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.doc.deinit(alloc);
        _.derives.deinit();
        if (*ns := _.namespace) {
            ns.deinit(alloc);
            _.namespace = null;
        }
        if (*cn := _.cxx_name) {
            cn.deinit(alloc);
            _.cxx_name = null;
        }
        if (rn := _.rust_name) {
            unsafe { alloc.free(rn); }
            _.rust_name = null;
        }
        _.cfg.deinit(alloc);
        if (st := _.self_type) {
            unsafe { alloc.free(st); }
            _.self_type = null;
        }
    }

    pub fn hasDerive(d: DeriveTrait): bool {
        for (item of _.derives.items) {
            if (item == d) return true;
        }
        return false;
    }

    pub fn parseAttrLine(*_, alloc: std.mem.Allocator, raw_attr: []const u8): !void {
        const s = std.mem.trim(u8, raw_attr, " \t\r\n");
        if (std.mem.startsWith(u8, s, "doc =")) {
            const val = extractQuoted(s[5..]);
            try _.doc.push(alloc, val);
        } else if (std.mem.startsWith(u8, s, "namespace =")) {
            const val = extractQuoted(s[11..]);
            if (*old := _.namespace) old.deinit(alloc);
            _.namespace = try Namespace.parse(alloc, val);
        } else if (std.mem.startsWith(u8, s, "cxx_name =")) {
            const val = extractQuoted(s[10..]);
            if (*old := _.cxx_name) old.deinit(alloc);
            _.cxx_name = try ForeignName.parse(alloc, val);
        } else if (std.mem.startsWith(u8, s, "rust_name =")) {
            const val = extractQuoted(s[11..]);
            if (old := _.rust_name) unsafe { alloc.free(old); }
            _.rust_name = try unsafe { alloc.dupe(u8, val) };
        } else if (std.mem.startsWith(u8, s, "Self =")) {
            const val = extractQuoted(s[6..]);
            if (old := _.self_type) unsafe { alloc.free(old); }
            _.self_type = try unsafe { alloc.dupe(u8, val) };
        } else if (std.mem.startsWith(u8, s, "must_use")) {
            _.must_use = true;
        } else if (std.mem.startsWith(u8, s, "repr(") && std.mem.endsWith(u8, s, ")")) {
            const inner = std.mem.trim(u8, s[5 .. s.len - 1], " \t");
            _.repr = Atom.fromStr(inner);
        } else if (std.mem.startsWith(u8, s, "derive(") && std.mem.endsWith(u8, s, ")")) {
            const inner = s[7 .. s.len - 1];
            let it = std.mem.splitScalar(u8, inner, ',');
            while (seg := it.next()) {
                const name = std.mem.trim(u8, seg, " \t");
                if (dt := DeriveTrait.fromStr(name)) {
                    if (!_.hasDerive(dt)) {
                        if (_.derives.buf.len == 0) _.derives.alloc = alloc;
                        try _.derives.push(dt);
                    }
                }
            }
        } else if (std.mem.startsWith(u8, s, "cfg(") && std.mem.endsWith(u8, s, ")")) {
            const inner = s[4 .. s.len - 1];
            let parsed = try parseCfgExpr(alloc, inner);
            defer parsed.deinit(alloc);
            try _.cfg.merge(alloc, parsed);
        }
    }
}

fn extractQuoted(raw: []const u8): []const u8 {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len >= 2 && trimmed[0] == '"' && trimmed[trimmed.len - 1] == '"') {
        return trimmed[1 .. trimmed.len - 1];
    }
    return trimmed;
}
