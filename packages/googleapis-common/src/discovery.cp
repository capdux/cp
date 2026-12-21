// googleapis-common/src/discovery.cp — Discovery document parser, Endpoint method builder & ApiIndex
const std = @import("std");
import { strEq } from "cap:ascii";
import { readFileSync } from "cap:fs";
import {
    Schema,
    SchemaMethod,
    SchemaResource,
    GlobalOptions,
    APIRequestParams,
    PreparedRequest,
    ParamEntry,
    MediaUploadInput,
} from "./schema.cp";
import { createAPIRequest } from "./apirequest.cp";

pub struct DiscoveryOptions {
    pub debug: bool = false,
    pub include_private: bool = false,
}

pub struct Discovery {
    pub options: DiscoveryOptions = .{},

    pub static fn init(options: DiscoveryOptions): Discovery {
        return Discovery{ options: options };
    }

    pub fn parseSchemaJson(allocator: std.mem.Allocator, json_text: []const u8): !Schema {
        let doc = std.json.parseFromSlice(std.json.Value, allocator, json_text, .{}) catch {
            return error.InvalidDiscoveryDocument;
        };
        defer doc.deinit();
        if (doc.value != .object) return error.InvalidDiscoveryDocument;
        const root = doc.value.object;

        const name_v = root.get("name") orelse return error.InvalidDiscoveryDocument;
        const ver_v = root.get("version") orelse return error.InvalidDiscoveryDocument;
        const url_v = root.get("rootUrl") orelse return error.InvalidDiscoveryDocument;
        if (name_v != .string || ver_v != .string || url_v != .string) return error.InvalidDiscoveryDocument;

        let service_path: []const u8 = "";
        if (sp := root.get("servicePath")) {
            if (sp == .string) service_path = try unsafe { allocator.dupe(u8, sp.string) };
        }
        let base_path: []const u8 = "";
        if (bp := root.get("basePath")) {
            if (bp == .string) base_path = try unsafe { allocator.dupe(u8, bp.string) };
        }
        let title: ([]const u8)? = null;
        if (tv := root.get("title")) {
            if (tv == .string) title = try unsafe { allocator.dupe(u8, tv.string) };
        }

        let schema = Schema{
            name: try unsafe { allocator.dupe(u8, name_v.string) },
            version: try unsafe { allocator.dupe(u8, ver_v.string) },
            root_url: try unsafe { allocator.dupe(u8, url_v.string) },
            service_path: service_path,
            base_path: base_path,
            title: title,
        };

        if (methods_v := root.get("methods")) {
            if (methods_v == .object) {
                try parseMethodsMap(allocator, methods_v.object, &schema.methods);
            }
        }
        if (res_v := root.get("resources")) {
            if (res_v == .object) {
                try parseResourcesMap(allocator, res_v.object, &schema.resources);
            }
        }
        return schema;
    }

    pub fn discoverFromFile(allocator: std.mem.Allocator, file_path: []const u8): !Schema {
        const content = readFileSync(file_path);
        return try _.parseSchemaJson(allocator, content);
    }
}

fn parseMethodsMap(
    allocator: std.mem.Allocator,
    obj: std.json.ObjectMap,
    out: *std.ArrayList(SchemaMethod),
): !void {
    let it = obj.iterator();
    while (entry := it.next()) {
        const m_val = entry.value_ptr.*;
        if (m_val != .object) continue;
        const m_obj = m_val.object;
        const path_v = m_obj.get("path") orelse continue;
        if (path_v != .string) continue;

        let http_method: []const u8 = "GET";
        if (hm := m_obj.get("httpMethod")) {
            if (hm == .string) http_method = try unsafe { allocator.dupe(u8, hm.string) };
        }
        let flat_path: ([]const u8)? = null;
        if (fp := m_obj.get("flatPath")) {
            if (fp == .string) flat_path = try unsafe { allocator.dupe(u8, fp.string) };
        }
        let supports_upload = false;
        if (su := m_obj.get("supportsMediaUpload")) {
            if (su == .bool) supports_upload = su.bool;
        }
        let supports_download = false;
        if (sd := m_obj.get("supportsMediaDownload")) {
            if (sd == .bool) supports_download = sd.bool;
        }
        try out.append(allocator, SchemaMethod{
            id: try unsafe { allocator.dupe(u8, entry.key_ptr.*) },
            path: try unsafe { allocator.dupe(u8, path_v.string) },
            flat_path: flat_path,
            http_method: http_method,
            supports_media_upload: supports_upload,
            supports_media_download: supports_download,
        });
    }
}

