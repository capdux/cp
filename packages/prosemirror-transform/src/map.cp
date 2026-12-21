const std = @import("std");

pub err TransformError {
    OutOfMemory,
    InvalidStep,
    InvalidRange,
    CannotReplace,
    CannotSplit,
    CannotJoin,
    CannotWrap,
    CannotLift,
    InvalidPosition,
    RecoveryFailed,
}

pub const DEL_BEFORE: u8 = 1;
pub const DEL_AFTER: u8 = 2;
pub const DEL_ACROSS: u8 = 4;
pub const DEL_SIDE: u8 = 8;

pub struct MapResult {
    pub pos: usize = 0,
    pub del_info: u8 = 0,
    pub recover_val: i64 = -1,

    pub fn deleted(): bool {
        return (_.del_info & DEL_SIDE) > 0;
    }

    pub fn deletedBefore(): bool {
        return (_.del_info & (DEL_BEFORE | DEL_ACROSS)) > 0;
    }

    pub fn deletedAfter(): bool {
        return (_.del_info & (DEL_AFTER | DEL_ACROSS)) > 0;
    }

    pub fn deletedAcross(): bool {
        return (_.del_info & DEL_ACROSS) > 0;
    }

    pub fn recover(): i64? {
        if (_.recover_val < 0) return null;
        return _.recover_val;
    }
}

pub fn makeRecover(index: usize, offset: usize): i64 {
    return @as(i64, @intCast(index)) + @as(i64, @intCast(offset)) * 65536;
}

pub fn recoverIndex(value: i64): usize {
    return @as(usize, @intCast(value & 0xffff));
}

pub fn recoverOffset(value: i64): usize {
    return @as(usize, @intCast(@divTrunc(value - (value & 0xffff), 65536)));
}

pub struct StepMap {
    pub ranges: []usize = [],
    pub inverted: bool = false,

    pub static fn empty(): StepMap {
        return StepMap{ ranges: [], inverted: false };
    }

    pub static fn init(allocator: std.mem.Allocator, ranges: []const usize, inverted: bool): !StepMap {
        if (ranges.len == 0) return StepMap.empty();
        return StepMap{
            ranges: try unsafe { allocator.dupe(usize, ranges) },
            inverted: inverted,
        };
    }

    pub static fn offset(allocator: std.mem.Allocator, n: i64): !StepMap {
        if (n == 0) return StepMap.empty();
        if (n < 0) {
            const arr: [3]usize = [0, @as(usize, @intCast(-n)), 0];
            return try StepMap.init(allocator, &arr, false);
        }
        const arr: [3]usize = [0, 0, @as(usize, @intCast(n))];
        return try StepMap.init(allocator, &arr, false);
    }

    pub fn clone(allocator: std.mem.Allocator): !StepMap {
        if (_.ranges.len == 0) return StepMap{ ranges: [], inverted: _.inverted };
        return StepMap{
            ranges: try unsafe { allocator.dupe(usize, _.ranges) },
            inverted: _.inverted,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ranges.len > 0) unsafe { allocator.free(_.ranges); }
        _.ranges = [];
    }

    pub fn invert(allocator: std.mem.Allocator): !StepMap {
        return StepMap{
            ranges: if (_.ranges.len > 0) try unsafe { allocator.dupe(usize, _.ranges) } else [],
            inverted: !_.inverted,
        };
    }

    pub fn recover(value: i64): !usize {
        let diff: i64 = 0;
        const index = recoverIndex(value);
        if (!_.inverted) {
            let i: usize = 0;
            while (i < index && i + 2 < _.ranges.len) {
                diff += @as(i64, @intCast(_.ranges[i + 2])) - @as(i64, @intCast(_.ranges[i + 1]));
                i += 3;
            }
        }
        if (index >= _.ranges.len) return TransformError.RecoveryFailed;
        const base = @as(i64, @intCast(_.ranges[index])) + @as(i64, @intCast(recoverOffset(value))) + diff;
        if (base < 0) return 0;
        return @as(usize, @intCast(base));
    }

    pub fn mapResult(pos: usize, assoc: i32): MapResult {
        return _.mapInternal(pos, assoc);
    }

    pub fn map(pos: usize, assoc: i32): usize {
        return _.mapInternal(pos, assoc).pos;
    }

    fn mapInternal(pos: usize, assoc: i32): MapResult {
        let diff: i64 = 0;
        const old_idx: usize = if (_.inverted) 2 else 1;
        const new_idx: usize = if (_.inverted) 1 else 2;

        let i: usize = 0;
        while (i + 2 < _.ranges.len) {
            const raw_start = @as(i64, @intCast(_.ranges[i])) - (if (_.inverted) diff else @as(i64, 0));
            const start = if (raw_start < 0) @as(usize, 0) else @as(usize, @intCast(raw_start));
            if (start > pos) break;
            const old_size = _.ranges[i + old_idx];
            const new_size = _.ranges[i + new_idx];
            const end = start + old_size;
            if (pos <= end) {
                const side: i32 = if (old_size == 0) assoc else if (pos == start) -1 else if (pos == end) 1 else assoc;
                const raw_res = @as(i64, @intCast(start)) + diff + (if (side < 0) @as(i64, 0) else @as(i64, @intCast(new_size)));
                const res_pos = if (raw_res < 0) @as(usize, 0) else @as(usize, @intCast(raw_res));
                let del: u8 = 0;
                if (pos == start) {
                    if (old_size > 0) del |= DEL_AFTER;
                } else if (pos == end) {
                    if (old_size > 0) del |= DEL_BEFORE;
                } else {
                    del |= DEL_BEFORE | DEL_AFTER | DEL_ACROSS;
                }
                if (assoc < 0) {
                    if (pos != start) del |= DEL_SIDE;
                } else {
                    if (pos != end) del |= DEL_SIDE;
                }
                const rec = if (pos == start || pos == end) @as(i64, -1) else makeRecover(i, pos - start);
                return MapResult{ pos: res_pos, del_info: del, recover_val: rec };
            }
            diff += @as(i64, @intCast(new_size)) - @as(i64, @intCast(old_size));
            i += 3;
        }
        const raw_final = @as(i64, @intCast(pos)) + diff;
        const final_pos = if (raw_final < 0) @as(usize, 0) else @as(usize, @intCast(raw_final));
        return MapResult{ pos: final_pos, del_info: 0, recover_val: -1 };
    }
}

