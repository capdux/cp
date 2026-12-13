// packages/rmcp/src/service_handler.cp — MCP ToolRouter, PromptRouter, SkillCatalog, TaskManager, Server & Client Runtime

const std = @import("std");
import {
    ProtocolVersion, protocolVersionStr, ErrorData, RequestId, JsonRpcRequest, JsonRpcResponse,
    Implementation, ClientCapabilities, ServerCapabilities, InitializeRequestParam, InitializeResult,
} from "./model_core.cp";
import { Tool, CallToolResult, Resource, Prompt, SkillDescriptor, McpTask, TaskStatus } from "./model_entities.cp";

pub struct ToolRouter {
    pub tools: [32]Tool;
    pub count: usize;

    pub static fn init(): ToolRouter { return std.mem.zeroes(ToolRouter); }

    pub fn addTool(*_, t: Tool): bool {
        if (_.count >= 32) { return false; }
        _.tools[_.count] = t;
        _.count += 1;
        return true;
    }

    pub fn hasTool(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (std.mem.eql(u8, _.tools[i].tool_name, name)) { return true; }
            i += 1;
        }
        return false;
    }

    pub fn listCount(): usize { return _.count; }
}

pub struct ResourceRegistry {
    pub resources: [32]Resource;
    pub count: usize;

    pub static fn init(): ResourceRegistry { return std.mem.zeroes(ResourceRegistry); }

    pub fn addResource(*_, r: Resource): bool {
        if (_.count >= 32) { return false; }
        _.resources[_.count] = r;
        _.count += 1;
        return true;
    }

    pub fn readResource(uri: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.count) {
            if (std.mem.eql(u8, _.resources[i].uri, uri)) { return _.resources[i].content_text; }
            i += 1;
        }
        return null;
    }
}

pub struct PromptRouter {
    pub prompts: [32]Prompt;
    pub count: usize;

    pub static fn init(): PromptRouter { return std.mem.zeroes(PromptRouter); }

    pub fn addPrompt(*_, p: Prompt): bool {
        if (_.count >= 32) { return false; }
        _.prompts[_.count] = p;
        _.count += 1;
        return true;
    }

    pub fn getPrompt(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.count) {
            if (std.mem.eql(u8, _.prompts[i].prompt_name, name)) { return _.prompts[i].template_text; }
            i += 1;
        }
        return null;
    }
}

pub struct SkillCatalog {
    pub skills: [32]SkillDescriptor;
    pub count: usize;

    pub static fn init(): SkillCatalog { return std.mem.zeroes(SkillCatalog); }

    pub fn register(*_, sk: SkillDescriptor): bool {
        if (_.count >= 32) { return false; }
        _.skills[_.count] = sk;
        _.count += 1;
        return true;
    }

    pub fn find(skill_id: []const u8): (SkillDescriptor)? {
        let i: usize = 0;
        while (i < _.count) {
            if (std.mem.eql(u8, _.skills[i].skill_id, skill_id)) { return _.skills[i]; }
            i += 1;
        }
        return null;
    }
}

pub struct TaskManager {
    pub tasks: [32]McpTask;
    pub count: usize;
    pub next_id: u64;

    pub static fn init(): TaskManager {
        let tm = std.mem.zeroes(TaskManager);
        tm.next_id = 1;
        return tm;
    }

    pub fn spawn(*_, method: []const u8): u64 {
        let id = _.next_id;
        _.next_id += 1;
        if (_.count < 32) {
            _.tasks[_.count] = McpTask.init(id, method);
            _.count += 1;
        }
        return id;
    }

    pub fn complete(*_, id: u64, result_text: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.tasks[i].task_id == id) { _.tasks[i].complete(result_text); return true; }
            i += 1;
        }
        return false;
    }

    pub fn cancel(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.tasks[i].task_id == id) { _.tasks[i].cancel(); return true; }
            i += 1;
        }
        return false;
    }

    pub fn getStatus(id: u64): (TaskStatus)? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.tasks[i].task_id == id) { return _.tasks[i].status; }
            i += 1;
        }
        return null;
    }
}

pub struct McpServer {
    pub server_info: Implementation;
    pub capabilities: ServerCapabilities;
    pub initialized: bool;
    pub tools: ToolRouter;
    pub resources: ResourceRegistry;
    pub prompts: PromptRouter;
    pub skills: SkillCatalog;
    pub tasks: TaskManager;
    pub requests_handled: u64;

    pub static fn init(name: []const u8, ver: []const u8): McpServer {
        let caps = ServerCapabilities.init();
        * = caps.enableTools(true);
        * = caps.enableResources(true, true);
        * = caps.enablePrompts(true);
        * = caps.enableLogging();
        * = caps.enableTasks();
        return McpServer {
            server_info: Implementation.init(name, ver),
            capabilities: caps,
            initialized: false,
            tools: ToolRouter.init(),
            resources: ResourceRegistry.init(),
            prompts: PromptRouter.init(),
            skills: SkillCatalog.init(),
            tasks: TaskManager.init(),
            requests_handled: 0,
        };
    }

    pub fn handleInitialize(*_, req: InitializeRequestParam): InitializeResult {
        * = req;
        _.initialized = true;
        _.requests_handled += 1;
        return InitializeResult.init(_.server_info, _.capabilities);
    }

    pub fn handleRequest(*_, req: JsonRpcRequest): JsonRpcResponse {
        _.requests_handled += 1;
        if (std.mem.eql(u8, req.method, "ping")) {
            return JsonRpcResponse.ok(req.id, "{}");
        }
        if (std.mem.eql(u8, req.method, "initialize")) {
            _.initialized = true;
            return JsonRpcResponse.ok(req.id, "{\"protocolVersion\":\"2025-11-25\"}");
        }
        if (std.mem.eql(u8, req.method, "tools/list")) {
            return JsonRpcResponse.ok(req.id, "{\"tools\":[]}");
        }
        if (std.mem.eql(u8, req.method, "resources/list")) {
            return JsonRpcResponse.ok(req.id, "{\"resources\":[]}");
        }
        if (std.mem.eql(u8, req.method, "prompts/list")) {
            return JsonRpcResponse.ok(req.id, "{\"prompts\":[]}");
        }
        return JsonRpcResponse.fail(req.id, ErrorData.methodNotFound("Method not found"));
    }

    pub fn callTool(*_, name: []const u8, args_json: []const u8): CallToolResult {
        _.requests_handled += 1;
        if (!_.tools.hasTool(name)) {
            return CallToolResult.failure("Tool not found");
        }
        return CallToolResult.success(args_json);
    }
}
