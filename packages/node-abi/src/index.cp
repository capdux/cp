// Source: npm/node-abi@4.43.0 (https://github.com/electron/node-abi, MIT) | Upstream LOC: 193 -> CP LOC: 230 (119.2%)
const std = @import("std");
import { exists as fsExists, readFileSync as fsReadFile } from "cap:fs";
import { JSON, JsonValue } from "cap:json";
import { lt as semverLt, lte as semverLte, gte as semverGte } from "../../semver/src/index.cp";
export { AbiTarget, getNextTarget } from "./getNextTarget.cp";
import { AbiTarget, getNextTarget } from "./getNextTarget.cp";

pub const DEFAULT_NODE_VERSION: []const u8 = "22.0.0";
pub const DEFAULT_NODE_MODULES: []const u8 = "127";

pub const deprecatedTargets: []const AbiTarget = &[
    AbiTarget{ runtime: "node", target: "0.2.0", abi: "1" },
    AbiTarget{ runtime: "node", target: "0.9.1", abi: "0x000A" },
    AbiTarget{ runtime: "node", target: "0.9.9", abi: "0x000B" },
    AbiTarget{ runtime: "node", target: "0.10.4", abi: "11" },
    AbiTarget{ runtime: "node", target: "0.11.0", abi: "0x000C" },
    AbiTarget{ runtime: "node", target: "0.11.8", abi: "13" },
    AbiTarget{ runtime: "node", target: "0.11.11", abi: "14" },
    AbiTarget{ runtime: "node", target: "1.0.0", abi: "42" },
    AbiTarget{ runtime: "node", target: "1.1.0", abi: "43" },
    AbiTarget{ runtime: "node", target: "2.0.0", abi: "44" },
    AbiTarget{ runtime: "node", target: "3.0.0", abi: "45" },
    AbiTarget{ runtime: "node", target: "4.0.0", abi: "46" },
    AbiTarget{ runtime: "electron", target: "0.30.0", abi: "44" },
    AbiTarget{ runtime: "electron", target: "0.31.0", abi: "45" },
    AbiTarget{ runtime: "electron", target: "0.33.0", abi: "46" },
];

pub const baseSupportedTargets: []const AbiTarget = &[
    AbiTarget{ runtime: "node", target: "5.0.0", abi: "47" },
    AbiTarget{ runtime: "node", target: "6.0.0", abi: "48" },
    AbiTarget{ runtime: "node", target: "7.0.0", abi: "51" },
    AbiTarget{ runtime: "node", target: "8.0.0", abi: "57" },
    AbiTarget{ runtime: "node", target: "9.0.0", abi: "59" },
    AbiTarget{ runtime: "node", target: "10.0.0", abi: "64" },
    AbiTarget{ runtime: "electron", target: "0.36.0", abi: "47" },
    AbiTarget{ runtime: "electron", target: "1.1.0", abi: "48" },
    AbiTarget{ runtime: "electron", target: "1.3.0", abi: "49" },
    AbiTarget{ runtime: "electron", target: "1.4.0", abi: "50" },
    AbiTarget{ runtime: "electron", target: "1.5.0", abi: "51" },
    AbiTarget{ runtime: "electron", target: "1.6.0", abi: "53" },
    AbiTarget{ runtime: "electron", target: "1.7.0", abi: "54" },
    AbiTarget{ runtime: "electron", target: "1.8.0", abi: "57" },
    AbiTarget{ runtime: "electron", target: "2.0.0", abi: "57" },
    AbiTarget{ runtime: "electron", target: "3.0.0", abi: "64" },
    AbiTarget{ runtime: "electron", target: "4.0.0", abi: "64" },
    AbiTarget{ runtime: "electron", target: "4.0.4", abi: "69" },
];

pub const baseAdditionalTargets: []const AbiTarget = &[
    AbiTarget{ runtime: "node-webkit", target: "0.13.0", abi: "47" },
    AbiTarget{ runtime: "node-webkit", target: "0.15.0", abi: "48" },
    AbiTarget{ runtime: "node-webkit", target: "0.18.3", abi: "51" },
    AbiTarget{ runtime: "node-webkit", target: "0.23.0", abi: "57" },
    AbiTarget{ runtime: "node-webkit", target: "0.26.5", abi: "59" },
];

pub struct TargetRegistry {
    pub supported: std.ArrayList(AbiTarget),
    pub additional: std.ArrayList(AbiTarget),
    pub future: std.ArrayList(AbiTarget),
    pub all: std.ArrayList(AbiTarget),
    pub allocator: std.mem.Allocator,

    pub static fn load(allocator: std.mem.Allocator, registry_path: ([]const u8)?): !TargetRegistry {
        const path = registry_path orelse "packages/node-abi/abi_registry.json";
        const src: []const u8 = if (fsExists(path)) fsReadFile(path) else "[]";
        return try TargetRegistry.fromJson(allocator, src);
    }

