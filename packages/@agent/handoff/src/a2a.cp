// @agent/handoff/a2a — Google A2A (Agent-to-Agent) Interop Protocol & JSON-RPC 2.0 Router
// Pure-CP, Zero-FFI, Zero-`unsafe`, Strict-RAII (`~init()` / `deinit()`).
// Provides A2A Task lifecycle state machine with strict transition validation,
// `/.well-known/agent.json` AgentCard serialization, typed multi-part artifacts,
// and a complete JSON-RPC 2.0 task router (`tasks/send`, `tasks/get`, `tasks/cancel`, `agent/card`).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

pub const A2A_PROTOCOL_VERSION: []const u8 = "0.3.0";

pub const A2A_JSONRPC_INVALID_PARAMS: i32 = -32602;
pub const A2A_JSONRPC_METHOD_NOT_FOUND: i32 = -32601;
pub const A2A_JSONRPC_TASK_NOT_FOUND: i32 = -32001;
pub const A2A_JSONRPC_TASK_NOT_CANCELABLE: i32 = -32002;
pub const A2A_JSONRPC_INVALID_TRANSITION: i32 = -32003;

pub err A2aError {
    OutOfMemory,
    EmptyTaskId,
    DuplicateTaskId,
    TaskNotFound,
    InvalidStateTransition,
    TaskAlreadyTerminal,
    EmptyArtifactId,
    InvalidAgentCard,
    InvalidMethod,
    InvalidPayload,
}

// ============================================================================
// 1. A2A Task State Machine & Part Kinds
// ============================================================================

pub enum A2aTaskState: u8 {
    Submitted = 0,
    Working = 1,
    InputRequired = 2,
    Completed = 3,
    Failed = 4,
    Canceled = 5,

    pub fn isTerminal(): bool {
        return _ == .Completed || _ == .Failed || _ == .Canceled;
    }

    pub fn asWireName(): []const u8 {
        return switch (_) {
            .Submitted => "submitted",
            .Working => "working",
            .InputRequired => "input-required",
            .Completed => "completed",
            .Failed => "failed",
            .Canceled => "canceled",
        };
    }

    pub static fn fromWireName(wire: []const u8): A2aTaskState? {
        if (std.mem.eql(u8, wire, "submitted")) return .Submitted;
        if (std.mem.eql(u8, wire, "working")) return .Working;
        if (std.mem.eql(u8, wire, "input-required")) return .InputRequired;
        if (std.mem.eql(u8, wire, "completed")) return .Completed;
        if (std.mem.eql(u8, wire, "failed")) return .Failed;
        if (std.mem.eql(u8, wire, "canceled")) return .Canceled;
        return null;
    }

    /// Strict A2A lifecycle state transition matrix:
    /// - `Submitted`     -> `Working`, `InputRequired`, `Failed`, `Canceled`
    /// - `Working`       -> `InputRequired`, `Completed`, `Failed`, `Canceled`
    /// - `InputRequired` -> `Working`, `Completed`, `Failed`, `Canceled`
    /// - Terminal states (`Completed`, `Failed`, `Canceled`) -> none
    pub fn canTransitionTo(next: A2aTaskState): bool {
        return switch (_) {
            .Submitted => next == .Working || next == .InputRequired || next == .Failed || next == .Canceled,
            .Working => next == .InputRequired || next == .Completed || next == .Failed || next == .Canceled,
            .InputRequired => next == .Working || next == .Completed || next == .Failed || next == .Canceled,
            .Completed => false,
            .Failed => false,
            .Canceled => false,
        };
    }
}

pub enum A2aPartKind: u8 {
    Text = 0,
    Data = 1,
    FileUri = 2,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            .Text => "text",
            .Data => "data",
            .FileUri => "file",
        };
    }

    pub static fn fromWireName(wire: []const u8): A2aPartKind? {
        if (std.mem.eql(u8, wire, "text")) return .Text;
        if (std.mem.eql(u8, wire, "data")) return .Data;
        if (std.mem.eql(u8, wire, "file")) return .FileUri;
        return null;
    }
}

// ============================================================================
// 2. Internal JSON Serialization Helpers
// ============================================================================

fn appendRaw(out: *OwnedBytes, src: []const u8): void! {
    if (src.len > 0) {
        out.appendSlice(src) catch return A2aError.OutOfMemory;
    }
}

