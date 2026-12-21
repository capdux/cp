// googleapis-common/src/schema.cp — Discovery Schema, GlobalOptions, Request/Response & Error types
const std = @import("std");
import { eqIgnoreCase, strEq } from "cap:ascii";

pub err GoogleApiError {
    MissingRequiredParameter,
    InvalidUrlTemplate,
    InvalidDiscoveryDocument,
    UnknownApiVersion,
    UnsupportedMethod,
    HttpStatusError,
    InvalidMediaUpload,
    OutOfMemory,
}

pub fn isBrowser(): bool {
    return false;
}

pub struct HeaderEntry {
    pub name: []u8,
    pub value: []u8,
}

pub struct ParamEntry {
    pub key: []u8,
    pub value: []u8,
}

pub struct UserAgentDirective {
    pub product: []const u8,
    pub version: []const u8,
    pub comment: ([]const u8)? = null,
}

pub struct SchemaParameter {
    pub name: []const u8,
    pub location: []const u8 = "query",
    pub required: bool = false,
    pub repeated: bool = false,
    pub param_type: []const u8 = "string",
}

pub struct SchemaMediaUpload {
    pub accept: []const []const u8 = &.{},
    pub max_size: ([]const u8)? = null,
    pub simple_path: ([]const u8)? = null,
    pub resumable_path: ([]const u8)? = null,
}

pub struct SchemaMethod {
    pub id: []const u8,
    pub path: []const u8,
    pub flat_path: ([]const u8)? = null,
    pub http_method: []const u8 = "GET",
    pub description: ([]const u8)? = null,
    pub parameter_order: []const []const u8 = &.{},
    pub supports_media_upload: bool = false,
    pub supports_media_download: bool = false,
    pub media_upload: SchemaMediaUpload? = null,
}

pub struct SchemaResource {
    pub name: []const u8,
    pub methods: std.ArrayList(SchemaMethod) = .empty,
    pub resources: std.ArrayList(SchemaResource) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.methods.deinit(allocator);
        let i: usize = 0;
        while (i < _.resources.items.len) {
            _.resources.items[i].deinit(allocator);
            i += 1;
        }
        _.resources.deinit(allocator);
    }

    pub fn findMethod(method_name: []const u8): SchemaMethod? {
        for (m of _.methods.items) {
            if (strEq(m.id, method_name)) return m;
        }
        return null;
    }
}

pub struct Schema {
    pub name: []const u8,
    pub version: []const u8,
    pub root_url: []const u8,
    pub service_path: []const u8 = "",
    pub base_path: []const u8 = "",
    pub title: ([]const u8)? = null,
    pub methods: std.ArrayList(SchemaMethod) = .empty,
    pub resources: std.ArrayList(SchemaResource) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.methods.deinit(allocator);
        let i: usize = 0;
        while (i < _.resources.items.len) {
            _.resources.items[i].deinit(allocator);
            i += 1;
        }
        _.resources.deinit(allocator);
    }

    pub fn fullBaseUrl(allocator: std.mem.Allocator): ![]u8 {
        const sp = if (_.service_path.len > 0) _.service_path else _.base_path;
        if (_.root_url.len > 0 && _.root_url[_.root_url.len - 1] == '/' && sp.len > 0 && sp[0] == '/') {
            return try std.fmt.allocPrint(allocator, "{s}{s}", .{ _.root_url, sp[1..] });
        }
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ _.root_url, sp });
    }
}

pub struct MediaUploadInput {
    pub mime_type: ([]const u8)? = null,
    pub body: ([]const u8)? = null,
}

pub struct GlobalOptions {
    pub root_url: ([]const u8)? = null,
    pub api_key: ([]const u8)? = null,
    pub access_token: ([]const u8)? = null,
    pub user_agent_directives: []const UserAgentDirective = &.{},
    pub timeout_ms: u32 = 30000,
    pub retry: bool = false,
    pub http2: bool = false,
    pub quota_project_id: ([]const u8)? = null,
    pub universe_domain: []const u8 = "googleapis.com",
}

pub struct APIRequestParams {
    pub url: []const u8,
    pub method: []const u8 = "GET",
    pub media_url: ([]const u8)? = null,
    pub path_params: []const []const u8 = &.{},
    pub required_params: []const []const u8 = &.{},
    pub params: []const ParamEntry = &.{},
    pub headers: []const HeaderEntry = &.{},
    pub request_body: ([]const u8)? = null,
    pub resource_body: ([]const u8)? = null,
    pub media: MediaUploadInput? = null,
    pub global_options: GlobalOptions = .{},
    pub service_options: GlobalOptions = .{},
    pub call_options: GlobalOptions = .{},
}

pub struct PreparedRequest {
    pub method: []const u8,
    pub url: []u8,
    pub headers: std.ArrayList(HeaderEntry) = .empty,
    pub body: ([]u8)? = null,
    pub use_http2: bool = false,
    pub timeout_ms: u32 = 30000,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.url); }
        for (h of _.headers.items) {
            unsafe { allocator.free(h.name); }
            unsafe { allocator.free(h.value); }
        }
        _.headers.deinit(allocator);
        if (b := _.body) unsafe { allocator.free(b); }
    }

    pub fn setHeader(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (*h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) {
                unsafe { allocator.free(h.value); }
                h.value = try unsafe { allocator.dupe(u8, value) };
                return;
            }
        }
        try _.headers.append(allocator, HeaderEntry{
            name: try unsafe { allocator.dupe(u8, name) },
            value: try unsafe { allocator.dupe(u8, value) },
        });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }
}

pub struct GaxiosResponse {
    pub status: u16,
    pub status_text: []const u8 = "OK",
    pub headers: std.ArrayList(HeaderEntry) = .empty,
    pub data: []const u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (h of _.headers.items) {
            unsafe { allocator.free(h.name); }
            unsafe { allocator.free(h.value); }
        }
        _.headers.deinit(allocator);
    }

    pub fn isOk(): bool {
        return _.status >= 200 && _.status < 300;
    }
}

pub struct GaxiosError {
    pub message: []const u8,
    pub status: u16 = 0,
    pub code: ([]const u8)? = null,

    pub static fn init(message: []const u8, status: u16): GaxiosError {
        return GaxiosError{ message: message, status: status };
    }
}