    pub static fn fromJson(allocator: std.mem.Allocator, json_src: []const u8): !TargetRegistry {
        let reg = TargetRegistry{
            supported: std.ArrayList(AbiTarget).empty,
            additional: std.ArrayList(AbiTarget).empty,
            future: std.ArrayList(AbiTarget).empty,
            all: std.ArrayList(AbiTarget).empty,
            allocator: allocator,
        };
        let gen_sup = std.ArrayList(AbiTarget).empty;
        let gen_add = std.ArrayList(AbiTarget).empty;
        let gen_fut = std.ArrayList(AbiTarget).empty;
        defer gen_sup.deinit(allocator);
        defer gen_add.deinit(allocator);
        defer gen_fut.deinit(allocator);

        const root = try JSON.parse(allocator, json_src);
        if (root.isArray()) {
            for (item of root.arr_val) {
                if (!item.isObject()) continue;
                const rt = getStrField(item, "runtime") orelse continue;
                const tg = getStrField(item, "target") orelse continue;
                const ab = getStrField(item, "abi") orelse continue;
                const entry = AbiTarget{
                    runtime: try allocator.dupe(u8, rt),
                    target: try allocator.dupe(u8, tg),
                    abi: try allocator.dupe(u8, ab),
                    lts: getLtsActive(item),
                };
                if (std.mem.eql(u8, rt, "node-webkit")) try gen_add.append(allocator, entry)
                else if (getBoolField(item, "future")) try gen_fut.append(allocator, entry)
                else try gen_sup.append(allocator, entry);
            }
        }
        std.mem.sort(AbiTarget, gen_sup.items, {}, sortByTargetLt);
        std.mem.sort(AbiTarget, gen_add.items, {}, sortByTargetLt);
        std.mem.sort(AbiTarget, gen_fut.items, {}, sortByTargetLt);

        try reg.supported.appendSlice(allocator, baseSupportedTargets);
        try reg.supported.appendSlice(allocator, gen_sup.items);
        try reg.additional.appendSlice(allocator, baseAdditionalTargets);
        try reg.additional.appendSlice(allocator, gen_add.items);
        try reg.future.appendSlice(allocator, gen_fut.items);
        try reg.all.appendSlice(allocator, deprecatedTargets);
        try reg.all.appendSlice(allocator, reg.supported.items);
        try reg.all.appendSlice(allocator, reg.additional.items);
        try reg.all.appendSlice(allocator, reg.future.items);
        return reg;
    }

    pub fn deinit(*_) {
        _.supported.deinit(_.allocator);
        _.additional.deinit(_.allocator);
        _.future.deinit(_.allocator);
        _.all.deinit(_.allocator);
    }

    pub fn getAbi(target_opt: ([]const u8)?, runtime_opt: ([]const u8)?): !([]const u8) {
        let target = target_opt orelse "";
        if (target.len > 0 && isNumericString(target)) return target;
        if (target.len > 0 && target[0] == 'v') target = target[1..];
        const runtime = runtime_opt orelse "node";
        if (std.mem.eql(u8, runtime, "node")) {
            if (target.len == 0 || std.mem.eql(u8, target, DEFAULT_NODE_VERSION)) return DEFAULT_NODE_MODULES;
        }
        let found_abi: ([]const u8)? = null;
        let last_target: ([]const u8)? = null;
        for (t of _.all.items) {
            if (!std.mem.eql(u8, t.runtime, runtime)) continue;
            const ok_last = if (lt := last_target) semverGte(t.target, lt) else true;
            if (semverLte(t.target, target) && ok_last) {
                found_abi = t.abi;
                last_target = t.target;
            }
        }
        if (abi := found_abi) {
            const next_t = try getNextTarget(_.allocator, runtime, _.all.items);
            defer _.allocator.free(next_t);
            if (semverLt(target, next_t)) return abi;
        }
        return error.AbiNotFound;
    }

    pub fn getTarget(abi_opt: ([]const u8)?, runtime_opt: ([]const u8)?): !([]const u8) {
        const abi = abi_opt orelse "";
        if (abi.len > 0 && !isNumericString(abi)) return abi;
        const runtime = runtime_opt orelse "node";
        if (std.mem.eql(u8, runtime, "node") && abi.len == 0) return DEFAULT_NODE_VERSION;
        for (t of _.all.items) {
            if (std.mem.eql(u8, t.abi, abi) && std.mem.eql(u8, t.runtime, runtime)) {
                if (dash := std.mem.indexOfScalar(u8, t.target, '-')) return t.target[0..dash];
                return t.target;
            }
        }
        return error.TargetNotFound;
    }
}

fn isNumericString(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) { if (c < '0' || c > '9') return false; }
    return true;
}

fn sortByTargetLt(_: void, a: AbiTarget, b: AbiTarget): bool {
    const na = std.fmt.parseInt(i64, a.abi, 0) catch 0;
    const nb = std.fmt.parseInt(i64, b.abi, 0) catch 0;
    if (na != nb) return na < nb;
    return std.mem.order(u8, a.target, b.target) == .lt;
}

fn getStrField(obj: JsonValue, key: []const u8): ([]const u8)? {
    for (f of obj.obj_val) { if (std.mem.eql(u8, f.key, key) && f.value.isString()) return f.value.str_val; }
    return null;
}

fn getBoolField(obj: JsonValue, key: []const u8): bool {
    for (f of obj.obj_val) { if (std.mem.eql(u8, f.key, key) && f.value.isBool()) return f.value.bool_val; }
    return false;
}

fn getLtsActive(obj: JsonValue): bool {
    for (f of obj.obj_val) { if (std.mem.eql(u8, f.key, "lts")) return f.value.isArray() && f.value.arr_val.len == 2; }
    return false;
}