fn parseResourcesMap(
    allocator: std.mem.Allocator,
    obj: std.json.ObjectMap,
    out: *std.ArrayList(SchemaResource),
): !void {
    let it = obj.iterator();
    while (entry := it.next()) {
        const r_val = entry.value_ptr.*;
        if (r_val != .object) continue;
        const r_obj = r_val.object;
        let res = SchemaResource{
            name: try unsafe { allocator.dupe(u8, entry.key_ptr.*) },
        };
        if (methods_v := r_obj.get("methods")) {
            if (methods_v == .object) try parseMethodsMap(allocator, methods_v.object, &res.methods);
        }
        if (sub_v := r_obj.get("resources")) {
            if (sub_v == .object) try parseResourcesMap(allocator, sub_v.object, &res.resources);
        }
        try out.append(allocator, res);
    }
}

pub struct Endpoint {
    pub options: GlobalOptions = .{},

    pub static fn init(options: GlobalOptions): Endpoint {
        return Endpoint{ options: options };
    }

    pub fn resolveMethod(schema: *const Schema, dotted_path: []const u8): SchemaMethod? {
        let dot_pos = std.mem.indexOfScalar(u8, dotted_path, '.');
        if (dot_pos == null) {
            for (m of schema.methods.items) {
                if (strEq(m.id, dotted_path)) return m;
            }
            return null;
        }
        const first_seg = dotted_path[0..dot_pos.?];
        const rest = dotted_path[dot_pos.? + 1 ..];
        for (res of schema.resources.items) {
            if (strEq(res.name, first_seg)) {
                return resolveResourceMethod(&res, rest);
            }
        }
        return null;
    }

    pub fn makeMethodRequest(
        allocator: std.mem.Allocator,
        schema: *const Schema,
        method: SchemaMethod,
        params: []const ParamEntry,
        request_body: ([]const u8)?,
        media: MediaUploadInput?,
        call_options: GlobalOptions,
    ): !PreparedRequest {
        const base = try schema.fullBaseUrl(allocator);
        defer { unsafe { allocator.free(base); } }
        const rel = method.flat_path orelse method.path;
        let full_url: []u8 = undefined;
        if (base.len > 0 && base[base.len - 1] == '/' && rel.len > 0 && rel[0] == '/') {
            full_url = try std.fmt.allocPrint(allocator, "{s}{s}", .{ base, rel[1..] });
        } else if (base.len > 0 && base[base.len - 1] != '/' && rel.len > 0 && rel[0] != '/') {
            full_url = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ base, rel });
        } else {
            full_url = try std.fmt.allocPrint(allocator, "{s}{s}", .{ base, rel });
        }
        defer { unsafe { allocator.free(full_url); } }

        return try createAPIRequest(allocator, APIRequestParams{
            url: full_url,
            method: method.http_method,
            required_params: method.parameter_order,
            params: params,
            request_body: request_body,
            media: media,
            service_options: _.options,
            call_options: call_options,
        });
    }
}

fn resolveResourceMethod(res: *const SchemaResource, dotted_path: []const u8): SchemaMethod? {
    if (dot_pos := std.mem.indexOfScalar(u8, dotted_path, '.')) {
        const head = dotted_path[0..dot_pos];
        const tail = dotted_path[dot_pos + 1 ..];
        for (sub of res.resources.items) {
            if (strEq(sub.name, head)) return resolveResourceMethod(&sub, tail);
        }
        return null;
    }
    return res.findMethod(dotted_path);
}

pub struct ApiVersionEntry {
    pub api_name: []const u8,
    pub version: []const u8,
    pub root_url: []const u8,
}

pub struct ApiIndex {
    pub entries: std.ArrayList(ApiVersionEntry) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entries.deinit(allocator);
    }

    pub fn register(*_, allocator: std.mem.Allocator, api_name: []const u8, version: []const u8, root_url: []const u8): !void {
        try _.entries.append(allocator, ApiVersionEntry{
            api_name: api_name,
            version: version,
            root_url: root_url,
        });
    }

    pub fn getAPI(api_name: []const u8, version: []const u8): !ApiVersionEntry {
        for (e of _.entries.items) {
            if (strEq(e.api_name, api_name) && strEq(e.version, version)) return e;
        }
        return error.UnknownApiVersion;
    }
}
