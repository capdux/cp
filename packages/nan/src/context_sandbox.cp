// nan::context_sandbox — v8::Context / Nan::GetCurrentContext / ContextScope & SecurityToken
const std = @import("std");
import { NanValue } from "./value.cp";
import { NanObjectStore } from "./object_store.cp";

/// Execution context descriptor (`v8::Context`).
pub struct NanContext {
    pub context_id: u64,
    pub global_obj_id: u64,
    pub security_token: []const u8,
    pub code_gen_allowed: bool,
    pub entered_depth: u32,
    pub embedder_data: [8]usize,

    pub static fn init(ctx_id: u64, global_obj_id: u64): NanContext {
        return NanContext{
            context_id: ctx_id,
            global_obj_id: global_obj_id,
            security_token: "default",
            code_gen_allowed: true,
            entered_depth: 0,
            embedder_data: std.mem.zeroes([8]usize),
        };
    }

    pub fn enter(*_) {
        _.entered_depth += 1;
    }

    pub fn exit(*_) {
        if (_.entered_depth > 0) _.entered_depth -= 1;
    }

    pub fn isEntered(): bool {
        return _.entered_depth > 0;
    }

    pub fn setSecurityToken(*_, token: []const u8) {
        _.security_token = token;
    }

    pub fn allowCodeGenerationFromStrings(*_, allow: bool) {
        _.code_gen_allowed = allow;
    }

    pub fn setEmbedderData(*_, slot: usize, val: usize): bool {
        if (slot >= 8) return false;
        _.embedder_data[slot] = val;
        return true;
    }

    pub fn getEmbedderData(slot: usize): usize {
        if (slot >= 8) return 0;
        return _.embedder_data[slot];
    }

    pub fn global(): NanValue {
        return NanValue.fromObjectId(_.global_obj_id, .object_val);
    }

    pub fn sharesOriginWith(other: NanContext): bool {
        return std.mem.eql(u8, _.security_token, other.security_token);
    }
}

/// Context stack manager backing `Nan::GetCurrentContext()`.
pub struct NanContextStack {
    pub contexts: std.ArrayList(NanContext),
    pub active_stack: std.ArrayList(usize),
    pub next_ctx_id: u64,

    pub static fn init(): NanContextStack {
        return NanContextStack{
            contexts: .empty,
            active_stack: .empty,
            next_ctx_id: 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.contexts.deinit(allocator);
        _.active_stack.deinit(allocator);
    }

    pub fn createContext(*_, allocator: std.mem.Allocator, store: *NanObjectStore): !usize {
        let g = try store.newObject(allocator);
        let id = _.next_ctx_id;
        _.next_ctx_id += 1;
        let idx = _.contexts.items.len;
        try _.contexts.append(allocator, NanContext.init(id, g.obj_id));
        return idx;
    }

    pub fn enterContext(*_, allocator: std.mem.Allocator, idx: usize): !bool {
        if (idx >= _.contexts.items.len) return false;
        _.contexts.items[idx].enter();
        try _.active_stack.append(allocator, idx);
        return true;
    }

    pub fn exitContext(*_): bool {
        if (_.active_stack.items.len == 0) return false;
        let top = _.active_stack.pop() orelse return false;
        _.contexts.items[top].exit();
        return true;
    }

    pub fn currentContextIndex(): usize? {
        if (_.active_stack.items.len == 0) return null;
        return _.active_stack.items[_.active_stack.items.len - 1];
    }

    pub fn currentGlobalObjId(): u64? {
        let idx = _.currentContextIndex() orelse return null;
        return _.contexts.items[idx].global_obj_id;
    }
}
