// Reference-hardened against paritytech/jsonrpsee (MIT) & JSON-RPC 2.0 / MCP
// Source: cp/lib/rpc/mcp.cp (Model Context Protocol Core Server Dispatcher)
// Pure CP Model Context Protocol (MCP) server dispatcher supporting initialize,
// notifications/initialized, ping, tools/list, tools/call & resources/list.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { JsonValue } from "../json/value.cp";
import { JsonParser } from "../json/parser.cp";
import { JsonSerializer } from "../json/serializer.cp";
import {
    ERR_PARSE,
    ERR_INVALID_REQUEST,
    ERR_METHOD_NOT_FOUND,
    ERR_INVALID_PARAMS,
    ERR_INTERNAL,
    JsonRpcId,
    JsonRpcError,
    JsonRpcRequest,
    JsonRpcCodec,
} from "./jsonrpc.cp";

pub const MCP_MAX_TOOLS: usize = 256;
pub const MCP_MAX_RESOURCES: usize = 256;

pub err McpError {
    InvalidToolName,
    InvalidResourceUri,
    TooManyTools,
    TooManyResources,
    OutOfMemory,
}

pub type McpToolHandler = *const fn (alloc: std.mem.Allocator, args_json: []const u8): anyerror![]const u8;

pub struct McpToolSpec {
    name: []const u8 = "",
    description: []const u8 = "",
    input_schema_json: []const u8 = "{\"type\":\"object\",\"properties\":{}}",
}

pub struct McpResourceSpec {
    uri: []const u8 = "",
    name: []const u8 = "",
    mime_type: []const u8 = "text/plain",
    description: []const u8 = "",
}

pub struct McpServerInfo {
    name: []const u8 = "cp-mcp-server",
    version: []const u8 = "1.0.0",
    protocol_version: []const u8 = "2024-11-05",
}

struct RegisteredTool {
    spec: McpToolSpec = McpToolSpec{},
    handler: McpToolHandler = undefined,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.spec.name.len > 0) alloc.free(_.spec.name);
            if (_.spec.description.len > 0) alloc.free(_.spec.description);
            if (_.spec.input_schema_json.len > 0) alloc.free(_.spec.input_schema_json);
        }
    }
}

struct RegisteredResource {
    spec: McpResourceSpec = McpResourceSpec{},

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.spec.uri.len > 0) alloc.free(_.spec.uri);
            if (_.spec.name.len > 0) alloc.free(_.spec.name);
            if (_.spec.mime_type.len > 0) alloc.free(_.spec.mime_type);
            if (_.spec.description.len > 0) alloc.free(_.spec.description);
        }
    }
}

pub struct McpServer {
    allocator: std.mem.Allocator = undefined,
    info: McpServerInfo = McpServerInfo{},
    tools: ManagedVec<RegisteredTool> = undefined,
    resources: ManagedVec<RegisteredResource> = undefined,
    initialized: bool = false,

    pub static fn init(alloc: std.mem.Allocator, info: McpServerInfo = McpServerInfo{}): McpServer {
        return McpServer{
            allocator: alloc,
            info: info,
            tools: ManagedVec<RegisteredTool>.init(alloc),
            resources: ManagedVec<RegisteredResource>.init(alloc),
            initialized: false,
        };
    }

    pub fn deinit(*_) {
        for (*t of _.tools.items) {
            t.deinit(_.allocator);
        }
        _.tools.deinit();

        for (*r of _.resources.items) {
            r.deinit(_.allocator);
        }
        _.resources.deinit();
    }

    pub fn toolCount(): usize {
        return _.tools.items.len;
    }

    pub fn resourceCount(): usize {
        return _.resources.items.len;
    }

    pub fn isInitialized(): bool {
        return _.initialized;
    }

