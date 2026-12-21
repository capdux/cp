// Source: Absorbed from /data/dev/bun/src/sourcemap/Chunk.cp | Synced: 2026-11-24T04:35:11Z
// ============================================================================
// lib/sourcemap/chunk.cp — 构建产物分块（Chunk / SourceMapChunk）与 SourceMap v3 拼接引擎
// 吸收自 Bun src/sourcemap/Chunk.cp
// ============================================================================

import { SourceMapping, binarySearchMappings, sortMappingsSlice, encodeMappingsList } from "./mapping.cp";
import { ParsedSourceMapRecord, appendBytes, appendJsonQuoted } from "./parsedSourceMap.cp";
import { VLQ } from "./vlq.cp";
import { OwnedBytes, ManagedVec } from "cap:col";
const std = @import("std");

pub struct Chunk {
    mappings_count: usize = 0,
    final_generated_line: i32 = 0,
    final_generated_column: i32 = 0,
    should_ignore: bool = false,
    source_root: string = "",

    sources: ManagedVec<string>? = null,
    sources_content: ManagedVec<string>? = null,
    names: ManagedVec<string>? = null,
    mappings: ManagedVec<SourceMapping>? = null,

    pub static fn init(): Chunk {
        return Chunk{
            mappings_count: 0,
            final_generated_line: 0,
            final_generated_column: 0,
            should_ignore: false,
            source_root: "",
            sources: null,
            sources_content: null,
            names: null,
            mappings: null,
        };
    }

    pub fn setSourceRoot(*_, allocator: std.mem.Allocator, root: string): !void {
        if (_.source_root.len > 0) {
            unsafe { allocator.free(_.source_root); }
            _.source_root = "";
        }
        if (root.len > 0) {
            _.source_root = unsafe { allocator.dupe(u8, root) } catch return error.OutOfMemory;
        }
    }

    pub fn addSource(*_, allocator: std.mem.Allocator, source_path: string, content: string): i32! {
        if (_.sources == null) {
            _.sources = ManagedVec<string>.init(allocator);
        }
        if (_.sources_content == null) {
            _.sources_content = ManagedVec<string>.init(allocator);
        }
        let idx: usize = 0;
        for (s in _.sources.?.asSlice()) {
            if (std.mem.eql(u8, s, source_path)) {
                if (content.len > 0 && idx < _.sources_content.?.length() && _.sources_content.?.items[idx].len == 0) {
                    _.sources_content.?.items[idx] = unsafe { allocator.dupe(u8, content) } catch return error.OutOfMemory;
                }
                return idx as i32;
            }
            idx += 1;
        }

        const new_idx = _.sources.?.length() as i32;
        const dup_path = unsafe { allocator.dupe(u8, source_path) } catch return error.OutOfMemory;
        errdefer { if (dup_path.len > 0) unsafe { allocator.free(dup_path); } }
        _.sources.?.push(dup_path) catch return error.OutOfMemory;

        const dup_content = if (content.len > 0) (unsafe { allocator.dupe(u8, content) } catch return error.OutOfMemory) else "";
        errdefer { if (dup_content.len > 0) unsafe { allocator.free(dup_content); } }
        _.sources_content.?.push(dup_content) catch return error.OutOfMemory;

        return new_idx;
    }

    pub fn addName(*_, allocator: std.mem.Allocator, name: string): i32! {
        if (_.names == null) {
            _.names = ManagedVec<string>.init(allocator);
        }
        let idx: usize = 0;
        for (n in _.names.?.asSlice()) {
            if (std.mem.eql(u8, n, name)) {
                return idx as i32;
            }
            idx += 1;
        }

        const new_idx = _.names.?.length() as i32;
        const dup_name = unsafe { allocator.dupe(u8, name) } catch return error.OutOfMemory;
        errdefer { if (dup_name.len > 0) unsafe { allocator.free(dup_name); } }
        _.names.?.push(dup_name) catch return error.OutOfMemory;
        return new_idx;
    }

