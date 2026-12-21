// GraphQL Dynamic Schema Executor, Request/Response, DataLoader, Relay Connections, and graphql-transport-ws
// Ported from crates.io/async-graphql@7.2.1 src/{schema,dynamic/*,dataloader/*,types/connection/*,http/websocket}.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { GqlErr, Pos, Value, ServerError, appendEscapedJsonString } from "./value.cp";
import { ExecutableDocument, OperationDef, Selection, SelectionKind, GqlParser } from "./parser.cp";
import { Registry, MetaType, MetaField, validateDocument } from "./registry.cp";

pub struct Request {
    pub query: string;
    pub operation_name: string? = null;
    pub variables: Value? = null;

    pub static fn init(query: string): Request {
        return Request{ query: query };
    }
}

pub struct Response {
    pub alloc: std.mem.Allocator;
    pub data: Value;
    pub errors: std.ArrayListUnmanaged(ServerError);

    pub static fn ok(alloc: std.mem.Allocator, data: Value): Response {
        return Response{
            alloc: alloc,
            data: data,
            errors: std.ArrayListUnmanaged(ServerError).empty,
        };
    }

    pub static fn fromError(alloc: std.mem.Allocator, msg: string, pos: Pos?): !Response {
        let errs = ManagedVec<ServerError>.init(alloc);
        errs.push(ServerError.init(alloc, msg, pos)?)?;
        return Response{
            alloc: alloc,
            data: Value.nullVal(),
            errors: errs,
        };
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
        let i: usize = 0;
        while (i < _.errors.items.len) {
            _.errors.items[i].deinit();
            i += 1;
        }
        _.errors.deinit(_.alloc);
    }