    pub fn registerTool(*_, spec: McpToolSpec, handler_fn: McpToolHandler): ! {
        if (spec.name.len == 0) return McpError.InvalidToolName;
        let is_update = false;
        for (existing of _.tools.items) {
            if (std.mem.eql(u8, existing.spec.name, spec.name)) {
                is_update = true;
                break;
            }
        }
        if (!is_update && _.tools.items.len >= MCP_MAX_TOOLS) {
            return McpError.TooManyTools;
        }

        const owned_name = unsafe { _.allocator.dupe(u8, spec.name)? };
        errdefer unsafe { _.allocator.free(owned_name); }

        const owned_desc = unsafe { _.allocator.dupe(u8, spec.description)? };
        errdefer unsafe { _.allocator.free(owned_desc); }

        const schema_src = if (spec.input_schema_json.len > 0) spec.input_schema_json else "{\"type\":\"object\",\"properties\":{}}";
        const owned_schema = unsafe { _.allocator.dupe(u8, schema_src)? };
        errdefer unsafe { _.allocator.free(owned_schema); }

        for (*existing of _.tools.items) {
            if (std.mem.eql(u8, existing.spec.name, spec.name)) {
                existing.deinit(_.allocator);
                existing.spec = McpToolSpec{
                    name: owned_name,
                    description: owned_desc,
                    input_schema_json: owned_schema,
                };
                existing.handler = handler_fn;
                return;
            }
        }

        _.tools.push(RegisteredTool{
            spec: McpToolSpec{
                name: owned_name,
                description: owned_desc,
                input_schema_json: owned_schema,
            },
            handler: handler_fn,
        }) catch return error.OutOfMemory;
    }

    pub fn registerResource(*_, spec: McpResourceSpec): ! {
        if (spec.uri.len == 0) return McpError.InvalidResourceUri;
        let is_update = false;
        for (existing of _.resources.items) {
            if (std.mem.eql(u8, existing.spec.uri, spec.uri)) {
                is_update = true;
                break;
            }
        }
        if (!is_update && _.resources.items.len >= MCP_MAX_RESOURCES) {
            return McpError.TooManyResources;
        }

        const owned_uri = unsafe { _.allocator.dupe(u8, spec.uri)? };
        errdefer unsafe { _.allocator.free(owned_uri); }

        const owned_name = unsafe { _.allocator.dupe(u8, spec.name)? };
        errdefer unsafe { _.allocator.free(owned_name); }

        const mime_src = if (spec.mime_type.len > 0) spec.mime_type else "text/plain";
        const owned_mime = unsafe { _.allocator.dupe(u8, mime_src)? };
        errdefer unsafe { _.allocator.free(owned_mime); }

        const owned_desc = unsafe { _.allocator.dupe(u8, spec.description)? };
        errdefer unsafe { _.allocator.free(owned_desc); }

        for (*existing of _.resources.items) {
            if (std.mem.eql(u8, existing.spec.uri, spec.uri)) {
                existing.deinit(_.allocator);
                existing.spec = McpResourceSpec{
                    uri: owned_uri,
                    name: owned_name,
                    mime_type: owned_mime,
                    description: owned_desc,
                };
                return;
            }
        }

        _.resources.push(RegisteredResource{
            spec: McpResourceSpec{
                uri: owned_uri,
                name: owned_name,
                mime_type: owned_mime,
                description: owned_desc,
            },
        }) catch return error.OutOfMemory;
    }