fn appendByte(out: *OwnedBytes, b: u8): void! {
    out.appendByte(b) catch return A2aError.OutOfMemory;
}

fn appendI64(out: *OwnedBytes, val: i64): void! {
    let buf: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return A2aError.OutOfMemory;
    appendRaw(out, text)?;
}

fn appendU32(out: *OwnedBytes, val: u32): void! {
    let buf: [16]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return A2aError.OutOfMemory;
    appendRaw(out, text)?;
}

fn hexLower(v: u8): u8 {
    if (v < 10) return '0' + v;
    return 'a' + (v - 10);
}

fn appendJsonQuoted(out: *OwnedBytes, s: []const u8): void! {
    appendByte(out, '"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => appendRaw(out, "\\\"")?,
            '\\' => appendRaw(out, "\\\\")?,
            0x08 => appendRaw(out, "\\b")?,
            0x0C => appendRaw(out, "\\f")?,
            '\n' => appendRaw(out, "\\n")?,
            '\r' => appendRaw(out, "\\r")?,
            '\t' => appendRaw(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = ['\\', 'u', '0', '0', hexLower(c >> 4), hexLower(c & 0x0f)];
                    appendRaw(out, esc[0..])?;
                } else {
                    appendByte(out, c)?;
                }
            },
        }
    }
    appendByte(out, '"')?;
}

fn appendBool(out: *OwnedBytes, v: bool): void! {
    appendRaw(out, if (v) "true" else "false")?;
}

fn replaceOwned(dst: *OwnedStr, src: []const u8): void! {
    dst.clearRetainingCapacity();
    if (src.len > 0) {
        dst.appendSlice(src) catch return A2aError.OutOfMemory;
    }
}

// ============================================================================
// 3. A2A AgentCard, Capabilities & Skills (`/.well-known/agent.json`)
// ============================================================================

pub struct A2aCapabilities {
    pub streaming: bool = false,
    pub push_notifications: bool = false,
    pub state_transition_history: bool = true,
}

