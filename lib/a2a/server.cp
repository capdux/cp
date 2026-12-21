// Source: cp/lib/a2a/server.cp (A2A JSON-RPC task router, lifecycle state machine, capacity guards)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import * as proto from "./protocol.cp";

pub struct A2aServerConfig {
    max_tasks: usize = 1024,
    max_history_per_task: usize = 128,
    max_artifacts_per_task: usize = 64,
}

struct OwnedPart {
    kind: proto.PartKind,
    text: []u8,
    mime_type: []u8,
    uri: []u8,
    data_json: []u8,

    static fn fromPart(alloc: std.mem.Allocator, p: proto.Part): !OwnedPart {
        const t = unsafe { alloc.dupe(u8, p.text) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(t); } }
        const m = unsafe { alloc.dupe(u8, p.mime_type) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(m); } }
        const u = unsafe { alloc.dupe(u8, p.uri) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(u); } }
        const d = unsafe { alloc.dupe(u8, p.data_json) } catch return error.OutOfMemory;
        return .{
            .kind = p.kind,
            .text = t,
            .mime_type = m,
            .uri = u,
            .data_json = d,
        };
    }

    fn toPart(): proto.Part {
        return .{
            .kind = _.kind,
            .text = _.text,
            .mime_type = _.mime_type,
            .uri = _.uri,
            .data_json = _.data_json,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.text);
            alloc.free(_.mime_type);
            alloc.free(_.uri);
            alloc.free(_.data_json);
        }
    }
}

struct OwnedMessage {
    role: proto.MessageRole,
    message_id: []u8,
    parts: ManagedVec<OwnedPart>,

    static fn fromMessage(alloc: std.mem.Allocator, msg: proto.A2aMessage): !OwnedMessage {
        const mid = unsafe { alloc.dupe(u8, msg.message_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(mid); } }
        let parts = ManagedVec<OwnedPart>.init(alloc);
        errdefer {
            for (*op of parts.items) {
                op.deinit(alloc);
            }
            parts.deinit();
        }
        for (p of msg.parts) {
            const op = try OwnedPart.fromPart(alloc, p);
            parts.push(op) catch return error.OutOfMemory;
        }
        return .{
            .role = msg.role,
            .message_id = mid,
            .parts = parts,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.message_id); }
        for (*op of _.parts.items) {
            op.deinit(alloc);
        }
        _.parts.deinit();
    }
}

struct OwnedArtifact {
    artifact_id: []u8,
    name: []u8,
    description: []u8,
    parts: ManagedVec<OwnedPart>,
    index: usize,
    append: bool,
    last_chunk: bool,

    static fn fromArtifact(alloc: std.mem.Allocator, art: proto.Artifact): !OwnedArtifact {
        const aid = unsafe { alloc.dupe(u8, art.artifact_id) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(aid); } }
        const nm = unsafe { alloc.dupe(u8, art.name) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(nm); } }
        const desc = unsafe { alloc.dupe(u8, art.description) } catch return error.OutOfMemory;
        errdefer { unsafe { alloc.free(desc); } }
        let parts = ManagedVec<OwnedPart>.init(alloc);
        errdefer {
            for (*op of parts.items) {
                op.deinit(alloc);
            }
            parts.deinit();
        }
        for (p of art.parts) {
            const op = try OwnedPart.fromPart(alloc, p);
            parts.push(op) catch return error.OutOfMemory;
        }
        return .{
            .artifact_id = aid,
            .name = nm,
            .description = desc,
            .parts = parts,
            .index = art.index,
            .append = art.append,
            .last_chunk = art.last_chunk,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.artifact_id);
            alloc.free(_.name);
            alloc.free(_.description);
        }
        for (*op of _.parts.items) {
            op.deinit(alloc);
        }
        _.parts.deinit();
    }
}

pub struct A2aTask {
    id: []u8,
    context_id: []u8,
    state: proto.TaskState,
    history: ManagedVec<OwnedMessage>,
    artifacts: ManagedVec<OwnedArtifact>,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.id);
            alloc.free(_.context_id);
        }
        for (*m of _.history.items) {
            m.deinit(alloc);
        }
        _.history.deinit();
        for (*a of _.artifacts.items) {
            a.deinit(alloc);
        }
        _.artifacts.deinit();
    }

    pub fn historyLen(): usize {
        return _.history.items.len;
    }

    pub fn artifactLen(): usize {
        return _.artifacts.items.len;
    }
}