    fn buildInitializeResult(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"protocolVersion\":") catch return error.OutOfMemory;
        JsonRpcCodec.appendEscapedJsonString(&out, _.info.protocol_version)?;
        out.appendSlice(",\"capabilities\":{\"tools\":{\"listChanged\":false},\"resources\":{\"subscribe\":false,\"listChanged\":false}},\"serverInfo\":{\"name\":") catch return error.OutOfMemory;
        JsonRpcCodec.appendEscapedJsonString(&out, _.info.name)?;
        out.appendSlice(",\"version\":") catch return error.OutOfMemory;
        JsonRpcCodec.appendEscapedJsonString(&out, _.info.version)?;
        out.appendSlice("}}") catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    fn buildToolsListResult(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"tools\":[") catch return error.OutOfMemory;
        let i: usize = 0;
        while (i < _.tools.items.len) : (i += 1) {
            if (i > 0) out.appendByte(',') catch return error.OutOfMemory;
            const t = _.tools.items[i].spec;
            out.appendSlice("{\"name\":") catch return error.OutOfMemory;
            JsonRpcCodec.appendEscapedJsonString(&out, t.name)?;
            out.appendSlice(",\"description\":") catch return error.OutOfMemory;
            JsonRpcCodec.appendEscapedJsonString(&out, t.description)?;
            out.appendSlice(",\"inputSchema\":") catch return error.OutOfMemory;
            const trimmed_schema = std.mem.trim(u8, t.input_schema_json, " \t\r\n");
            if (trimmed_schema.len > 0) {
                out.appendSlice(trimmed_schema) catch return error.OutOfMemory;
            } else {
                out.appendSlice("{\"type\":\"object\",\"properties\":{}}") catch return error.OutOfMemory;
            }
            out.appendByte('}') catch return error.OutOfMemory;
        }
        out.appendSlice("]}") catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    fn buildResourcesListResult(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"resources\":[") catch return error.OutOfMemory;
        let i: usize = 0;
        while (i < _.resources.items.len) : (i += 1) {
            if (i > 0) out.appendByte(',') catch return error.OutOfMemory;
            const r = _.resources.items[i].spec;
            out.appendSlice("{\"uri\":") catch return error.OutOfMemory;
            JsonRpcCodec.appendEscapedJsonString(&out, r.uri)?;
            out.appendSlice(",\"name\":") catch return error.OutOfMemory;
            JsonRpcCodec.appendEscapedJsonString(&out, r.name)?;
            out.appendSlice(",\"mimeType\":") catch return error.OutOfMemory;
            JsonRpcCodec.appendEscapedJsonString(&out, r.mime_type)?;
            if (r.description.len > 0) {
                out.appendSlice(",\"description\":") catch return error.OutOfMemory;
                JsonRpcCodec.appendEscapedJsonString(&out, r.description)?;
            }
            out.appendByte('}') catch return error.OutOfMemory;
        }
        out.appendSlice("]}") catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    static fn buildToolCallResult(alloc: std.mem.Allocator, text: []const u8, is_error: bool): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        out.appendSlice("{\"content\":[{\"type\":\"text\",\"text\":") catch return error.OutOfMemory;
        JsonRpcCodec.appendEscapedJsonString(&out, text)?;
        if (is_error) {
            out.appendSlice("}],\"isError\":true}") catch return error.OutOfMemory;
        } else {
            out.appendSlice("}],\"isError\":false}") catch return error.OutOfMemory;
        }
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    fn findTool(name: []const u8): McpToolHandler? {
        for (t of _.tools.items) {
            if (std.mem.eql(u8, t.spec.name, name)) {
                return t.handler;
            }
        }
        return null;
    }