pub struct A2aSkill {
    pub alloc: std.mem.Allocator,
    pub id: OwnedStr,
    pub name: OwnedStr,
    pub description: OwnedStr,
    pub tags: ManagedVec<OwnedStr>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        id: []const u8,
        name: []const u8,
        description: []const u8,
    ): A2aSkill! {
        let oid = OwnedStr.fromSlice(alloc, id) catch return A2aError.OutOfMemory;
        errdefer oid.deinit();
        let oname = OwnedStr.fromSlice(alloc, name) catch return A2aError.OutOfMemory;
        errdefer oname.deinit();
        let odesc = OwnedStr.fromSlice(alloc, description) catch return A2aError.OutOfMemory;
        return A2aSkill {
            alloc: alloc,
            id: move oid,
            name: move oname,
            description: move odesc,
            tags: ManagedVec<OwnedStr>.init(alloc),
            active: true,
        };
    }

    pub fn addTag(*_, tag: []const u8): void! {
        let owned = OwnedStr.fromSlice(_.alloc, tag) catch return A2aError.OutOfMemory;
        errdefer owned.deinit();
        _.tags.push(move owned) catch return A2aError.OutOfMemory;
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.tags.items.len) : (i += 1) {
                _.tags.items[i].deinit();
            }
            _.tags.deinit();
            _.id.deinit();
            _.name.deinit();
            _.description.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct A2aAgentCard {
    pub alloc: std.mem.Allocator,
    pub name: OwnedStr,
    pub description: OwnedStr,
    pub url: OwnedStr,
    pub version: OwnedStr,
    pub protocol_version: OwnedStr,
    pub capabilities: A2aCapabilities,
    pub skills: ManagedVec<A2aSkill>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        description: []const u8,
        url: []const u8,
        version: []const u8,
    ): A2aAgentCard! {
        if (name.len == 0 || url.len == 0) {
            return A2aError.InvalidAgentCard;
        }
        let oname = OwnedStr.fromSlice(alloc, name) catch return A2aError.OutOfMemory;
        errdefer oname.deinit();
        let odesc = OwnedStr.fromSlice(alloc, description) catch return A2aError.OutOfMemory;
        errdefer odesc.deinit();
        let ourl = OwnedStr.fromSlice(alloc, url) catch return A2aError.OutOfMemory;
        errdefer ourl.deinit();
        let over = OwnedStr.fromSlice(alloc, version) catch return A2aError.OutOfMemory;
        errdefer over.deinit();
        let opv = OwnedStr.fromSlice(alloc, A2A_PROTOCOL_VERSION) catch return A2aError.OutOfMemory;

        return A2aAgentCard {
            alloc: alloc,
            name: move oname,
            description: move odesc,
            url: move ourl,
            version: move over,
            protocol_version: move opv,
            capabilities: A2aCapabilities {},
            skills: ManagedVec<A2aSkill>.init(alloc),
            active: true,
        };
    }

    pub fn setCapabilities(*_, caps: A2aCapabilities) {
        _.capabilities = caps;
    }

    pub fn setProtocolVersion(*_, pv: []const u8): void! {
        if (pv.len == 0) return A2aError.InvalidAgentCard;
        replaceOwned(*_.protocol_version, pv)?;
    }

    pub fn addSkill(
        *_,
        id: []const u8,
        name: []const u8,
        description: []const u8,
        tags: []const []const u8,
    ): void! {
        if (id.len == 0 || name.len == 0) return A2aError.InvalidAgentCard;
        let oid = OwnedStr.fromSlice(_.alloc, id) catch return A2aError.OutOfMemory;
        errdefer oid.deinit();
        let oname = OwnedStr.fromSlice(_.alloc, name) catch return A2aError.OutOfMemory;
        errdefer oname.deinit();
        let odesc = OwnedStr.fromSlice(_.alloc, description) catch return A2aError.OutOfMemory;
        errdefer odesc.deinit();

        let tag_vec = ManagedVec<OwnedStr>.init(_.alloc);
        errdefer {
            let ti: usize = 0;
            while (ti < tag_vec.items.len) : (ti += 1) {
                tag_vec.items[ti].deinit();
            }
            tag_vec.deinit();
        }

        let i: usize = 0;
        while (i < tags.len) : (i += 1) {
            let t = OwnedStr.fromSlice(_.alloc, tags[i]) catch return A2aError.OutOfMemory;
            errdefer t.deinit();
            tag_vec.push(move t) catch return A2aError.OutOfMemory;
        }

        _.skills.push(A2aSkill {
            alloc: _.alloc,
            id: move oid,
            name: move oname,
            description: move odesc,
            tags: move tag_vec,
            active: true,
        }) catch return A2aError.OutOfMemory;
    }

    pub fn skillCount(): usize {
        return _.skills.items.len;
    }

    /// Serializes this card to standard Google A2A `/.well-known/agent.json` JSON.
    pub fn toAgentCardJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"name\":")?;
        appendJsonQuoted(*out, _.name.asSlice())?;
        appendRaw(*out, ",\"description\":")?;
        appendJsonQuoted(*out, _.description.asSlice())?;
        appendRaw(*out, ",\"url\":")?;
        appendJsonQuoted(*out, _.url.asSlice())?;
        appendRaw(*out, ",\"version\":")?;
        appendJsonQuoted(*out, _.version.asSlice())?;
        appendRaw(*out, ",\"protocolVersion\":")?;
        appendJsonQuoted(*out, _.protocol_version.asSlice())?;

        appendRaw(*out, ",\"capabilities\":{\"streaming\":")?;
        appendBool(*out, _.capabilities.streaming)?;
        appendRaw(*out, ",\"pushNotifications\":")?;
        appendBool(*out, _.capabilities.push_notifications)?;
        appendRaw(*out, ",\"stateTransitionHistory\":")?;
        appendBool(*out, _.capabilities.state_transition_history)?;
        appendRaw(*out, "},\"defaultInputModes\":[\"text/plain\"],\"defaultOutputModes\":[\"text/plain\"],\"skills\":[")?;

        let i: usize = 0;
        while (i < _.skills.items.len) : (i += 1) {
            if (i > 0) appendByte(*out, ',')?;
            const sk = _.skills.items[i];
            appendRaw(*out, "{\"id\":")?;
            appendJsonQuoted(*out, sk.id.asSlice())?;
            appendRaw(*out, ",\"name\":")?;
            appendJsonQuoted(*out, sk.name.asSlice())?;
            appendRaw(*out, ",\"description\":")?;
            appendJsonQuoted(*out, sk.description.asSlice())?;
            appendRaw(*out, ",\"tags\":[")?;
            let j: usize = 0;
            while (j < sk.tags.items.len) : (j += 1) {
                if (j > 0) appendByte(*out, ',')?;
                appendJsonQuoted(*out, sk.tags.items[j].asSlice())?;
            }
            appendRaw(*out, "]}")?;
        }
        appendRaw(*out, "]}")?;
        return out;
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.skills.items.len) : (i += 1) {
                _.skills.items[i].deinit();
            }
            _.skills.deinit();
            _.name.deinit();
            _.description.deinit();
            _.url.deinit();
            _.version.deinit();
            _.protocol_version.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