pub struct A2aServer {
    alloc: std.mem.Allocator,
    config: A2aServerConfig,
    card: proto.AgentCard,
    tasks: ManagedVec<A2aTask>,

    pub static fn init(alloc: std.mem.Allocator, card: proto.AgentCard, config: A2aServerConfig): A2aServer {
        return .{
            .alloc = alloc,
            .config = config,
            .card = card,
            .tasks = ManagedVec<A2aTask>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        for (*t of _.tasks.items) {
            t.deinit(_.alloc);
        }
        _.tasks.deinit();
    }

    pub fn taskCount(): usize {
        return _.tasks.items.len;
    }

    fn findTaskIndex(task_id: []const u8): usize? {
        let idx: usize = 0;
        for (t of _.tasks.items) {
            if (std.mem.eql(u8, t.id, task_id)) {
                return idx;
            }
            idx += 1;
        }
        return null;
    }

    pub fn getTask(task_id: []const u8): (*const A2aTask)? {
        const idx = _.findTaskIndex(task_id) orelse return null;
        const items = _.tasks.items;
        return &items[idx];
    }

    pub fn sendTask(
        *_,
        task_id: []const u8,
        context_id: []const u8,
        msg: proto.A2aMessage,
    ): !proto.TaskState {
        if (task_id.len == 0) {
            return proto.A2aError.InvalidParams;
        }
        if (idx := _.findTaskIndex(task_id)) {
            let task = &_.tasks.items[idx];
            if (!task.state.canTransitionTo(.Working)) {
                return proto.A2aError.InvalidStateTransition;
            }
            if (task.history.items.len >= _.config.max_history_per_task) {
                return proto.A2aError.CapacityExceeded;
            }
            let om = try OwnedMessage.fromMessage(_.alloc, msg);
            errdefer om.deinit(_.alloc);
            task.history.push(om) catch return error.OutOfMemory;
            task.state = .Working;
            return task.state;
        }

        if (_.tasks.items.len >= _.config.max_tasks) {
            return proto.A2aError.CapacityExceeded;
        }
        const id_copy = unsafe { _.alloc.dupe(u8, task_id) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(id_copy); } }
        const ctx_copy = unsafe { _.alloc.dupe(u8, context_id) } catch return error.OutOfMemory;
        errdefer { unsafe { _.alloc.free(ctx_copy); } }

        let task = A2aTask{
            .id = id_copy,
            .context_id = ctx_copy,
            .state = .Working,
            .history = ManagedVec<OwnedMessage>.init(_.alloc),
            .artifacts = ManagedVec<OwnedArtifact>.init(_.alloc),
        };
        errdefer task.deinit(_.alloc);

        if (_.config.max_history_per_task == 0) {
            return proto.A2aError.CapacityExceeded;
        }
        const om = try OwnedMessage.fromMessage(_.alloc, msg);
        task.history.push(om) catch return error.OutOfMemory;
        _.tasks.push(task) catch return error.OutOfMemory;
        return .Working;
    }

    pub fn transitionTask(
        *_,
        task_id: []const u8,
        next_state: proto.TaskState,
        agent_msg: proto.A2aMessage?,
    ): !void {
        const idx = _.findTaskIndex(task_id) orelse return proto.A2aError.TaskNotFound;
        let task = &_.tasks.items[idx];
        if (!task.state.canTransitionTo(next_state)) {
            return proto.A2aError.InvalidStateTransition;
        }
        if (msg := agent_msg) {
            if (task.history.items.len >= _.config.max_history_per_task) {
                return proto.A2aError.CapacityExceeded;
            }
            const om = try OwnedMessage.fromMessage(_.alloc, msg);
            task.history.push(om) catch return error.OutOfMemory;
        }
        task.state = next_state;
    }

    pub fn addArtifact(*_, task_id: []const u8, art: proto.Artifact): !void {
        const idx = _.findTaskIndex(task_id) orelse return proto.A2aError.TaskNotFound;
        let task = &_.tasks.items[idx];
        if (task.artifacts.items.len >= _.config.max_artifacts_per_task) {
            return proto.A2aError.CapacityExceeded;
        }
        const oa = try OwnedArtifact.fromArtifact(_.alloc, art);
        task.artifacts.push(oa) catch return error.OutOfMemory;
    }