    pub fn handleRequestJson(*_, alloc: std.mem.Allocator, req_json: []const u8): ([]u8)?! {
        let tmp_arena = std.heap.ArenaAllocator.init(alloc);
        defer tmp_arena.deinit();
        const arena_alloc = tmp_arena.allocator();

        const req = JsonRpcCodec.parseRequest(arena_alloc, req_json) catch |e| {
            if (e == @as(anyerror, error.ParseError)) {
                const encoded = JsonRpcCodec.encodeError(alloc, JsonRpcId.Null, JsonRpcError.parseError())?;
                return encoded;
            }
            if (e == @as(anyerror, error.InvalidParams)) {
                const encoded = JsonRpcCodec.encodeError(alloc, JsonRpcId.Null, JsonRpcError.invalidParams())?;
                return encoded;
            }
            const encoded = JsonRpcCodec.encodeError(alloc, JsonRpcId.Null, JsonRpcError.invalidRequest())?;
            return encoded;
        };

        if (req.isNotification()) {
            if (std.mem.eql(u8, req.method, "notifications/initialized")) {
                _.initialized = true;
            }
            return null;
        }

        if (std.mem.eql(u8, req.method, "initialize")) {
            const res_json = _.buildInitializeResult(arena_alloc)?;
            const encoded = JsonRpcCodec.encodeSuccess(alloc, req.id, res_json)?;
            return encoded;
        }

        if (std.mem.eql(u8, req.method, "ping")) {
            const encoded = JsonRpcCodec.encodeSuccess(alloc, req.id, "{}")?;
            return encoded;
        }

        if (std.mem.eql(u8, req.method, "tools/list")) {
            const res_json = _.buildToolsListResult(arena_alloc)?;
            const encoded = JsonRpcCodec.encodeSuccess(alloc, req.id, res_json)?;
            return encoded;
        }

        if (std.mem.eql(u8, req.method, "resources/list")) {
            const res_json = _.buildResourcesListResult(arena_alloc)?;
            const encoded = JsonRpcCodec.encodeSuccess(alloc, req.id, res_json)?;
            return encoded;
        }

        if (std.mem.eql(u8, req.method, "tools/call")) {
            if (req.params_json.len == 0) {
                const encoded = JsonRpcCodec.encodeError(
                    alloc,
                    req.id,
                    JsonRpcError.init(ERR_INVALID_PARAMS, "Missing params for tools/call"),
                )?;
                return encoded;
            }
            const params_val = JsonParser.parse(arena_alloc, req.params_json) catch {
                const encoded = JsonRpcCodec.encodeError(alloc, req.id, JsonRpcError.invalidParams())?;
                return encoded;
            };
            if (!params_val.isObject()) {
                const encoded = JsonRpcCodec.encodeError(alloc, req.id, JsonRpcError.invalidParams())?;
                return encoded;
            }
            const name_val = params_val.get("name") ?? {
                const encoded = JsonRpcCodec.encodeError(
                    alloc,
                    req.id,
                    JsonRpcError.init(ERR_INVALID_PARAMS, "Missing tool name"),
                )?;
                return encoded;
            };
            const tool_name = name_val.asString() ?? {
                const encoded = JsonRpcCodec.encodeError(
                    alloc,
                    req.id,
                    JsonRpcError.init(ERR_INVALID_PARAMS, "Tool name must be a string"),
                )?;
                return encoded;
            };

            if (handler := _.findTool(tool_name)) {
                let args_json: []const u8 = "{}";
                if (args_val := params_val.get("arguments")) {
                    if (!args_val.isObject()) {
                        const encoded = JsonRpcCodec.encodeError(
                            alloc,
                            req.id,
                            JsonRpcError.init(ERR_INVALID_PARAMS, "Tool arguments must be an object"),
                        )?;
                        return encoded;
                    }
                    args_json = JsonSerializer.stringify(arena_alloc, args_val)?;
                }

                const tool_out = handler(arena_alloc, args_json) catch |tool_err| {
                    const err_msg: []const u8 = @errorName(tool_err);
                    const err_result = McpServer.buildToolCallResult(arena_alloc, err_msg, true)?;
                    const encoded = JsonRpcCodec.encodeSuccess(alloc, req.id, err_result)?;
                    return encoded;
                };

                const ok_result = McpServer.buildToolCallResult(arena_alloc, tool_out, false)?;
                const encoded = JsonRpcCodec.encodeSuccess(alloc, req.id, ok_result)?;
                return encoded;
            } else {
                const encoded = JsonRpcCodec.encodeError(
                    alloc,
                    req.id,
                    JsonRpcError.init(ERR_INVALID_PARAMS, "Unknown tool"),
                )?;
                return encoded;
            }
        }

        const encoded = JsonRpcCodec.encodeError(alloc, req.id, JsonRpcError.methodNotFound())?;
        return encoded;
    }
}