    pub fn isOk(): bool {
        return _.errors.items.len == 0;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.appendSlice(alloc, "{\"data\":")?;
        _.data.appendJson(alloc, &out)?;
        if (_.errors.items.len > 0) {
            out.appendSlice(alloc, ",\"errors\":[")?;
            let i: usize = 0;
            while (i < _.errors.items.len) {
                if (i > 0) { out.append(alloc, ',')?; }
                _.errors.items[i].appendJson(alloc, &out)?;
                i += 1;
            }
            out.append(alloc, ']')?;
        }
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

// Dynamic GraphQL Schema supporting static/dynamic root field values, aliases, variables,
// @include/@skip directives, fragments, __typename introspection, and depth/complexity limits
pub struct Schema {
    pub alloc: std.mem.Allocator;
    pub registry: Registry;
    pub root_data: Value;
    pub max_depth: usize? = null;
    pub max_complexity: usize? = null;

    pub static fn init(alloc: std.mem.Allocator, query_type: string): !Schema {
        return Schema{
            alloc: alloc,
            registry: Registry.init(alloc, query_type)?,
            root_data: Value.objectVal(),
            max_depth: null,
            max_complexity: null,
        };
    }

    pub fn deinit(*_) {
        _.registry.deinit();
        _.root_data.deinit(_.alloc);
    }

    pub fn setRootField(*_, field_name: string, val: Value): !void {
        _.root_data.objectSet(_.alloc, field_name, val)?;
    }

    pub fn limitDepth(*_, d: usize) { _.max_depth = d; }
    pub fn limitComplexity(*_, c: usize) { _.max_complexity = c; }

    pub fn sdl(alloc: std.mem.Allocator): ![]u8 {
        return _.registry.exportSdl(alloc);
    }

    static fn evalDirectives(s: *const Selection, vars: Value?): bool {
        let i: usize = 0;
        while (i < s.directives.items.len) {
            const d = &s.directives.items[i];
            if (std.mem.eql(u8, d.name, "skip") || std.mem.eql(u8, d.name, "include")) {
                let cond_val = false;
                if (d.arguments.items.len > 0) {
                    const arg = &d.arguments.items[0];
                    if (vname := arg.var_name) {
                        if (vobj := vars) {
                            if (vptr := vobj.objectGet(vname)) {
                                cond_val = vptr.bool_val;
                            }
                        }
                    } else {
                        cond_val = arg.value.bool_val;
                    }
                }
                if (std.mem.eql(u8, d.name, "skip") && cond_val) { return false; }
                if (std.mem.eql(u8, d.name, "include") && !cond_val) { return false; }
            }
            i += 1;
        }
        return true;
    }

    fn executeSelectionSet(
        alloc: std.mem.Allocator,
        doc: *const ExecutableDocument,
        sels: []const Selection,
        current_val: *const Value,
        type_name: string,
        vars: Value?,
        out_obj: *Value,
    ): !void {
        let i: usize = 0;
        while (i < sels.len) {
            const sel = &sels[i];
            if (!Schema.evalDirectives(sel, vars)) {
                i += 1;
                continue;
            }
            switch (sel.kind) {
                .Field => {
                    const rkey = sel.responseKey();
                    if (std.mem.eql(u8, sel.name, "__typename")) {
                        out_obj.objectSet(alloc, rkey, Value.stringVal(alloc, type_name)?)?;
                    } else if (field_ptr := current_val.objectGet(sel.name)) {
                        if (sel.selection_set.items.len > 0 && field_ptr.kind == .Object) {
                            let sub_obj = Value.objectVal();
                            errdefer sub_obj.deinit(alloc);
                            _.executeSelectionSet(alloc, doc, sel.selection_set.items, field_ptr, sel.name, vars, &sub_obj)?;
                            out_obj.objectSet(alloc, rkey, sub_obj)?;
                        } else if (sel.selection_set.items.len > 0 && field_ptr.kind == .List) {
                            let sub_list = Value.listVal();
                            errdefer sub_list.deinit(alloc);
                            let li: usize = 0;
                            while (li < field_ptr.list_val.items.len) {
                                let item_obj = Value.objectVal();
                                errdefer item_obj.deinit(alloc);
                                _.executeSelectionSet(alloc, doc, sel.selection_set.items, field_ptr.list_val.items[li], sel.name, vars, &item_obj)?;
                                sub_list.listPush(alloc, item_obj)?;
                                li += 1;
                            }
                            out_obj.objectSet(alloc, rkey, sub_list)?;
                        } else {
                            out_obj.objectSet(alloc, rkey, field_ptr.clone(alloc)?)?;
                        }
                    } else {
                        out_obj.objectSet(alloc, rkey, Value.nullVal())?;
                    }
                },
                .InlineFragment => {
                    _.executeSelectionSet(alloc, doc, sel.selection_set.items, current_val, type_name, vars, out_obj)?;
                },
                .FragmentSpread => {
                    if (frag := doc.findFragment(sel.name)) {
                        _.executeSelectionSet(alloc, doc, frag.selection_set.items, current_val, type_name, vars, out_obj)?;
                    }
                },
            }
            i += 1;
        }
    }

    pub fn execute(alloc: std.mem.Allocator, req: Request): !Response {
        let doc = GqlParser.parseDocument(alloc, req.query) catch {
            return Response.fromError(alloc, "GraphQL syntax error", null);
        };
        defer doc.deinit();

        * = validateDocument(&doc, _.max_depth, _.max_complexity, null) catch |e| {
            const msg = switch (e) {
                GqlErr.DepthLimitExceeded => "Query is nested too deep",
                GqlErr.ComplexityLimitExceeded => "Query is too complex",
                else => "GraphQL validation error",
            };
            return Response.fromError(alloc, msg, null);
        };

        if (doc.operations.items.len == 0) {
            return Response.fromError(alloc, "No operation found", null);
        }
        let op = &doc.operations.items[0];
        if (target_name := req.operation_name) {
            let found = false;
            let i: usize = 0;
            while (i < doc.operations.items.len) {
                if (on := doc.operations.items[i].name) {
                    if (std.mem.eql(u8, on, target_name)) {
                        op = &doc.operations.items[i];
                        found = true;
                        break;
                    }
                }
                i += 1;
            }
            if (!found) {
                return Response.fromError(alloc, "Unknown operation name", null);
            }
        }

        let data_obj = Value.objectVal();
        errdefer data_obj.deinit(alloc);
        _.executeSelectionSet(alloc, &doc, op.selection_set.items, &_.root_data, _.registry.query_type, req.variables, &data_obj)?;
        return Response.ok(alloc, data_obj);
    }
}

// DataLoader with in-memory key deduplication cache (matching dataloader/mod.rs)
pub struct DataLoaderCache {
    pub alloc: std.mem.Allocator;
    pub entries: std.StringHashMapUnmanaged(Value);
    pub hits: u64 = 0;
    pub misses: u64 = 0;

    pub static fn init(alloc: std.mem.Allocator): DataLoaderCache {
        return DataLoaderCache{
            alloc: alloc,
            entries: std.StringHashMapUnmanaged(Value).empty,
        };
    }

    pub fn deinit(*_) {
        let it = _.entries.iterator();
        while (e := it.next()) {
            unsafe { _.alloc.free(e.key_ptr.*); }
            e.value_ptr.deinit(_.alloc);
        }
        _.entries.deinit(_.alloc);
    }

    pub fn put(*_, key: string, val: Value): !void {
        if (old := _.entries.getPtr(key)) {
            old.deinit(_.alloc);
            old.* = val;
            return;
        }
        const kdup = unsafe { _.alloc.dupe(u8, key) }?;
        errdefer { unsafe { _.alloc.free(kdup); } }
        _.entries.put(_.alloc, kdup, val)?;
    }

    pub fn get(*_, key: string): (*const Value)? {
        if (ptr := _.entries.getPtr(key)) {
            _.hits += 1;
            return ptr;
        }
        _.misses += 1;
        return null;
    }
}

// Relay Cursor Connection Pagination (types/connection/mod.rs)
pub struct PageInfo {
    pub has_previous_page: bool = false;
    pub has_next_page: bool = false;
    pub start_cursor: ([]u8)? = null;
    pub end_cursor: ([]u8)? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (s := _.start_cursor) { unsafe { alloc.free(s); } }
        if (e := _.end_cursor) { unsafe { alloc.free(e); } }
    }
}

// GraphQL-over-WebSocket (`graphql-transport-ws`) client/server message types (http/websocket.rs)
pub enum WsMessageType {
    ConnectionInit,
    ConnectionAck,
    Ping,
    Pong,
    Subscribe,
    Next,
    Error,
    Complete,