// ============================================================================
// 4. A2A Artifacts, Tasks & Read-Only Views
// ============================================================================

pub struct A2aArtifact {
    pub artifact_id: OwnedStr,
    pub name: OwnedStr,
    pub mime_type: OwnedStr,
    pub part_kind: A2aPartKind = .Text,
    pub payload: OwnedStr,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        artifact_id: []const u8,
        name: []const u8,
        mime_type: []const u8,
        part_kind: A2aPartKind,
        payload: []const u8,
    ): A2aArtifact! {
        if (artifact_id.len == 0) return A2aError.EmptyArtifactId;
        let aid = OwnedStr.fromSlice(alloc, artifact_id) catch return A2aError.OutOfMemory;
        errdefer aid.deinit();
        let oname = OwnedStr.fromSlice(alloc, name) catch return A2aError.OutOfMemory;
        errdefer oname.deinit();
        let omime = OwnedStr.fromSlice(alloc, mime_type) catch return A2aError.OutOfMemory;
        errdefer omime.deinit();
        let opay = OwnedStr.fromSlice(alloc, payload) catch return A2aError.OutOfMemory;
        return A2aArtifact {
            artifact_id: move aid,
            name: move oname,
            mime_type: move omime,
            part_kind: part_kind,
            payload: move opay,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.artifact_id.deinit();
            _.name.deinit();
            _.mime_type.deinit();
            _.payload.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct A2aArtifactView {
    pub artifact_id: []const u8 = "",
    pub name: []const u8 = "",
    pub mime_type: []const u8 = "",
    pub part_kind: A2aPartKind = .Text,
    pub payload: []const u8 = "",
}

pub struct A2aTaskView {
    pub task_id: []const u8 = "",
    pub context_id: []const u8 = "",
    pub state: A2aTaskState = .Submitted,
    pub artifact_count: usize = 0,
    pub history_count: u32 = 0,
    pub created_at_ms: i64 = 0,
    pub updated_at_ms: i64 = 0,
    pub last_message: []const u8 = "",
}

pub struct A2aTask {
    pub alloc: std.mem.Allocator,
    pub task_id: OwnedStr,
    pub context_id: OwnedStr,
    pub state: A2aTaskState = .Submitted,
    pub artifacts: ManagedVec<A2aArtifact>,
    pub history_count: u32 = 1,
    pub created_at_ms: i64 = 0,
    pub updated_at_ms: i64 = 0,
    pub last_message: OwnedStr,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        task_id: []const u8,
        context_id: []const u8,
        now_ms: i64,
    ): A2aTask! {
        if (task_id.len == 0) return A2aError.EmptyTaskId;
        let tid = OwnedStr.fromSlice(alloc, task_id) catch return A2aError.OutOfMemory;
        errdefer tid.deinit();
        let cid = OwnedStr.fromSlice(alloc, context_id) catch return A2aError.OutOfMemory;
        errdefer cid.deinit();
        let lmsg = OwnedStr.init(alloc);
        return A2aTask {
            alloc: alloc,
            task_id: move tid,
            context_id: move cid,
            state: .Submitted,
            artifacts: ManagedVec<A2aArtifact>.init(alloc),
            history_count: 1,
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
            last_message: move lmsg,
            active: true,
        };
    }

    pub fn transition(*_, next_state: A2aTaskState, now_ms: i64): void! {
        if (_.state.isTerminal()) {
            return A2aError.TaskAlreadyTerminal;
        }
        if (!_.state.canTransitionTo(next_state)) {
            return A2aError.InvalidStateTransition;
        }
        _.state = next_state;
        _.updated_at_ms = now_ms;
        _.history_count += 1;
    }

    pub fn attachArtifact(
        *_,
        artifact_id: []const u8,
        name: []const u8,
        mime_type: []const u8,
        part_kind: A2aPartKind,
        payload: []const u8,
        now_ms: i64,
    ): void! {
        if (artifact_id.len == 0) return A2aError.EmptyArtifactId;
        let aid = OwnedStr.fromSlice(_.alloc, artifact_id) catch return A2aError.OutOfMemory;
        errdefer aid.deinit();
        let oname = OwnedStr.fromSlice(_.alloc, name) catch return A2aError.OutOfMemory;
        errdefer oname.deinit();
        let omime = OwnedStr.fromSlice(_.alloc, mime_type) catch return A2aError.OutOfMemory;
        errdefer omime.deinit();
        let opay = OwnedStr.fromSlice(_.alloc, payload) catch return A2aError.OutOfMemory;
        errdefer opay.deinit();

        _.artifacts.push(A2aArtifact {
            artifact_id: move aid,
            name: move oname,
            mime_type: move omime,
            part_kind: part_kind,
            payload: move opay,
            active: true,
        }) catch return A2aError.OutOfMemory;
        _.updated_at_ms = now_ms;
    }

    pub fn toView(): A2aTaskView {
        return A2aTaskView {
            task_id: _.task_id.asSlice(),
            context_id: _.context_id.asSlice(),
            state: _.state,
            artifact_count: _.artifacts.items.len,
            history_count: _.history_count,
            created_at_ms: _.created_at_ms,
            updated_at_ms: _.updated_at_ms,
            last_message: _.last_message.asSlice(),
        };
    }

    pub fn toJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"id\":")?;
        appendJsonQuoted(*out, _.task_id.asSlice())?;
        appendRaw(*out, ",\"contextId\":")?;
        appendJsonQuoted(*out, _.context_id.asSlice())?;
        appendRaw(*out, ",\"status\":{\"state\":")?;
        appendJsonQuoted(*out, _.state.asWireName())?;
        appendRaw(*out, ",\"timestampMs\":")?;
        appendI64(*out, _.updated_at_ms)?;
        appendRaw(*out, "},\"historyCount\":")?;
        appendU32(*out, _.history_count)?;
        appendRaw(*out, ",\"createdAtMs\":")?;
        appendI64(*out, _.created_at_ms)?;
        appendRaw(*out, ",\"updatedAtMs\":")?;
        appendI64(*out, _.updated_at_ms)?;
        if (_.last_message.length() > 0) {
            appendRaw(*out, ",\"lastMessage\":")?;
            appendJsonQuoted(*out, _.last_message.asSlice())?;
        }
        appendRaw(*out, ",\"artifacts\":[")?;
        let i: usize = 0;
        while (i < _.artifacts.items.len) : (i += 1) {
            if (i > 0) appendByte(*out, ',')?;
            const art = _.artifacts.items[i];
            appendRaw(*out, "{\"artifactId\":")?;
            appendJsonQuoted(*out, art.artifact_id.asSlice())?;
            appendRaw(*out, ",\"name\":")?;
            appendJsonQuoted(*out, art.name.asSlice())?;
            appendRaw(*out, ",\"mimeType\":")?;
            appendJsonQuoted(*out, art.mime_type.asSlice())?;
            appendRaw(*out, ",\"parts\":[{\"kind\":")?;
            appendJsonQuoted(*out, art.part_kind.asWireName())?;
            switch (art.part_kind) {
                .Text => {
                    appendRaw(*out, ",\"text\":")?;
                    appendJsonQuoted(*out, art.payload.asSlice())?;
                },
                .Data => {
                    appendRaw(*out, ",\"data\":")?;
                    appendJsonQuoted(*out, art.payload.asSlice())?;
                },
                .FileUri => {
                    appendRaw(*out, ",\"uri\":")?;
                    appendJsonQuoted(*out, art.payload.asSlice())?;
                },
            }
            appendRaw(*out, "}]}")?;
        }
        appendRaw(*out, "]}")?;
        return out;
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.artifacts.items.len) : (i += 1) {
                _.artifacts.items[i].deinit();
            }
            _.artifacts.deinit();
            _.task_id.deinit();
            _.context_id.deinit();
            _.last_message.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