    pub fn cancelTask(*_, task_id: []const u8): !proto.TaskState {
        const idx = _.findTaskIndex(task_id) orelse return proto.A2aError.TaskNotFound;
        let task = &_.tasks.items[idx];
        if (task.state.isTerminal()) {
            return proto.A2aError.TaskNotCancelable;
        }
        task.state = .Canceled;
        return .Canceled;
    }

    fn encodeRpcError(id_raw: []const u8, code: i32, msg: []const u8): ![]u8 {
        let out = OwnedBytes.init(_.alloc);
        let code_buf: [24]u8 = undefined;
        const code_str = std.fmt.bufPrint(&code_buf, "{d}", .{code}) catch "-32603";
        out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":") catch return error.OutOfMemory;
        out.appendSlice(id_raw) catch return error.OutOfMemory;
        out.appendSlice(",\"error\":{\"code\":") catch return error.OutOfMemory;
        out.appendSlice(code_str) catch return error.OutOfMemory;
        out.appendSlice(",\"message\":") catch return error.OutOfMemory;
        try proto.appendJsonString(&out, _.alloc, msg);
        out.appendSlice("}}") catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    fn encodeTaskResult(id_raw: []const u8, task: *const A2aTask, history_limit: usize?): ![]u8 {
        let out = OwnedBytes.init(_.alloc);

        out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":") catch return error.OutOfMemory;
        out.appendSlice(id_raw) catch return error.OutOfMemory;
        out.appendSlice(",\"result\":{\"id\":") catch return error.OutOfMemory;
        try proto.appendJsonString(&out, _.alloc, task.id);
        if (task.context_id.len > 0) {
            out.appendSlice(",\"contextId\":") catch return error.OutOfMemory;
            try proto.appendJsonString(&out, _.alloc, task.context_id);
        }
        out.appendSlice(",\"status\":{\"state\":") catch return error.OutOfMemory;
        try proto.appendJsonString(&out, _.alloc, task.state.toString());
        out.appendSlice("},\"history\":[") catch return error.OutOfMemory;

