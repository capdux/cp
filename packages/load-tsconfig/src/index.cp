// Source: npm/load-tsconfig@0.2.5 (https://github.com/egoist/load-tsconfig, MIT) | Upstream LOC: 179 -> CP LOC: 193 (107.8%)
const std = @import("std");
import { exists, readFileSync } from "cap:fs";
import { PosixPath, isAbsolutePosix, joinPosix } from "cap:path";
import { JSON, JsonValue, JsonField, minifyJsonc } from "cap:json";

pub struct TsConfigResult {
    pub path: []const u8,
    pub data: JsonValue,
    pub files: [][]const u8,
}

fn emptyObject(): JsonValue {
    return JsonValue{ tag: .Object, obj_val: [] };
}

pub fn jsoncParse(allocator: std.mem.Allocator, raw: []const u8): JsonValue {
    let out_buf = unsafe { allocator.alloc(u8, raw.len + 1) } catch return emptyObject();
    const cleaned = minifyJsonc(raw, out_buf) orelse return emptyObject();
    const trimmed = std.mem.trim(u8, cleaned, " \t\r\n");
    if (trimmed.len == 0) return emptyObject();
    return JSON.parse(allocator, trimmed) catch return emptyObject();
}

fn joinDup(allocator: std.mem.Allocator, a: []const u8, b: []const u8): ([]u8)? {
    let buf: [4096]u8 = undefined;
    const parts: [2][]const u8 = [a, b];
    const joined = joinPosix(parts[0..], buf[0..]);
    return unsafe { allocator.dupe(u8, joined) } catch null;
}

fn checkFileOrJson(allocator: std.mem.Allocator, candidate: []const u8): ([]u8)? {
    if (exists(candidate)) return unsafe { allocator.dupe(u8, candidate) } catch null;
    if (!std.mem.endsWith(u8, candidate, ".json")) {
        const with_ext = std.fmt.allocPrint(allocator, "{s}.json", .{candidate}) catch return null;
        if (exists(with_ext)) return with_ext;
    }
    return null;
}

pub fn findUp(allocator: std.mem.Allocator, name: []const u8, start_dir: []const u8, stop_dir: ([]const u8)?): ([]u8)? {
    const parsed = PosixPath.parse(start_dir);
    const stop = stop_dir orelse parsed.root;
    let dir = start_dir;
    while (true) {
        if (candidate := joinDup(allocator, dir, name)) {
            if (found := checkFileOrJson(allocator, candidate)) return found;
        }
        if (std.mem.eql(u8, dir, stop)) break;
        const parent = PosixPath.dirname(dir);
        if (std.mem.eql(u8, parent, dir)) break;
        dir = parent;
    }
    return null;
}

pub fn resolveTsConfigFromFile(allocator: std.mem.Allocator, cwd: []const u8, filename: []const u8): ([]u8)? {
    if (isAbsolutePosix(filename)) return if (exists(filename)) (unsafe { allocator.dupe(u8, filename) } catch null) else null;
    return findUp(allocator, filename, cwd, null);
}

pub fn resolveTsConfigFromExtends(allocator: std.mem.Allocator, cwd: []const u8, name: []const u8): ([]u8)? {
    if (isAbsolutePosix(name)) return if (exists(name)) (unsafe { allocator.dupe(u8, name) } catch null) else null;
    if (std.mem.startsWith(u8, name, ".")) return findUp(allocator, name, cwd, null);
    let dir = cwd;
    while (true) {
        if (nm := joinDup(allocator, dir, "node_modules")) {
            if (pkg := joinDup(allocator, nm, name)) {
                if (found := checkFileOrJson(allocator, pkg)) return found;
                if (ts := joinDup(allocator, pkg, "tsconfig.json")) {
                    if (exists(ts)) return ts;
                }
            }
        }
        const parent = PosixPath.dirname(dir);
        if (std.mem.eql(u8, parent, dir)) break;
        dir = parent;
    }
    return null;
}

fn findField(fields: []const JsonField, key: []const u8): JsonValue? {
    for (i of 0..fields.len) {
        if (std.mem.eql(u8, fields[i].key, key)) return fields[i].value;
    }
    return null;
}

fn mergeFields(allocator: std.mem.Allocator, base: []const JsonField, over: []const JsonField, drop_extends: bool): JsonValue {
    let list: std.ArrayList(JsonField) = .empty;
    for (i of 0..base.len) {
        if (drop_extends && std.mem.eql(u8, base[i].key, "extends")) continue;
        if (findField(over, base[i].key) == null) {
            list.append(allocator, base[i]) catch return emptyObject();
        }
    }
    for (i of 0..over.len) {
        if (drop_extends && std.mem.eql(u8, over[i].key, "extends")) continue;
        list.append(allocator, over[i]) catch return emptyObject();
    }
    const items = list.toOwnedSlice(allocator) catch return emptyObject();
    return JsonValue{ tag: .Object, obj_val: items };
}