// ============================================================================
// 5. A2aTaskRouter (JSON-RPC 2.0 Dispatcher & Task Store)
// ============================================================================

fn buildJsonRpcSuccess(alloc: std.mem.Allocator, req_id: []const u8, result_json: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    appendRaw(*out, "{\"jsonrpc\":\"2.0\",\"id\":")?;
    appendJsonQuoted(*out, req_id)?;
    appendRaw(*out, ",\"result\":")?;
    appendRaw(*out, result_json)?;
    appendByte(*out, '}')?;
    return out;
}

fn buildJsonRpcError(alloc: std.mem.Allocator, req_id: []const u8, code: i32, msg: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    appendRaw(*out, "{\"jsonrpc\":\"2.0\",\"id\":")?;
    appendJsonQuoted(*out, req_id)?;
    appendRaw(*out, ",\"error\":{\"code\":")?;
    appendI64(*out, code as i64)?;
    appendRaw(*out, ",\"message\":")?;
    appendJsonQuoted(*out, msg)?;
    appendRaw(*out, "}}")?;
    return out;
}

/// Multi-task Google A2A JSON-RPC 2.0 router & lifecycle manager.
/// Supports `submitTask`, `transitionTask`, `attachArtifact`, `getTask`, `cancelTask`,
/// and `dispatchJsonRpc` (`tasks/send`, `tasks/get`, `tasks/cancel`, `agent/card`).
pub struct A2aTaskRouter {
    alloc: std.mem.Allocator,
    pub card: A2aAgentCard,
    tasks: ManagedVec<A2aTask>,
    task_index: ManagedStringMap<usize>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        description: []const u8,
        url: []const u8,
        version: []const u8,
    ): A2aTaskRouter! {
        let card = A2aAgentCard.init(alloc, name, description, url, version)?;
        return A2aTaskRouter {
            alloc: alloc,
            card: move card,
            tasks: ManagedVec<A2aTask>.init(alloc),
            task_index: ManagedStringMap<usize>.init(alloc),
            active: true,
        };
    }

    pub fn taskCount(): usize {
        return _.tasks.items.len;
    }

    pub fn submitTask(
        *_,
        task_id: []const u8,
        context_id: []const u8,
        initial_payload: []const u8,
        now_ms: i64,
    ): void! {
        if (task_id.len == 0) return A2aError.EmptyTaskId;
        if (_.task_index.contains(task_id)) return A2aError.DuplicateTaskId;

        let tid = OwnedStr.fromSlice(_.alloc, task_id) catch return A2aError.OutOfMemory;
        errdefer tid.deinit();
        let cid = OwnedStr.fromSlice(_.alloc, context_id) catch return A2aError.OutOfMemory;
        errdefer cid.deinit();
        let msg = OwnedStr.fromSlice(_.alloc, initial_payload) catch return A2aError.OutOfMemory;
        errdefer msg.deinit();

        const new_idx = _.tasks.items.len;
        _.tasks.push(A2aTask {
            alloc: _.alloc,
            task_id: move tid,
            context_id: move cid,
            state: .Submitted,
            artifacts: ManagedVec<A2aArtifact>.init(_.alloc),
            history_count: 1,
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
            last_message: move msg,
            active: true,
        }) catch return A2aError.OutOfMemory;

        _.task_index.put(task_id, new_idx) catch {
            _.tasks.items[new_idx].deinit();
            * = _.tasks.pop();
            return A2aError.OutOfMemory;
        };
    }

    pub fn transitionTask(*_, task_id: []const u8, next_state: A2aTaskState, now_ms: i64): void! {
        if (idx := _.task_index.get(task_id)) {
            _.tasks.items[idx].transition(next_state, now_ms)?;
            return;
        }
        return A2aError.TaskNotFound;
    }

    pub fn attachArtifact(
        *_,
        task_id: []const u8,
        artifact_id: []const u8,
        name: []const u8,
        mime_type: []const u8,
        part_kind: A2aPartKind,
        payload: []const u8,
        now_ms: i64,
    ): void! {
        if (idx := _.task_index.get(task_id)) {
            _.tasks.items[idx].attachArtifact(artifact_id, name, mime_type, part_kind, payload, now_ms)?;
            return;
        }
        return A2aError.TaskNotFound;
    }

    pub fn getTask(task_id: []const u8): A2aTaskView? {
        if (idx := _.task_index.get(task_id)) {
            return _.tasks.items[idx].toView();
        }
        return null;
    }

    pub fn getTaskArtifact(task_id: []const u8, artifact_idx: usize): A2aArtifactView? {
        if (idx := _.task_index.get(task_id)) {
            const t = _.tasks.items[idx];
            if (artifact_idx >= t.artifacts.items.len) return null;
            const art = t.artifacts.items[artifact_idx];
            return A2aArtifactView {
                artifact_id: art.artifact_id.asSlice(),
                name: art.name.asSlice(),
                mime_type: art.mime_type.asSlice(),
                part_kind: art.part_kind,
                payload: art.payload.asSlice(),
            };
        }
        return null;
    }

    pub fn cancelTask(*_, task_id: []const u8, now_ms: i64): void! {
        if (idx := _.task_index.get(task_id)) {
            _.tasks.items[idx].transition(.Canceled, now_ms)?;
            return;
        }
        return A2aError.TaskNotFound;
    }

    /// Dispatches a JSON-RPC 2.0 A2A request (`tasks/send`, `tasks/get`, `tasks/cancel`, `agent/card`)
    /// and returns the complete JSON-RPC 2.0 response payload.
    pub fn dispatchJsonRpc(
        *_,
        alloc: std.mem.Allocator,
        method: []const u8,
        req_id: []const u8,
        task_id: []const u8,
        payload: []const u8,
        now_ms: i64,
    ): OwnedBytes! {
        if (std.mem.eql(u8, method, "agent/card")) {
            let card_json = _.card.toAgentCardJson(alloc)?;
            defer card_json.deinit();
            return buildJsonRpcSuccess(alloc, req_id, card_json.asSlice());
        }

        if (std.mem.eql(u8, method, "tasks/send")) {
            if (task_id.len == 0) {
                return buildJsonRpcError(alloc, req_id, A2A_JSONRPC_INVALID_PARAMS, "task_id must not be empty");
            }
            if (idx := _.task_index.get(task_id)) {
                if (_.tasks.items[idx].state.isTerminal()) {
                    return buildJsonRpcError(alloc, req_id, A2A_JSONRPC_INVALID_TRANSITION, "task is already in a terminal state");
                }
                replaceOwned(*_.tasks.items[idx].last_message, payload)?;
                if (_.tasks.items[idx].state != .Working) {
                    _.tasks.items[idx].transition(.Working, now_ms)?;
                } else {
                    _.tasks.items[idx].updated_at_ms = now_ms;
                    _.tasks.items[idx].history_count += 1;
                }
                let t_json = _.tasks.items[idx].toJson(alloc)?;
                defer t_json.deinit();
                return buildJsonRpcSuccess(alloc, req_id, t_json.asSlice());
            }

            _.submitTask(task_id, "default", payload, now_ms)?;
            _.transitionTask(task_id, .Working, now_ms)?;
            const idx = _.task_index.get(task_id) orelse return A2aError.TaskNotFound;
            let t_json = _.tasks.items[idx].toJson(alloc)?;
            defer t_json.deinit();
            return buildJsonRpcSuccess(alloc, req_id, t_json.asSlice());
        }

        if (std.mem.eql(u8, method, "tasks/get")) {
            if (idx := _.task_index.get(task_id)) {
                let t_json = _.tasks.items[idx].toJson(alloc)?;
                defer t_json.deinit();
                return buildJsonRpcSuccess(alloc, req_id, t_json.asSlice());
            }
            return buildJsonRpcError(alloc, req_id, A2A_JSONRPC_TASK_NOT_FOUND, "task not found");
        }

        if (std.mem.eql(u8, method, "tasks/cancel")) {
            if (idx := _.task_index.get(task_id)) {
                if (_.tasks.items[idx].state.isTerminal()) {
                    return buildJsonRpcError(alloc, req_id, A2A_JSONRPC_TASK_NOT_CANCELABLE, "task is not cancelable");
                }
                _.tasks.items[idx].transition(.Canceled, now_ms)?;
                let t_json = _.tasks.items[idx].toJson(alloc)?;
                defer t_json.deinit();
                return buildJsonRpcSuccess(alloc, req_id, t_json.asSlice());
            }
            return buildJsonRpcError(alloc, req_id, A2A_JSONRPC_TASK_NOT_FOUND, "task not found");
        }

        return buildJsonRpcError(alloc, req_id, A2A_JSONRPC_METHOD_NOT_FOUND, "method not found");
    }

    ~init() {
        if (_.active) {
            _.task_index.deinit();
            let i: usize = 0;
            while (i < _.tasks.items.len) : (i += 1) {
                _.tasks.items[i].deinit();
            }
            _.tasks.deinit();
            _.card.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}
