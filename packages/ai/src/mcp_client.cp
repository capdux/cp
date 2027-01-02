// Model Context Protocol (MCP) JSON-RPC 2.0 Client & ToolSet Bridge
// Supports MCP initialize handshake, tools/list, tools/call, resources/list, resources/read,
// prompts/list, prompts/get, and converting MCP tool descriptors into AI SDK ToolSet.

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, parseJson, stringifyJson } from "./types.cp";
import { Schema } from "./schema.cp";
import { ToolSet, ToolDefinition, ToolExecuteFn } from "./tool.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const MCP_PROTOCOL_VERSION: string = "2025-03-26";
pub const JSONRPC_VERSION: string = "2.0";

pub struct JsonRpcRequest {
    id: i64 = 1,
    method: string,
    params: JSONValue = JSONValue.nil(),

    pub fn toJson(allocator: std.mem.Allocator): !string {
        let entries = ManagedVec<JSONEntry>.init(allocator);
        try entries.push(JSONEntry{ key: "jsonrpc", value: JSONValue.fromString(JSONRPC_VERSION) });
        try entries.push(JSONEntry{ key: "id", value: JSONValue.fromInt(_.id) });
        try entries.push(JSONEntry{ key: "method", value: JSONValue.fromString(_.method) });
        if (!_.params.isNull()) {
            try entries.push(JSONEntry{ key: "params", value: _.params });
        }
        return try stringifyJson(allocator, JSONValue.fromObject(entries.items));
    }
}

pub struct JsonRpcError {
    code: i64 = -32603,
    message: string = "",
    data: JSONValue = JSONValue.nil(),
}

pub struct JsonRpcResponse {
    id: i64 = 0,
    result: JSONValue = JSONValue.nil(),
    rpc_error: JsonRpcError? = null,

    pub fn isError(): bool {
        return _.rpc_error != null;
    }
}

pub fn parseJsonRpcResponse(allocator: std.mem.Allocator, raw: string): !JsonRpcResponse {
    let root = try parseJson(allocator, raw);
    let id = root.getIntField("id") orelse 0;
    if (eo := root.getField("error")) {
        if (!eo.isNull()) {
            return JsonRpcResponse{
                id: id,
                rpc_error: JsonRpcError{
                    code: eo.getIntField("code") orelse -32603,
                    message: eo.getStringField("message") orelse "JSON-RPC error",
                    data: eo.getField("data") orelse JSONValue.nil(),
                },
            };
        }
    }
    return JsonRpcResponse{
        id: id,
        result: root.getField("result") orelse JSONValue.nil(),
    };
}

// ============================================================================
// MCP Tool, Resource & Prompt Descriptors
// ============================================================================

pub struct McpToolDescriptor {
    name: string,
    description: string = "",
    input_schema_json: string = "{}",
}

pub struct McpResourceDescriptor {
    uri: string,
    name: string,
    description: string = "",
    mime_type: string = "",
}

pub struct McpPromptDescriptor {
    name: string,
    description: string = "",
}

pub struct McpServerCapabilities {
    supports_tools: bool = false,
    supports_resources: bool = false,
    supports_prompts: bool = false,
    supports_logging: bool = false,
}

pub struct McpClient {
    client_name: string = "cp-ai-sdk",
    client_version: string = "7.1.1",
    next_id: i64 = 1,
    initialized: bool = false,
    server_name: string = "",
    server_version: string = "",
    capabilities: McpServerCapabilities = McpServerCapabilities{},
    tools: ManagedVec<McpToolDescriptor> = ManagedVec<McpToolDescriptor>.init(std.heap.page_allocator),
    resources: ManagedVec<McpResourceDescriptor> = ManagedVec<McpResourceDescriptor>.init(std.heap.page_allocator),
    prompts: ManagedVec<McpPromptDescriptor> = ManagedVec<McpPromptDescriptor>.init(std.heap.page_allocator),

