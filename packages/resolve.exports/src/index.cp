// Source: npm/resolve.exports@2.0.4 (https://github.com/lukeed/resolve.exports, MIT) | Upstream LOC: 100 -> CP LOC: 119 (119.0%)
const std = @import("std");
import { ManagedVec } from "cap:col";

pub error ResolveError { MissingSpecifier, NoKnownConditions, InvalidPackageJson, OutOfMemory }
pub enum LegacyBrowserMode { Disabled, Enabled, Subpath }
pub enum LegacyKind { NotFound, Path, FalseDisabled, BrowserObject }
pub struct ResolveOptions { pub browser: bool = false, pub conditions: []const []const u8 = &.{}, pub require: bool = false, pub unsafe: bool = false }
pub struct LegacyOptions { pub browser_mode: LegacyBrowserMode = LegacyBrowserMode.Disabled, pub browser_subpath: []const u8 = "", pub fields: []const []const u8 = &.{} }
pub struct LegacyResult {
    pub kind: LegacyKind = LegacyKind.NotFound, pub path: []u8 = &.{}, pub alloc: std.mem.Allocator,
    pub fn deinit(*_) { if (_.path.len > 0) { unsafe { _.alloc.free(_.path); } _.path = _.path[0..0]; } }
}
pub struct ResolveResult {
    pub items: [][]u8, pub alloc: std.mem.Allocator,
    pub fn deinit(*_) { for (it of _.items) unsafe { _.alloc.free(it); } unsafe { _.alloc.free(_.items); } _.items = _.items[0..0]; }
    pub fn len(): usize { return _.items.len; } pub fn get(idx: usize): ([]const u8)? { return if (idx < _.items.len) _.items[idx] else null; }
}
pub fn toName(alloc: std.mem.Allocator, pkg: []const u8, entry: []const u8, is_leg: bool): ([]u8)! {
    if (std.mem.eql(u8, pkg, entry) or std.mem.eql(u8, entry, ".")) return unsafe { alloc.dupe(u8, ".") };
    const m = pkg.len > 0 and entry.len > pkg.len and std.mem.startsWith(u8, entry, pkg) and entry[pkg.len] == '/';
    const s = if (m) entry[pkg.len + 1 ..] else entry;
    if (s.len > 0 and s[0] == '#') return unsafe { alloc.dupe(u8, s) };
    return if ((m or !is_leg) and !std.mem.startsWith(u8, s, "./")) std.fmt.allocPrint(alloc, "./{s}", .{s}) else unsafe { alloc.dupe(u8, s) };
}
fn hasCond(o: ResolveOptions, k: []const u8): bool {
    if (std.mem.eql(u8, k, "default")) return true;
    for (c of o.conditions) { if (std.mem.eql(u8, c, k)) return true; }
    return !o.unsafe and (std.mem.eql(u8, k, if (o.require) "require" else "import") or std.mem.eql(u8, k, if (o.browser) "browser" else "node"));
}
fn loopTarget(alloc: std.mem.Allocator, val: std.json.Value, o: ResolveOptions, out: *std.ArrayList([]u8)): bool! {
    if (val == .string) {
        for (ex of out.items) { if (std.mem.eql(u8, ex, val.string)) return true; }
        try out.append(alloc, try unsafe { alloc.dupe(u8, val.string) }); return true;
    }
    if (val == .array) { const n = out.items.len; for (el of val.array.items) * = try loopTarget(alloc, el, o, out); return out.items.len > n; }
    if (val == .object) {
        let it = val.object.iterator();
        while (kv := it.next()) { if (hasCond(o, kv.key_ptr.*)) return loopTarget(alloc, kv.value_ptr.*, o, out); }
    }
    return false;
}
fn walkMap(alloc: std.mem.Allocator, pkg: []const u8, map: std.json.ObjectMap, entry: []const u8, o: ResolveOptions): ResolveResult! {
    const key = try toName(alloc, pkg, entry, false); defer unsafe { alloc.free(key); }
    let target = map.get(key); let sub: ([]const u8)? = null;
    if (target == null) {
        let best: ([]const u8)? = null; let it = map.iterator();
        while (kv := it.next()) {
            const k = kv.key_ptr.*;
            if (bk := best) { if (k.len < bk.len) continue; }
            if (k.len > 0 and k[k.len - 1] == '/' and std.mem.startsWith(u8, key, k)) { sub = key[k.len..]; best = k; }
            else if (k.len > 1) { if (st := std.mem.indexOfScalarPos(u8, k, 1, '*')) {
                const pre = k[0..st]; const suf = k[st + 1 ..];
                if (key.len > pre.len + suf.len and std.mem.startsWith(u8, key, pre) and std.mem.endsWith(u8, key, suf)) { sub = key[pre.len .. key.len - suf.len]; best = k; }
            } }
        }
        if (bk := best) target = map.get(bk);
    }
    const found = target ?? return ResolveError.MissingSpecifier;
    if (found == .null) return ResolveError.MissingSpecifier;
    let out: std.ArrayList([]u8) = .empty;
    errdefer { for (it of out.items) unsafe { alloc.free(it); } out.deinit(alloc); }
    if (!(try loopTarget(alloc, found, o, &out)) or out.items.len == 0) return ResolveError.NoKnownConditions;
    let owned = try out.toOwnedSlice(alloc);
    if (sv := sub) { if (sv.len > 0) for (i of 0..owned.len) {
        const cur = owned[i];
        if (std.mem.indexOfScalar(u8, cur, '*') != null) { const r = try std.mem.replaceOwned(u8, alloc, cur, "*", sv); unsafe { alloc.free(cur); } owned[i] = r; }
        else if (cur.len > 0 and cur[cur.len - 1] == '/') { const r = try std.fmt.allocPrint(alloc, "{s}{s}", .{ cur, sv }); unsafe { alloc.free(cur); } owned[i] = r; }
    } }
    return ResolveResult{ .items = owned, .alloc = alloc };
}
fn parsePkg(alloc: std.mem.Allocator, s: []const u8): std.json.Parsed(std.json.Value)! {
    const p = std.json.parseFromSlice(std.json.Value, alloc, s, .{}) catch return ResolveError.InvalidPackageJson;
    if (p.value != .object) { p.deinit(); return ResolveError.InvalidPackageJson; } return p;
}
fn pkgName(obj: std.json.ObjectMap): []const u8 { if (v := obj.get("name")) { if (v == .string) return v.string; } return ""; }
fn normRel(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    return std.fmt.allocPrint(alloc, "./{s}", .{if (std.mem.startsWith(u8, raw, "./")) raw[2..] else if (std.mem.startsWith(u8, raw, "/")) raw[1..] else raw});
}
pub fn exports(alloc: std.mem.Allocator, pkg_json: []const u8, entry: ([]const u8)?, o: ResolveOptions): (ResolveResult?)! {
    let p = try parsePkg(alloc, pkg_json); defer p.deinit();
    const exp = p.value.object.get("exports") ?? return null;
    if (exp == .null) return null;
    let shorthand = true;
    if (exp == .object) { let it = exp.object.iterator(); if (f := it.next()) { if (f.key_ptr.*.len > 0 and f.key_ptr.*[0] == '.') shorthand = false; } }
    if (shorthand) { let w: std.json.ObjectMap = .empty; defer w.deinit(alloc); try w.put(alloc, ".", exp); return try walkMap(alloc, pkgName(p.value.object), w, entry ?? ".", o); }
    return try walkMap(alloc, pkgName(p.value.object), exp.object, entry ?? ".", o);
}
pub fn imports(alloc: std.mem.Allocator, pkg_json: []const u8, entry: []const u8, o: ResolveOptions): (ResolveResult?)! {
    let p = try parsePkg(alloc, pkg_json); defer p.deinit();
    const imp = p.value.object.get("imports") ?? return null;
    return if (imp == .object) try walkMap(alloc, pkgName(p.value.object), imp.object, entry, o) else null;
}
pub fn resolve(alloc: std.mem.Allocator, pkg_json: []const u8, entry: ([]const u8)?, o: ResolveOptions): (ResolveResult?)! {
    let p = try parsePkg(alloc, pkg_json); defer p.deinit();
    const norm = try toName(alloc, pkgName(p.value.object), entry ?? ".", false); defer unsafe { alloc.free(norm); }
    return if (norm.len > 0 and norm[0] == '#') imports(alloc, pkg_json, norm, o) else exports(alloc, pkg_json, norm, o);
}
pub fn legacy(alloc: std.mem.Allocator, pkg_json: []const u8, o: LegacyOptions): LegacyResult! {
    let p = try parsePkg(alloc, pkg_json); defer p.deinit();
    const pkg = p.value.object; const def_f: [2][]const u8 = ["module", "main"];
    const base_f = if (o.fields.len > 0) o.fields else def_f[0..];
    let fields = ManagedVec<[]const u8>.init(alloc); defer fields.deinit();
    if (o.browser_mode != LegacyBrowserMode.Disabled) { let hb = false; for (f of base_f) { if (std.mem.eql(u8, f, "browser")) hb = true; } if (!hb) try fields.push("browser"); }
    for (f of base_f) try fields.push(f);
    const bk: ([]u8)? = if (o.browser_mode == LegacyBrowserMode.Subpath) try toName(alloc, pkgName(pkg), o.browser_subpath, true) else null;
    defer { if (k := bk) unsafe { alloc.free(k); } }
    for (field of fields.items) {
        const val = pkg.get(field) ?? continue;
        if (val == .string) return LegacyResult{ .kind = LegacyKind.Path, .path = try normRel(alloc, val.string), .alloc = alloc };
        if (val == .object and std.mem.eql(u8, field, "browser")) {
            const k = bk ?? return LegacyResult{ .kind = LegacyKind.BrowserObject, .alloc = alloc };
            if (m := val.object.get(k)) {
                if (m == .bool and !m.bool) return LegacyResult{ .kind = LegacyKind.FalseDisabled, .alloc = alloc };
                if (m == .string) return LegacyResult{ .kind = LegacyKind.Path, .path = try normRel(alloc, m.string), .alloc = alloc };
            }
            return LegacyResult{ .kind = LegacyKind.Path, .path = try unsafe { alloc.dupe(u8, k) }, .alloc = alloc };
        }
    }
    return LegacyResult{ .kind = LegacyKind.NotFound, .alloc = alloc };
}