    pub fn addMapping(*_, allocator: std.mem.Allocator, m: SourceMapping): !void {
        if (_.mappings == null) {
            _.mappings = ManagedVec<SourceMapping>.init(allocator);
        }
        _.mappings.?.push(m) catch return error.OutOfMemory;
        _.mappings_count += 1;
        _.final_generated_line = m.generated_line;
        _.final_generated_column = m.generated_column;
    }

    pub fn sortMappings(*_) {
        if (_.mappings != null) {
            sortMappingsSlice(_.mappings.?.asMutSlice());
            if (_.mappings.?.length() > 0) {
                let last = _.mappings.?.items[_.mappings.?.length() - 1];
                _.final_generated_line = last.generated_line;
                _.final_generated_column = last.generated_column;
            }
        }
    }

    pub fn find(*_, generated_line: i32, generated_col: i32): SourceMapping? {
        if (_.mappings == null) return null;
        if (idx := binarySearchMappings(_.mappings.?.asSlice(), generated_line, generated_col)) {
            return _.mappings.?.items[idx];
        }
        return null;
    }

    /// 将另一段 SourceMapChunk 拼接合并到当前 Chunk 中（自动去重合并 sources/sourcesContent/names 并重映射行列与索引）
    pub fn appendChunk(*_, allocator: std.mem.Allocator, other: &Chunk, line_offset: i32, col_offset: i32): !void {
        let src_remap = ManagedVec<i32>.init(allocator);
        defer src_remap.deinit();
        if (other.sources != null) {
            let i: usize = 0;
            const other_sources = other.sources.?.asSlice();
            while (i < other_sources.len) {
                let content: string = "";
                if (other.sources_content != null && i < other.sources_content.?.length()) {
                    content = other.sources_content.?.asSlice()[i];
                }
                let new_src_idx = try _.addSource(allocator, other_sources[i], content);
                src_remap.push(new_src_idx) catch return error.OutOfMemory;
                i += 1;
            }
        }

        let name_remap = ManagedVec<i32>.init(allocator);
        defer name_remap.deinit();
        if (other.names != null) {
            for (n in other.names.?.asSlice()) {
                let new_name_idx = try _.addName(allocator, n);
                name_remap.push(new_name_idx) catch return error.OutOfMemory;
            }
        }

        if (other.mappings != null) {
            for (m in other.mappings.?.asSlice()) {
                let remapped_src: i32 = -1;
                if (m.source_index >= 0 && (m.source_index as usize) < src_remap.length()) {
                    remapped_src = src_remap.asSlice()[m.source_index as usize];
                }
                let remapped_name: i32 = -1;
                if (m.name_index >= 0 && (m.name_index as usize) < name_remap.length()) {
                    remapped_name = name_remap.asSlice()[m.name_index as usize];
                }
                let adj_col: i32 = if (m.generated_line == 0) (m.generated_column + col_offset) else m.generated_column;
                try _.addMapping(allocator, SourceMapping{
                    generated_line: m.generated_line + line_offset,
                    generated_column: adj_col,
                    source_index: remapped_src,
                    original_line: m.original_line,
                    original_column: m.original_column,
                    name_index: remapped_name,
                });
            }
        }
    }

    /// 将一个已解析的 ParsedSourceMapRecord 转换为可拼接的 SourceMapChunk
    pub static fn fromParsed(allocator: std.mem.Allocator, rec: &ParsedSourceMapRecord): Chunk! {
        let chunk = Chunk.init();
        errdefer chunk.deinit(allocator);

        if (rec.source_root.len > 0) {
            try chunk.setSourceRoot(allocator, rec.source_root);
        }
        let i: usize = 0;
        while (i < rec.sources.len) {
            let content: string = if (i < rec.sources_content.len) rec.sources_content[i] else "";
            * = try chunk.addSource(allocator, rec.sources[i], content);
            i += 1;
        }
        for (n in rec.names) {
            * = try chunk.addName(allocator, n);
        }
        for (m in rec.mappings) {
            try chunk.addMapping(allocator, m);
        }
        return chunk;
    }