    pub static fn init(client_name: string, client_version: string): McpClient {
        return McpClient{
            client_name: if (client_name.len > 0) client_name else "cp-ai-sdk",
            client_version: if (client_version.len > 0) client_version else "7.1.1",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.tools.deinit();
        _.resources.deinit();
        _.prompts.deinit();
    }

    pub fn buildInitializeRequest(*_, allocator: std.mem.Allocator): !string {
        let info_e = try unsafe { allocator.alloc(JSONEntry, 2) };
        info_e[0] = JSONEntry{ key: "name", value: JSONValue.fromString(_.client_name) };
        info_e[1] = JSONEntry{ key: "version", value: JSONValue.fromString(_.client_version) };

        let params_e = try unsafe { allocator.alloc(JSONEntry, 2) };
        params_e[0] = JSONEntry{ key: "protocolVersion", value: JSONValue.fromString(MCP_PROTOCOL_VERSION) };
        params_e[1] = JSONEntry{ key: "clientInfo", value: JSONValue.fromObject(info_e) };

        let req = JsonRpcRequest{
            id: _.next_id,
            method: "initialize",
            params: JSONValue.fromObject(params_e),
        };
        _.next_id += 1;
        return try req.toJson(allocator);
    }

    pub fn handleInitializeResponse(*_, allocator: std.mem.Allocator, raw_json: string): !void {
        let resp = try parseJsonRpcResponse(allocator, raw_json);
        if (resp.isError()) return error.McpInitializeFailed;
        if (si := resp.result.getField("serverInfo")) {
            _.server_name = si.getStringField("name") orelse "";
            _.server_version = si.getStringField("version") orelse "";
        }
        if (caps := resp.result.getField("capabilities")) {
            _.capabilities.supports_tools = caps.hasField("tools");
            _.capabilities.supports_resources = caps.hasField("resources");
            _.capabilities.supports_prompts = caps.hasField("prompts");
            _.capabilities.supports_logging = caps.hasField("logging");
        }
        _.initialized = true;
    }

    pub fn buildListToolsRequest(*_, allocator: std.mem.Allocator, cursor: string?): !string {
        let params = JSONValue.nil();
        if (c := cursor) {
            let pe = try unsafe { allocator.alloc(JSONEntry, 1) };
            pe[0] = JSONEntry{ key: "cursor", value: JSONValue.fromString(c) };
            params = JSONValue.fromObject(pe);
        }
        let req = JsonRpcRequest{
            id: _.next_id,
            method: "tools/list",
            params: params,
        };
        _.next_id += 1;
        return try req.toJson(allocator);
    }

    pub fn handleListToolsResponse(*_, allocator: std.mem.Allocator, raw_json: string): !usize {
        let resp = try parseJsonRpcResponse(allocator, raw_json);
        if (resp.isError()) return error.McpListToolsFailed;
        let added: usize = 0;
        if (t_jv := resp.result.getField("tools")) {
            if (arr := t_jv.asArray()) {
                for (item of arr) {
                    let name = item.getStringField("name") orelse continue;
                    let desc = item.getStringField("description") orelse "";
                    let schema_str: string = "{}";
                    if (is_jv := item.getField("inputSchema")) {
                        schema_str = try stringifyJson(allocator, is_jv);
                    }
                    if (_.tools.buf.len == 0) _.tools.alloc = allocator;
                    try _.tools.push(McpToolDescriptor{
                        name: name,
                        description: desc,
                        input_schema_json: schema_str,
                    });
                    added += 1;
                }
            }
        }
        return added;
    }

    pub fn buildCallToolRequest(
        *_,
        allocator: std.mem.Allocator,
        tool_name: string,
        arguments: JSONValue
    ): !string {
        let pe = try unsafe { allocator.alloc(JSONEntry, 2) };
        pe[0] = JSONEntry{ key: "name", value: JSONValue.fromString(tool_name) };
        pe[1] = JSONEntry{ key: "arguments", value: arguments };
        let req = JsonRpcRequest{
            id: _.next_id,
            method: "tools/call",
            params: JSONValue.fromObject(pe),
        };
        _.next_id += 1;
        return try req.toJson(allocator);
    }

    pub fn toToolSet(allocator: std.mem.Allocator, execute_bridge: ToolExecuteFn?): !ToolSet {
        let ts = ToolSet.init();
        errdefer ts.deinit(allocator);
        for (mt of _.tools.items) {
            try ts.add(allocator, ToolDefinition{
                name: mt.name,
                description: mt.description,
                input_schema: Schema.fromRawJson(mt.input_schema_json),
                execute: execute_bridge,
                is_dynamic: true,
            });
        }
        return ts;
    }
}