fn mergeConfigs(allocator: std.mem.Allocator, base: JsonValue, over: JsonValue, drop_extends: bool): JsonValue {
    const base_fields = base.asObject() orelse [];
    const over_fields = over.asObject() orelse [];
    let merged = mergeFields(allocator, base_fields, over_fields, drop_extends);
    const base_co = findField(base_fields, "compilerOptions");
    const over_co = findField(over_fields, "compilerOptions");
    if (base_co != null || over_co != null) {
        const bco = if (v := base_co) (v.asObject() orelse []) else [];
        const oco = if (v := over_co) (v.asObject() orelse []) else [];
        const merged_co = mergeFields(allocator, bco, oco, false);
        const mfields = merged.asObject() orelse [];
        let out: std.ArrayList(JsonField) = .empty;
        let replaced = false;
        for (i of 0..mfields.len) {
            if (std.mem.eql(u8, mfields[i].key, "compilerOptions")) {
                out.append(allocator, JsonField{ key: "compilerOptions", value: merged_co }) catch return merged;
                replaced = true;
            } else {
                out.append(allocator, mfields[i]) catch return merged;
            }
        }
        if (!replaced) {
            out.append(allocator, JsonField{ key: "compilerOptions", value: merged_co }) catch return merged;
        }
        merged = JsonValue{ tag: .Object, obj_val: out.toOwnedSlice(allocator) catch return merged };
    }
    return merged;
}

fn resolveBaseUrl(allocator: std.mem.Allocator, data: JsonValue, config_dir: []const u8): JsonValue {
    const fields = data.asObject() orelse return data;
    const co_val = findField(fields, "compilerOptions") orelse return data;
    const co_fields = co_val.asObject() orelse return data;
    const base_val = findField(co_fields, "baseUrl") orelse return data;
    const base_str = base_val.asString() orelse return data;
    const resolved = joinDup(allocator, config_dir, base_str) orelse return data;
    let new_co: std.ArrayList(JsonField) = .empty;
    for (i of 0..co_fields.len) {
        if (std.mem.eql(u8, co_fields[i].key, "baseUrl")) {
            new_co.append(allocator, JsonField{ key: "baseUrl", value: JsonValue{ tag: .String, str_val: resolved } }) catch return data;
        } else {
            new_co.append(allocator, co_fields[i]) catch return data;
        }
    }
    const co_slice = new_co.toOwnedSlice(allocator) catch return data;
    const single_arr: [1]JsonField = [JsonField{ key: "compilerOptions", value: JsonValue{ tag: .Object, obj_val: co_slice } }];
    return mergeConfigs(allocator, data, JsonValue{
        tag: .Object,
        obj_val: unsafe { allocator.dupe(JsonField, single_arr[0..]) } catch return data,
    }, false);
}

fn loadTsConfigInternal(allocator: std.mem.Allocator, dir: []const u8, name: []const u8, is_extends: bool, depth: usize): TsConfigResult? {
    if (depth > 32) return null;
    const id = if (is_extends) resolveTsConfigFromExtends(allocator, dir, name) else resolveTsConfigFromFile(allocator, dir, name);
    const config_path = id orelse return null;
    const raw = readFileSync(config_path);
    let data = jsoncParse(allocator, raw);
    const config_dir = PosixPath.dirname(config_path);
    data = resolveBaseUrl(allocator, data, config_dir);
    let files_list: std.ArrayList([]const u8) = .empty;
    const fields = data.asObject() orelse [];
    if (ext_val := findField(fields, "extends")) {
        let ext_data = emptyObject();
        if (single := ext_val.asString()) {
            if (parent := loadTsConfigInternal(allocator, config_dir, single, true, depth + 1)) {
                ext_data = mergeConfigs(allocator, ext_data, parent.data, true);
                for (j of 0..parent.files.len) { files_list.append(allocator, parent.files[j]) catch {}; }
            }
        } else if (arr := ext_val.asArray()) {
            for (k of 0..arr.len) {
                if (item := arr[k].asString()) {
                    if (parent := loadTsConfigInternal(allocator, config_dir, item, true, depth + 1)) {
                        ext_data = mergeConfigs(allocator, ext_data, parent.data, true);
                        for (j of 0..parent.files.len) { files_list.append(allocator, parent.files[j]) catch {}; }
                    }
                }
            }
        }
        data = mergeConfigs(allocator, ext_data, data, true);
    } else {
        data = mergeFields(allocator, fields, [], true);
    }
    files_list.append(allocator, config_path) catch {};
    return TsConfigResult{ path: config_path, data: data, files: files_list.toOwnedSlice(allocator) catch [] };
}

pub fn loadTsConfig(allocator: std.mem.Allocator, dir: []const u8, name: ([]const u8)?): TsConfigResult? {
    return loadTsConfigInternal(allocator, dir, name orelse "tsconfig.json", false, 0);
}