    /// 合并多段 SourceMapChunk 及其对应的输出起始行偏移，生成统一的拼接 SourceMap
    pub static fn merge(allocator: std.mem.Allocator, chunks: []const Chunk, line_offsets: []const i32): Chunk! {
        let merged = Chunk.init();
        errdefer merged.deinit(allocator);

        let i: usize = 0;
        while (i < chunks.len) {
            let off: i32 = if (i < line_offsets.len) line_offsets[i] else 0;
            try merged.appendChunk(allocator, &chunks[i], off, 0);
            i += 1;
        }
        merged.sortMappings();
        return merged;
    }

    /// 生成符合 SourceMap v3 规范的标准 mappings 字符串
    pub fn generateMappingsString(*_, allocator: std.mem.Allocator): []u8! {
        const slice: []const SourceMapping = if (_.mappings != null) _.mappings.?.asSlice() else &.{};
        return encodeMappingsList(allocator, slice);
    }

    /// 渲染完整的 SourceMap v3 JSON 字符串
    pub fn printSourceMapJSON(*_, allocator: std.mem.Allocator, file_name: string, include_contents: bool): []u8! {
        const mappings_str = try _.generateMappingsString(allocator);
        defer { unsafe { allocator.free(mappings_str); } }

        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();

        try appendBytes(&out, allocator, "{\n  \"version\": 3,\n  \"file\": ");
        try appendJsonQuoted(&out, allocator, file_name);
        if (_.source_root.len > 0) {
            try appendBytes(&out, allocator, ",\n  \"sourceRoot\": ");
            try appendJsonQuoted(&out, allocator, _.source_root);
        }
        try appendBytes(&out, allocator, ",\n  \"sources\": [");

        if (_.sources != null) {
            let i: usize = 0;
            for (s in _.sources.?.asSlice()) {
                if (i > 0) try appendBytes(&out, allocator, ", ");
                try appendJsonQuoted(&out, allocator, s);
                i += 1;
            }
        }
        try appendBytes(&out, allocator, "]");

        if (include_contents && _.sources_content != null && _.sources_content.?.length() > 0) {
            try appendBytes(&out, allocator, ",\n  \"sourcesContent\": [");
            let j: usize = 0;
            for (sc in _.sources_content.?.asSlice()) {
                if (j > 0) try appendBytes(&out, allocator, ", ");
                try appendJsonQuoted(&out, allocator, sc);
                j += 1;
            }
            try appendBytes(&out, allocator, "]");
        }

        try appendBytes(&out, allocator, ",\n  \"names\": [");
        if (_.names != null) {
            let k: usize = 0;
            for (n in _.names.?.asSlice()) {
                if (k > 0) try appendBytes(&out, allocator, ", ");
                try appendJsonQuoted(&out, allocator, n);
                k += 1;
            }
        }
        try appendBytes(&out, allocator, "],\n  \"mappings\": ");
        try appendJsonQuoted(&out, allocator, mappings_str);
        try appendBytes(&out, allocator, "\n}\n");

        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.source_root.len > 0) {
            unsafe { allocator.free(_.source_root); }
            _.source_root = "";
        }
        if (_.sources != null) {
            for (s in _.sources.?.asSlice()) {
                if (s.len > 0) unsafe { allocator.free(s); }
            }
            _.sources.?.deinit();
            _.sources = null;
        }

        if (_.sources_content != null) {
            for (sc in _.sources_content.?.asSlice()) {
                if (sc.len > 0) unsafe { allocator.free(sc); }
            }
            _.sources_content.?.deinit();
            _.sources_content = null;
        }

        if (_.names != null) {
            for (n in _.names.?.asSlice()) {
                if (n.len > 0) unsafe { allocator.free(n); }
            }
            _.names.?.deinit();
            _.names = null;
        }

        if (_.mappings != null) {
            _.mappings.?.deinit();
            _.mappings = null;
        }
        _.mappings_count = 0;
    }
}

pub const SourceMapChunk = Chunk;
