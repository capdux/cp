// Experimental Tool Caller, Virtual Sandbox Session, Tool DAG Scheduler & Result Cache
// (1:1 port of ai@7.1.1 @ai-sdk/provider-utils Experimental_SandboxSession,
// Experimental_SandboxFileStat, Experimental_SandboxDirectoryEntry, experimental_toolCaller).

import { ManagedVec } from "cap:col";
import { strEq } from "cap:ascii";
import { JSONValue, stringifyJson } from "./types.cp";
import { ToolSet, ToolCall, ToolResult, executeToolCall } from "./tool.cp";
import { fnv1aHash64, currentTimeMs, startsWith } from "./util.cp";
const std = @import("std");

// ============================================================================
// Experimental Sandbox Session (Virtual In-Memory Filesystem for Safe Agents)
// ============================================================================

pub enum SandboxEntryKind {
    File,
    Directory,
}

pub struct SandboxFileStat {
    path: string = "",
    kind: SandboxEntryKind = .File,
    size_bytes: usize = 0,
    modified_at_ms: i64 = 0,
}

pub struct SandboxDirectoryEntry {
    name: string = "",
    kind: SandboxEntryKind = .File,
}

struct VirtualFile {
    path: string,
    content: []const u8,
    modified_at_ms: i64,
}

pub struct SandboxSession {
    session_id: string = "sandbox-0",
    files: ManagedVec<VirtualFile> = ManagedVec<VirtualFile>.init(std.heap.page_allocator),
    closed: bool = false,

    pub static fn init(session_id: string): SandboxSession {
        return SandboxSession{ session_id: session_id };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.files.deinit();
    }

    pub fn writeFile(*_, allocator: std.mem.Allocator, path: string, data: []const u8)! {
        if (_.closed) return error.SandboxClosed;
        let now = currentTimeMs();
        let i: usize = 0;
        while (i < _.files.items.len) {
            if (strEq(_.files.items[i].path, path)) {
                _.files.items[i].content = data;
                _.files.items[i].modified_at_ms = now;
                return;
            }
            i += 1;
        }
        if (_.files.buf.len == 0) _.files.alloc = allocator;
        try _.files.push(VirtualFile{
            path: path,
            content: data,
            modified_at_ms: now,
        });
    }

    pub fn readFile(path: string): ![]const u8 {
        if (_.closed) return error.SandboxClosed;
        for (f of _.files.items) {
            if (strEq(f.path, path)) return f.content;
        }
        return error.FileNotFound;
    }

    pub fn stat(path: string): !SandboxFileStat {
        if (_.closed) return error.SandboxClosed;
        for (f of _.files.items) {
            if (strEq(f.path, path)) {
                return SandboxFileStat{
                    path: f.path,
                    kind: .File,
                    size_bytes: f.content.len,
                    modified_at_ms: f.modified_at_ms,
                };
            }
        }
        return error.FileNotFound;
    }

    pub fn deleteFile(*_, path: string): bool {
        let i: usize = 0;
        while (i < _.files.items.len) {
            if (strEq(_.files.items[i].path, path)) {
                * = _.files.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn listDir(allocator: std.mem.Allocator, dir_prefix: string): ![]SandboxDirectoryEntry {
        let out = ManagedVec<SandboxDirectoryEntry>.init(allocator);
        for (f of _.files.items) {
            if (dir_prefix.len == 0 || startsWith(f.path, dir_prefix)) {
                try out.push(SandboxDirectoryEntry{
                    name: f.path,
                    kind: .File,
                });
            }
        }
        return try out.toOwnedSlice();
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

// ============================================================================
// Tool Result Memoization Cache & Batch Tool Caller
// ============================================================================

struct CachedToolOutput {
    hash: u64,
    tool_name: string,
    result: ToolResult,
    stored_at_ms: i64,
}

pub struct ToolResultCache {
    ttl_ms: i64 = 60000,
    entries: ManagedVec<CachedToolOutput> = ManagedVec<CachedToolOutput>.init(std.heap.page_allocator),
    hits: u64 = 0,
    misses: u64 = 0,

    pub static fn init(ttl_ms: i64): ToolResultCache {
        return ToolResultCache{ ttl_ms: ttl_ms };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub static fn computeKey(tool_name: string, raw_input: string): u64 {
        return fnv1aHash64(tool_name) ^ (fnv1aHash64(raw_input) *% 1099511628211);
    }

    pub fn get(*_, tool_name: string, raw_input: string, now_ms: i64): ToolResult? {
        let k = ToolResultCache.computeKey(tool_name, raw_input);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].hash == k && strEq(_.entries.items[i].tool_name, tool_name)) {
                if (_.ttl_ms > 0 && now_ms - _.entries.items[i].stored_at_ms > _.ttl_ms) {
                    * = _.entries.orderedRemove(i);
                    _.misses += 1;
                    return null;
                }
                _.hits += 1;
                return _.entries.items[i].result;
            }
            i += 1;
        }
        _.misses += 1;
        return null;
    }

    pub fn put(*_, allocator: std.mem.Allocator, tool_name: string, raw_input: string, res: ToolResult, now_ms: i64)! {
        let k = ToolResultCache.computeKey(tool_name, raw_input);
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(CachedToolOutput{
            hash: k,
            tool_name: tool_name,
            result: res,
            stored_at_ms: now_ms,
        });
    }
}

pub fn executeToolBatchWithCache(
    allocator: std.mem.Allocator,
    calls: []const ToolCall,
    tools: *const ToolSet,
    cache_opt: (*ToolResultCache)?
): ![]ToolResult {
    let out = ManagedVec<ToolResult>.init(allocator);
    let now = currentTimeMs();

    for (tc of calls) {
        if (cache := cache_opt) {
            if (cached := cache.get(tc.tool_name, tc.raw_input, now)) {
                let copy = cached;
                copy.tool_call_id = tc.tool_call_id;
                try out.push(copy);
                continue;
            }
        }
        let exec_res = try executeToolCall(allocator, tc, tools, [], null, []);
        if (tr := exec_res.tool_result) {
            if (cache := cache_opt) {
                if (!tr.is_error) {
                    try cache.put(allocator, tc.tool_name, tc.raw_input, tr, now);
                }
            }
            try out.push(tr);
        }
    }
    return try out.toOwnedSlice();
}
