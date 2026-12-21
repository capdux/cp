// Source: cp/lib/mcp/server.cp (MCP 2025-03-26 JSON-RPC 2.0 router and capability server)
const std = @import("std");
import proto from "./protocol.cp";
import { OwnedBytes, ManagedVec } from "cap:col";

pub const ToolHandler = *const fn (alloc: std.mem.Allocator, arguments_json: []const u8) anyerror!proto.McpToolResult;
pub const ResourceReader = *const fn (alloc: std.mem.Allocator, uri: []const u8) anyerror![]u8;
pub const PromptBuilder = *const fn (alloc: std.mem.Allocator, arguments_json: []const u8) anyerror![]u8;

struct RegisteredTool {
    def: proto.McpToolDef,
    handler: ToolHandler,
}

struct RegisteredResource {
    def: proto.McpResourceDef,
    reader: ResourceReader,
}

struct RegisteredPrompt {
    def: proto.McpPromptDef,
    builder: PromptBuilder,
}

pub struct McpServer {
    alloc: std.mem.Allocator,
    name: []const u8,
    version: []const u8,
    initialized: bool,
    tools: ManagedVec<RegisteredTool>,
    resources: ManagedVec<RegisteredResource>,
    prompts: ManagedVec<RegisteredPrompt>,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, version: []const u8): McpServer {
        return McpServer{
            .alloc = alloc,
            .name = name,
            .version = version,
            .initialized = false,
            .tools = ManagedVec<RegisteredTool>.init(alloc),
            .resources = ManagedVec<RegisteredResource>.init(alloc),
            .prompts = ManagedVec<RegisteredPrompt>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.tools.deinit();
        _.resources.deinit();
        _.prompts.deinit();
    }

    pub fn registerTool(*_, def: proto.McpToolDef, handler: ToolHandler): !void {
        try _.tools.push(RegisteredTool{ .def = def, .handler = handler });
    }

    pub fn registerResource(*_, def: proto.McpResourceDef, reader: ResourceReader): !void {
        try _.resources.push(RegisteredResource{ .def = def, .reader = reader });
    }

    pub fn registerPrompt(*_, def: proto.McpPromptDef, builder: PromptBuilder): !void {
        try _.prompts.push(RegisteredPrompt{ .def = def, .builder = builder });
    }

    fn buildInitializeResult(): !OwnedBytes {
        let out = OwnedBytes.init(_.alloc);

        try out.appendSlice("{\"protocolVersion\":");
        try proto.appendJsonString(&out, _.alloc, proto.MCP_PROTOCOL_VERSION);
        try out.appendSlice(",\"capabilities\":{");
        let need_comma = false;
        if (_.tools.items.len > 0) {
            try out.appendSlice("\"tools\":{}");
            need_comma = true;
        }
        if (_.resources.items.len > 0) {
            if (need_comma) try out.appendByte(',');
            try out.appendSlice("\"resources\":{}");
            need_comma = true;
        }
        if (_.prompts.items.len > 0) {
            if (need_comma) try out.appendByte(',');
            try out.appendSlice("\"prompts\":{}");
        }
        try out.appendSlice("},\"serverInfo\":{\"name\":");
        try proto.appendJsonString(&out, _.alloc, _.name);
        try out.appendSlice(",\"version\":");
        try proto.appendJsonString(&out, _.alloc, _.version);
        try out.appendSlice("}}");
        return out;
    }

    fn buildToolsListResult(): !OwnedBytes {
        let out = OwnedBytes.init(_.alloc);

        try out.appendSlice("{\"tools\":[");
        let idx: usize = 0;
        while (idx < _.tools.items.len) {
            const t = _.tools.items[idx];
            if (idx > 0) try out.appendByte(',');
            try out.appendSlice("{\"name\":");
            try proto.appendJsonString(&out, _.alloc, t.def.name);
            try out.appendSlice(",\"description\":");
            try proto.appendJsonString(&out, _.alloc, t.def.description);
            try out.appendSlice(",\"inputSchema\":");
            try out.appendSlice(t.def.input_schema_json);
            try out.appendByte('}');
            idx += 1;
        }
        try out.appendSlice("]}");
        return out;
    }

    fn encodeToolResult(res: proto.McpToolResult): !OwnedBytes {
        let out = OwnedBytes.init(_.alloc);

        try out.appendSlice("{\"content\":[");
        let idx: usize = 0;
        while (idx < res.content.len) {
            const item = res.content[idx];
            if (idx > 0) try out.appendByte(',');
            try out.appendSlice("{\"type\":");
            try proto.appendJsonString(&out, _.alloc, item.content_type);
            try out.appendSlice(",\"text\":");
            try proto.appendJsonString(&out, _.alloc, item.text);
            if (mt := item.mime_type) {
                try out.appendSlice(",\"mimeType\":");
                try proto.appendJsonString(&out, _.alloc, mt);
            }
            try out.appendByte('}');
            idx += 1;
        }
        try out.appendSlice("],\"isError\":");
        try out.appendSlice(if (res.is_error) "true" else "false");
        try out.appendByte('}');
        return out;
    }

    fn buildResourcesListResult(): !OwnedBytes {
        let out = OwnedBytes.init(_.alloc);

        try out.appendSlice("{\"resources\":[");
        let idx: usize = 0;
        while (idx < _.resources.items.len) {
            const r = _.resources.items[idx];
            if (idx > 0) try out.appendByte(',');
            try out.appendSlice("{\"uri\":");
            try proto.appendJsonString(&out, _.alloc, r.def.uri);
            try out.appendSlice(",\"name\":");
            try proto.appendJsonString(&out, _.alloc, r.def.name);
            try out.appendSlice(",\"description\":");
            try proto.appendJsonString(&out, _.alloc, r.def.description);
            try out.appendSlice(",\"mimeType\":");
            try proto.appendJsonString(&out, _.alloc, r.def.mime_type);
            try out.appendByte('}');
            idx += 1;
        }
        try out.appendSlice("]}");
        return out;
    }

    fn buildPromptsListResult(): !OwnedBytes {
        let out = OwnedBytes.init(_.alloc);

        try out.appendSlice("{\"prompts\":[");
        let idx: usize = 0;
        while (idx < _.prompts.items.len) {
            const p = _.prompts.items[idx];
            if (idx > 0) try out.appendByte(',');
            try out.appendSlice("{\"name\":");
            try proto.appendJsonString(&out, _.alloc, p.def.name);
            try out.appendSlice(",\"description\":");
            try proto.appendJsonString(&out, _.alloc, p.def.description);
            try out.appendSlice(",\"arguments\":");
            try out.appendSlice(p.def.arguments_json);
            try out.appendByte('}');
            idx += 1;
        }
        try out.appendSlice("]}");
        return out;
    }

    pub fn handleMessage(*_, raw_json: []const u8): !([]u8)? {
        let req = proto.decodeRequest(_.alloc, raw_json) catch |e| {
            if (e == error.ParseError) {
                return try proto.encodeErrorResponse(_.alloc, proto.McpId.none(), proto.JSONRPC_PARSE_ERROR, "Parse error", null);
            }
            return try proto.encodeErrorResponse(_.alloc, proto.McpId.none(), proto.JSONRPC_INVALID_REQUEST, "Invalid Request", null);
        };
        defer req.deinit(_.alloc);

        if (std.mem.eql(u8, req.method, "initialize")) {
            _.initialized = true;
            if (req.is_notification) {
                return null;
            }
            let res_json = try _.buildInitializeResult();
            return try proto.encodeResponse(_.alloc, proto.McpResponse{
                .id = req.id,
                .result_json = res_json.asSlice(),
            });
        }

        if (std.mem.eql(u8, req.method, "notifications/initialized")) {
            _.initialized = true;
            return null;
        }

        if (std.mem.eql(u8, req.method, "ping")) {
            if (req.is_notification) {
                return null;
            }
            return try proto.encodeResponse(_.alloc, proto.McpResponse{
                .id = req.id,
                .result_json = "{}",
            });
        }

        if (!_.initialized) {
            if (req.is_notification) {
                return null;
            }
            return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_INVALID_REQUEST, "Server not initialized", null);
        }

        if (std.mem.eql(u8, req.method, "tools/list")) {
            let res_json = try _.buildToolsListResult();
            return try proto.encodeResponse(_.alloc, proto.McpResponse{
                .id = req.id,
                .result_json = res_json.asSlice(),
            });
        }

        if (std.mem.eql(u8, req.method, "tools/call")) {
            const tool_name_opt = try proto.extractJsonStringField(_.alloc, req.params_json, "name");
            if (tool_name_opt == null) {
                return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_INVALID_PARAMS, "Missing tool name", null);
            }
            const tool_name = tool_name_opt.?;
            defer {
                unsafe {
                    _.alloc.free(tool_name);
                }
            }

            const args_json = proto.extractJsonRawField(req.params_json, "arguments") orelse "{}";
            for (t of _.tools.items) {
                if (std.mem.eql(u8, t.def.name, tool_name)) {
                    const tool_res = t.handler(_.alloc, args_json) catch |e| {
                        let err_msg = OwnedBytes.init(_.alloc);
                        try err_msg.appendFmt("Tool execution failed: {s}", .{@errorName(e)});
                        const err_items: [1]proto.McpContent = [proto.McpContent.makeText(err_msg.asSlice())];
                        const err_res = proto.McpToolResult.fail(&err_items);
                        let res_json = try _.encodeToolResult(err_res);
                        return try proto.encodeResponse(_.alloc, proto.McpResponse{
                            .id = req.id,
                            .result_json = res_json.asSlice(),
                        });
                    };
                    let res_json = try _.encodeToolResult(tool_res);
                    for (c of tool_res.content) {
                        unsafe {
                            _.alloc.free(c.text);
                        }
                    }
                    if (tool_res.content.len > 0) {
                        unsafe {
                            _.alloc.free(tool_res.content);
                        }
                    }
                    return try proto.encodeResponse(_.alloc, proto.McpResponse{
                        .id = req.id,
                        .result_json = res_json.asSlice(),
                    });
                }
            }
            return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_INVALID_PARAMS, "Unknown tool", tool_name);
        }

        if (std.mem.eql(u8, req.method, "resources/list")) {
            let res_json = try _.buildResourcesListResult();
            return try proto.encodeResponse(_.alloc, proto.McpResponse{
                .id = req.id,
                .result_json = res_json.asSlice(),
            });
        }

        if (std.mem.eql(u8, req.method, "resources/read")) {
            const uri_opt = try proto.extractJsonStringField(_.alloc, req.params_json, "uri");
            if (uri_opt == null) {
                return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_INVALID_PARAMS, "Missing resource uri", null);
            }
            const uri = uri_opt.?;
            defer {
                unsafe {
                    _.alloc.free(uri);
                }
            }

            for (r of _.resources.items) {
                if (std.mem.eql(u8, r.def.uri, uri)) {
                    const body = try r.reader(_.alloc, uri);
                    defer {
                        unsafe {
                            _.alloc.free(body);
                        }
                    }

                    let out = OwnedBytes.init(_.alloc);
                    try out.appendSlice("{\"contents\":[{\"uri\":");
                    try proto.appendJsonString(&out, _.alloc, uri);
                    try out.appendSlice(",\"mimeType\":");
                    try proto.appendJsonString(&out, _.alloc, r.def.mime_type);
                    try out.appendSlice(",\"text\":");
                    try proto.appendJsonString(&out, _.alloc, body);
                    try out.appendSlice("}]}");
                    return try proto.encodeResponse(_.alloc, proto.McpResponse{
                        .id = req.id,
                        .result_json = out.asSlice(),
                    });
                }
            }
            return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_INVALID_PARAMS, "Unknown resource", uri);
        }

        if (std.mem.eql(u8, req.method, "prompts/list")) {
            let res_json = try _.buildPromptsListResult();
            return try proto.encodeResponse(_.alloc, proto.McpResponse{
                .id = req.id,
                .result_json = res_json.asSlice(),
            });
        }

        if (std.mem.eql(u8, req.method, "prompts/get")) {
            const prompt_name_opt = try proto.extractJsonStringField(_.alloc, req.params_json, "name");
            if (prompt_name_opt == null) {
                return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_INVALID_PARAMS, "Missing prompt name", null);
            }
            const prompt_name = prompt_name_opt.?;
            defer {
                unsafe {
                    _.alloc.free(prompt_name);
                }
            }

            const args_json = proto.extractJsonRawField(req.params_json, "arguments") orelse "{}";
            for (p of _.prompts.items) {
                if (std.mem.eql(u8, p.def.name, prompt_name)) {
                    const prompt_text = try p.builder(_.alloc, args_json);
                    defer {
                        unsafe {
                            _.alloc.free(prompt_text);
                        }
                    }

                    let out = OwnedBytes.init(_.alloc);
                    try out.appendSlice("{\"description\":");
                    try proto.appendJsonString(&out, _.alloc, p.def.description);
                    try out.appendSlice(",\"messages\":[{\"role\":\"user\",\"content\":{\"type\":\"text\",\"text\":");
                    try proto.appendJsonString(&out, _.alloc, prompt_text);
                    try out.appendSlice("}}]}");
                    return try proto.encodeResponse(_.alloc, proto.McpResponse{
                        .id = req.id,
                        .result_json = out.asSlice(),
                    });
                }
            }
            return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_INVALID_PARAMS, "Unknown prompt", prompt_name);
        }

        if (req.is_notification) {
            return null;
        }
        return try proto.encodeErrorResponse(_.alloc, req.id, proto.JSONRPC_METHOD_NOT_FOUND, "Method not found", req.method);
    }
}