pub struct MirrorPair {
    pub a: usize = 0,
    pub b: usize = 0,
}

pub struct Mapping {
    pub maps: std.ArrayList(StepMap) = std.ArrayList(StepMap).empty,
    pub mirrors: std.ArrayList(MirrorPair) = std.ArrayList(MirrorPair).empty,
    pub start_idx: usize = 0,
    pub end_idx: usize = 0,

    pub static fn init(): Mapping {
        return Mapping{
            maps: std.ArrayList(StepMap).empty,
            mirrors: std.ArrayList(MirrorPair).empty,
            start_idx: 0,
            end_idx: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.maps.items.len) {
            _.maps.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.maps.deinit(allocator);
        _.mirrors.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !Mapping {
        let out = Mapping.init();
        errdefer out.deinit(allocator);
        for (m of _.maps.items) {
            try out.maps.append(allocator, try m.clone(allocator));
        }
        for (mp of _.mirrors.items) {
            try out.mirrors.append(allocator, mp);
        }
        out.start_idx = _.start_idx;
        out.end_idx = _.end_idx;
        return out;
    }

    pub fn appendMap(*_, allocator: std.mem.Allocator, map_val: StepMap, mirror_idx: usize?): !void {
        const idx = _.maps.items.len;
        try _.maps.append(allocator, try map_val.clone(allocator));
        _.end_idx = _.maps.items.len;
        if (m := mirror_idx) {
            try _.setMirror(allocator, idx, m);
        }
    }

    pub fn appendMapping(*_, allocator: std.mem.Allocator, other: *const Mapping): !void {
        const start_size = _.maps.items.len;
        for (i of other.start_idx..other.end_idx) {
            const idx = @as(usize, @intCast(i));
            if (idx >= other.maps.items.len) break;
            let mirror_opt: usize? = null;
            if (mir := other.getMirror(idx)) {
                if (mir < idx) {
                    mirror_opt = start_size + (mir - other.start_idx);
                }
            }
            try _.appendMap(allocator, other.maps.items[idx], mirror_opt);
        }
    }

    pub fn appendMappingInverted(*_, allocator: std.mem.Allocator, other: *const Mapping): !void {
        const total = _.maps.items.len + (other.end_idx - other.start_idx);
        let i = other.end_idx;
        while (i > other.start_idx) {
            i -= 1;
            let inv = try other.maps.items[i].invert(allocator);
            defer inv.deinit(allocator);
            let mirror_opt: usize? = null;
            if (mir := other.getMirror(i)) {
                if (mir > i) {
                    mirror_opt = total - (mir - other.start_idx) - 1;
                }
            }
            try _.appendMap(allocator, inv, mirror_opt);
        }
    }

    pub fn setMirror(*_, allocator: std.mem.Allocator, n: usize, m: usize): !void {
        try _.mirrors.append(allocator, MirrorPair{ a: n, b: m });
    }

    pub fn getMirror(n: usize): usize? {
        for (mp of _.mirrors.items) {
            if (mp.a == n) return mp.b;
            if (mp.b == n) return mp.a;
        }
        return null;
    }

    pub fn slice(allocator: std.mem.Allocator, from_idx: usize, to_idx: usize?): !Mapping {
        let out = try _.clone(allocator);
        out.start_idx = from_idx;
        out.end_idx = to_idx orelse out.maps.items.len;
        return out;
    }

    pub fn invert(allocator: std.mem.Allocator): !Mapping {
        let out = Mapping.init();
        errdefer out.deinit(allocator);
        try out.appendMappingInverted(allocator, &_);
        return out;
    }

    pub fn map(pos: usize, assoc: i32): usize {
        return _.mapResult(pos, assoc).pos;
    }

    pub fn mapResult(pos: usize, assoc: i32): MapResult {
        let cur_pos = pos;
        let del_info: u8 = 0;
        let i = _.start_idx;
        while (i < _.end_idx && i < _.maps.items.len) {
            const res = _.maps.items[i].mapResult(cur_pos, assoc);
            if (res.recover_val >= 0) {
                if (mir := _.getMirror(i)) {
                    if (mir > i && mir < _.end_idx) {
                        i = mir;
                        cur_pos = _.maps.items[i].recover(res.recover_val) catch res.pos;
                        i += 1;
                        continue;
                    }
                }
            }
            del_info |= res.del_info;
            cur_pos = res.pos;
            i += 1;
        }
        return MapResult{ pos: cur_pos, del_info: del_info, recover_val: -1 };
    }
}