    pub fn asStr(): string {
        return switch (_) {
            .ConnectionInit => "connection_init",
            .ConnectionAck => "connection_ack",
            .Ping => "ping",
            .Pong => "pong",
            .Subscribe => "subscribe",
            .Next => "next",
            .Error => "error",
            .Complete => "complete",
        };
    }

    pub static fn parse(s: string): !WsMessageType {
        if (std.mem.eql(u8, s, "connection_init")) { return .ConnectionInit; }
        if (std.mem.eql(u8, s, "connection_ack")) { return .ConnectionAck; }
        if (std.mem.eql(u8, s, "ping")) { return .Ping; }
        if (std.mem.eql(u8, s, "pong")) { return .Pong; }
        if (std.mem.eql(u8, s, "subscribe")) { return .Subscribe; }
        if (std.mem.eql(u8, s, "next")) { return .Next; }
        if (std.mem.eql(u8, s, "error")) { return .Error; }
        if (std.mem.eql(u8, s, "complete")) { return .Complete; }
        return GqlErr.InvalidWebSocketMessage;
    }
}

pub fn encodeWsGqlMessage(alloc: std.mem.Allocator, msg_type: WsMessageType, id: string?, payload_json: string?): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "{\"type\":\"")?;
    out.appendSlice(alloc, msg_type.asStr())?;
    out.append(alloc, '"')?;
    if (i := id) {
        out.appendSlice(alloc, ",\"id\":")?;
        appendEscapedJsonString(alloc, &out, i)?;
    }
    if (p := payload_json) {
        out.appendSlice(alloc, ",\"payload\":")?;
        out.appendSlice(alloc, p)?;
    }
    out.append(alloc, '}')?;
    return out.toOwnedSlice(alloc);
}