        const total = task.history.items.len;
        let start_idx: usize = 0;
        if (lim := history_limit) {
            if (total > lim) {
                start_idx = total - lim;
            }
        }
        let i: usize = start_idx;
        while (i < total) {
            if (i > start_idx) {
                out.appendByte(',') catch return error.OutOfMemory;
            }
            const m = &task.history.items[i];
            out.appendSlice("{\"role\":") catch return error.OutOfMemory;
            try proto.appendJsonString(&out, _.alloc, m.role.toString());
            out.appendSlice(",\"parts\":[") catch return error.OutOfMemory;
            let pidx: usize = 0;
            for (op of m.parts.items) {
                if (pidx > 0) {
                    out.appendByte(',') catch return error.OutOfMemory;
                }
                try proto.encodePartJson(&out, _.alloc, op.toPart());
                pidx += 1;
            }
            out.appendSlice("]}") catch return error.OutOfMemory;
            i += 1;
        }
        out.appendSlice("]}}") catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    pub fn handleJsonRpc(*_, raw_req: []const u8): ![]u8 {
        const trimmed = std.mem.trim(u8, raw_req, " \t\n\r");
        if (trimmed.len < 2 or trimmed[0] != '{') {
            return try _.encodeRpcError("null", proto.JSONRPC_PARSE_ERROR, "Parse error");
        }
        const id_raw = proto.extractJsonRawField(trimmed, "id") orelse "null";
        const method = (try proto.extractJsonStringField(_.alloc, trimmed, "method")) orelse {
            return try _.encodeRpcError(id_raw, proto.JSONRPC_INVALID_REQUEST, "Missing method");
        };
        defer { unsafe { _.alloc.free(method); } }

        const params_raw = proto.extractJsonRawField(trimmed, "params") orelse trimmed;

        if (std.mem.eql(u8, method, "agent/card") or std.mem.eql(u8, method, "agent/authenticatedExtendedCard")) {
            const card_json = try proto.encodeAgentCardJson(_.alloc, _.card);
            defer { unsafe { _.alloc.free(card_json); } }
            let out = OwnedBytes.init(_.alloc);
            out.appendSlice("{\"jsonrpc\":\"2.0\",\"id\":") catch return error.OutOfMemory;
            out.appendSlice(id_raw) catch return error.OutOfMemory;
            out.appendSlice(",\"result\":") catch return error.OutOfMemory;
            out.appendSlice(card_json) catch return error.OutOfMemory;
            out.appendByte('}') catch return error.OutOfMemory;
            return out.toOwnedSlice() catch return error.OutOfMemory;
        }

        if (std.mem.eql(u8, method, "tasks/send")) {
            const task_id = (try proto.extractJsonStringField(_.alloc, params_raw, "id")) orelse {
                return try _.encodeRpcError(id_raw, proto.JSONRPC_INVALID_PARAMS, "Missing task id");
            };
            defer { unsafe { _.alloc.free(task_id); } }

            const ctx_id = (try proto.extractJsonStringField(_.alloc, params_raw, "contextId")) orelse (unsafe { _.alloc.dupe(u8, "") } catch return error.OutOfMemory);
            defer { unsafe { _.alloc.free(ctx_id); } }

            const msg_raw = proto.extractJsonRawField(params_raw, "message") orelse params_raw;
            const text_opt = try proto.extractJsonStringField(_.alloc, msg_raw, "text");
            defer { if (t := text_opt) { unsafe { _.alloc.free(t); } } }
            const text = text_opt orelse "";

            let parts: [1]proto.Part = .{proto.Part.textPart(text)};
            const msg = proto.A2aMessage{
                .role = .User,
                .parts = &parts,
            };

            * = _.sendTask(task_id, ctx_id, msg) catch |e| {
                if (e == error.InvalidStateTransition) {
                    return try _.encodeRpcError(id_raw, proto.A2A_ERR_INVALID_STATE_TRANSITION, "Task is in terminal state");
                }
                if (e == error.CapacityExceeded) {
                    return try _.encodeRpcError(id_raw, proto.JSONRPC_INTERNAL_ERROR, "Capacity exceeded");
                }
                return try _.encodeRpcError(id_raw, proto.JSONRPC_INVALID_PARAMS, "Invalid params");
            };
            const task = _.getTask(task_id) orelse return try _.encodeRpcError(id_raw, proto.JSONRPC_INTERNAL_ERROR, "Task lookup failed");
            return try _.encodeTaskResult(id_raw, task, null);
        }

        if (std.mem.eql(u8, method, "tasks/get")) {
            const task_id = (try proto.extractJsonStringField(_.alloc, params_raw, "id")) orelse {
                return try _.encodeRpcError(id_raw, proto.JSONRPC_INVALID_PARAMS, "Missing task id");
            };
            defer { unsafe { _.alloc.free(task_id); } }

            let history_limit: usize? = null;
            if (hl_raw := proto.extractJsonRawField(params_raw, "historyLength")) {
                history_limit = std.fmt.parseInt(usize, hl_raw, 10) catch null;
            }

            const task = _.getTask(task_id) orelse {
                return try _.encodeRpcError(id_raw, proto.A2A_ERR_TASK_NOT_FOUND, "Task not found");
            };
            return try _.encodeTaskResult(id_raw, task, history_limit);
        }

        if (std.mem.eql(u8, method, "tasks/cancel")) {
            const task_id = (try proto.extractJsonStringField(_.alloc, params_raw, "id")) orelse {
                return try _.encodeRpcError(id_raw, proto.JSONRPC_INVALID_PARAMS, "Missing task id");
            };
            defer { unsafe { _.alloc.free(task_id); } }

            * = _.cancelTask(task_id) catch |e| {
                if (e == error.TaskNotFound) {
                    return try _.encodeRpcError(id_raw, proto.A2A_ERR_TASK_NOT_FOUND, "Task not found");
                }
                if (e == error.TaskNotCancelable) {
                    return try _.encodeRpcError(id_raw, proto.A2A_ERR_TASK_NOT_CANCELABLE, "Task is not cancelable");
                }
                return try _.encodeRpcError(id_raw, proto.JSONRPC_INTERNAL_ERROR, "Cancel failed");
            };
            const task = _.getTask(task_id) orelse return try _.encodeRpcError(id_raw, proto.JSONRPC_INTERNAL_ERROR, "Task lookup failed");
            return try _.encodeTaskResult(id_raw, task, null);
        }

        return try _.encodeRpcError(id_raw, proto.JSONRPC_METHOD_NOT_FOUND, "Method not found");
    }
}
