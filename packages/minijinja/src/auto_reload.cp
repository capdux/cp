// Content-hashed template cache and auto-reload coordinator for MiniJinja.
// Mirrors `minijinja-autoreload` concepts for deterministic, zero-wall-clock hot reloading.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result, UnitResult } from "./error.cp";
import { Environment } from "./environment.cp";

/// Computes a deterministic 64-bit FNV-1a content hash of a template source string.
pub fn hashTemplateSource(src: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        h = (h ^ u64(src[i])) *% 0x100000001b3;
    }
    return h;
}

/// Metadata tracked for each cached template entry.
pub struct CachedTemplateMeta {
    name: []u8,
    content_hash: u64 = 0,
    source_len: usize = 0,
    generation: u64 = 0,
    hit_count: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
    }
}

/// Cache telemetry statistics.
pub struct CacheStats {
    entries: usize = 0,
    hits: u64 = 0,
    misses: u64 = 0,
    reloads: u64 = 0,
    evictions: u64 = 0,
    generation: u64 = 0,

    pub fn hitRate(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) return 0.0;
        const h: f64 = @floatFromInt(_.hits);
        const t: f64 = @floatFromInt(total);
        return h / t;
    }
}

/// Content-hashed template cache wrapping a MiniJinja `Environment`.
/// Automatically skips recompilation when a template's source hash has not changed,
/// tracks cache hits/misses/reloads, and supports capacity-bounded eviction.
pub struct TemplateCache {
    alloc: std.mem.Allocator,
    env: Environment,
    metas: ManagedVec<CachedTemplateMeta>,
    max_entries: usize = 512,
    generation: u64 = 0,
    hits: u64 = 0,
    misses: u64 = 0,
    reloads: u64 = 0,
    evictions: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, max_entries: usize): TemplateCache {
        return TemplateCache{
            alloc: alloc,
            env: Environment.init(alloc),
            metas: ManagedVec<CachedTemplateMeta>.init(alloc),
            max_entries: if (max_entries == 0) 64 else max_entries,
            generation: 0,
            hits: 0,
            misses: 0,
            reloads: 0,
            evictions: 0,
        };
    }

    /// Registers or reloads a template only if its content hash changed.
    /// Returns `Ok(true)` if compiled/reloaded, `Ok(false)` on unchanged cache hit.
    pub fn upsertTemplate(*_, tpl_name: []const u8, tpl_source: []const u8): Result(bool) {
        const h = hashTemplateSource(tpl_source);
        if (idx := _.findMetaIndex(tpl_name)) {
            if (_.metas.items[idx].content_hash == h && _.metas.items[idx].source_len == tpl_source.len) {
                _.metas.items[idx].hit_count += 1;
                _.hits += 1;
                return Result(bool){ .Ok = false };
            }
            const add_res = _.env.addTemplate(tpl_name, tpl_source);
            if (add_res.isErr()) return Result(bool){ .Err = add_res.unwrapErr() };
            _.generation += 1;
            _.metas.items[idx].content_hash = h;
            _.metas.items[idx].source_len = tpl_source.len;
            _.metas.items[idx].generation = _.generation;
            _.reloads += 1;
            return Result(bool){ .Ok = true };
        }

        // Evict oldest entry if at capacity
        if (_.metas.items.len >= _.max_entries && _.metas.items.len > 0) {
            _.evictOldest();
        }

        const add_res = _.env.addTemplate(tpl_name, tpl_source);
        if (add_res.isErr()) return Result(bool){ .Err = add_res.unwrapErr() };

        const name_copy = unsafe { _.alloc.dupe(u8, tpl_name) } catch {
            return Result(bool){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        _.generation += 1;
        _.metas.push(CachedTemplateMeta{
            name: name_copy,
            content_hash: h,
            source_len: tpl_source.len,
            generation: _.generation,
            hit_count: 0,
        }) catch {
            unsafe { _.alloc.free(name_copy); }
            return Result(bool){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        _.misses += 1;
        return Result(bool){ .Ok = true };
    }

    /// Invalidates and removes a template by name.
    pub fn invalidate(*_, tpl_name: []const u8): bool {
        if (idx := _.findMetaIndex(tpl_name)) {
            * = _.env.removeTemplate(tpl_name);
            _.metas.items[idx].deinit(_.alloc);
            * = _.metas.orderedRemove(idx);
            return true;
        }
        return false;
    }

    /// Invalidates all cached templates.
    pub fn invalidateAll(*_) {
        _.env.clearTemplates();
        let i: usize = 0;
        while (i < _.metas.items.len) : (i += 1) {
            _.metas.items[i].deinit(_.alloc);
        }
        _.metas.clearRetainingCapacity();
        _.generation += 1;
    }

    /// Checks whether a template is cached and matches `source`'s hash.
    pub fn isFresh(tpl_name: []const u8, tpl_source: []const u8): bool {
        const h = hashTemplateSource(tpl_source);
        if (idx := _.findMetaIndex(tpl_name)) {
            return _.metas.items[idx].content_hash == h && _.metas.items[idx].source_len == tpl_source.len;
        }
        return false;
    }

    /// Returns current cache telemetry statistics.
    pub fn stats(): CacheStats {
        return CacheStats{
            entries: _.metas.items.len,
            hits: _.hits,
            misses: _.misses,
            reloads: _.reloads,
            evictions: _.evictions,
            generation: _.generation,
        };
    }

    fn findMetaIndex(tpl_name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.metas.items.len) : (i += 1) {
            if (bytesEq(_.metas.items[i].name, tpl_name)) return i;
        }
        return null;
    }

    fn evictOldest(*_) {
        if (_.metas.items.len == 0) return;
        let victim_idx: usize = 0;
        let oldest_gen = _.metas.items[0].generation;
        let i: usize = 1;
        while (i < _.metas.items.len) : (i += 1) {
            if (_.metas.items[i].generation < oldest_gen) {
                oldest_gen = _.metas.items[i].generation;
                victim_idx = i;
            }
        }
        * = _.env.removeTemplate(_.metas.items[victim_idx].name);
        _.metas.items[victim_idx].deinit(_.alloc);
        * = _.metas.orderedRemove(victim_idx);
        _.evictions += 1;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.metas.items.len) : (i += 1) {
            _.metas.items[i].deinit(_.alloc);
        }
        _.metas.deinit();
        _.env.deinit();
    }
}
