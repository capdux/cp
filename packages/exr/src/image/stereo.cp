// OpenEXR Multi-View / Stereo S3D channel naming and view-resolution utilities.
// Implements the OpenEXR `ImfMultiView.cpp` specification for multi-view files (`multiView` attribute).

const std = @import("std");
import { ExrError } from "../error.cp";
import { Text, TextVector, ChannelList } from "../meta/attribute.cp";

/// Return the default view name from a `multiView` list (the first entry, or `""` if empty).
pub fn defaultViewName(multi_view: TextVector): []const u8 {
    if (multi_view.items.len == 0) return "";
    return multi_view.items[0].slice();
}

/// Extract the view name associated with `channel_name` given the header's `multiView` list.
/// OpenEXR Multi-View naming rules:
/// 1. If `channel_name` has no `.`, it belongs to the default view (`multiView[0]`).
/// 2. Split at the penultimate dot (`layer.view.channel` -> `view`, `view.channel` -> `view`).
/// 3. If that segment matches an entry in `multiView`, return it; otherwise it belongs to no specific view (`""`).
pub fn viewFromChannelName(channel_name: []const u8, multi_view: TextVector): []const u8 {
    if (multi_view.items.len == 0) return "";

    // Find last dot
    let last_dot: usize? = null;
    let i: usize = channel_name.len;
    while (i > 0) {
        i -= 1;
        if (channel_name[i] == '.') {
            last_dot = i;
            break;
        }
    }

    // No dot -> belongs to default view
    const ld = last_dot orelse return defaultViewName(multi_view);

    // Find second-to-last dot (if any)
    let prev_dot: usize? = null;
    i = ld;
    while (i > 0) {
        i -= 1;
        if (channel_name[i] == '.') {
            prev_dot = i;
            break;
        }
    }

    const candidate = if (pd := prev_dot)
        channel_name[pd + 1 .. ld]
    else
        channel_name[0..ld];

    for (v of multi_view.items) {
        if (v.eqlSlice(candidate)) return candidate;
    }

    // If single-dot and prefix is not a view name, it's a layer channel in the default view
    return "";
}

/// Strip the view name from a multi-view channel name (e.g. `"left.R"` -> `"R"`, `"diffuse.right.G"` -> `"diffuse.G"`).
pub fn removeViewName(
    allocator: std.mem.Allocator,
    channel_name: []const u8,
    view_name: []const u8,
): ([]u8) ! ExrError {
    if (view_name.len == 0) {
        const copy = unsafe { allocator.alloc(u8, channel_name.len) } catch return ExrError.OutOfMemory;
        @memcpy(copy, channel_name);
        return copy;
    }

    // Find last dot
    let last_dot: usize? = null;
    let i: usize = channel_name.len;
    while (i > 0) {
        i -= 1;
        if (channel_name[i] == '.') {
            last_dot = i;
            break;
        }
    }

    const ld = last_dot orelse {
        const copy = unsafe { allocator.alloc(u8, channel_name.len) } catch return ExrError.OutOfMemory;
        @memcpy(copy, channel_name);
        return copy;
    };

    let prev_dot: usize? = null;
    i = ld;
    while (i > 0) {
        i -= 1;
        if (channel_name[i] == '.') {
            prev_dot = i;
            break;
        }
    }

    const candidate = if (pd := prev_dot) channel_name[pd + 1 .. ld] else channel_name[0..ld];
    if (!std.mem.eql(u8, candidate, view_name)) {
        const copy = unsafe { allocator.alloc(u8, channel_name.len) } catch return ExrError.OutOfMemory;
        @memcpy(copy, channel_name);
        return copy;
    }

    const suffix = channel_name[ld + 1 ..];
    if (pd := prev_dot) {
        const prefix = channel_name[0..pd];
        let out = unsafe { allocator.alloc(u8, prefix.len + 1 + suffix.len) } catch return ExrError.OutOfMemory;
        @memcpy(out[0..prefix.len], prefix);
        out[prefix.len] = '.';
        @memcpy(out[prefix.len + 1 ..], suffix);
        return out;
    } else {
        const out = unsafe { allocator.alloc(u8, suffix.len) } catch return ExrError.OutOfMemory;
        @memcpy(out, suffix);
        return out;
    }
}

/// Insert `view_name` before the leaf channel component (e.g. `("diffuse.R", "right")` -> `"diffuse.right.R"`).
pub fn insertViewName(
    allocator: std.mem.Allocator,
    channel_name: []const u8,
    view_name: []const u8,
): ([]u8) ! ExrError {
    if (view_name.len == 0) {
        const copy = unsafe { allocator.alloc(u8, channel_name.len) } catch return ExrError.OutOfMemory;
        @memcpy(copy, channel_name);
        return copy;
    }

    let last_dot: usize? = null;
    let i: usize = channel_name.len;
    while (i > 0) {
        i -= 1;
        if (channel_name[i] == '.') {
            last_dot = i;
            break;
        }
    }

    if (ld := last_dot) {
        const prefix = channel_name[0..ld];
        const suffix = channel_name[ld + 1 ..];
        let out = unsafe { allocator.alloc(u8, prefix.len + 1 + view_name.len + 1 + suffix.len) } catch return ExrError.OutOfMemory;
        @memcpy(out[0..prefix.len], prefix);
        out[prefix.len] = '.';
        @memcpy(out[prefix.len + 1 .. prefix.len + 1 + view_name.len], view_name);
        out[prefix.len + 1 + view_name.len] = '.';
        @memcpy(out[prefix.len + 2 + view_name.len ..], suffix);
        return out;
    } else {
        let out = unsafe { allocator.alloc(u8, view_name.len + 1 + channel_name.len) } catch return ExrError.OutOfMemory;
        @memcpy(out[0..view_name.len], view_name);
        out[view_name.len] = '.';
        @memcpy(out[view_name.len + 1 ..], channel_name);
        return out;
    }
}

/// Return indices of all channels in `channels` that belong to `view_name`.
pub fn channelIndicesInView(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    multi_view: TextVector,
    view_name: []const u8,
): ([]usize) ! ExrError {
    let out = std.ArrayListUnmanaged(usize).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < channels.list.len) : (i += 1) {
        const v = viewFromChannelName(channels.list[i].name.slice(), multi_view);
        if (std.mem.eql(u8, v, view_name)) {
            out.append(allocator, i) catch return ExrError.OutOfMemory;
        }
    }
    return out.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
}

/// Return `true` if `ch_a` and `ch_b` are stereo counterparts representing the same semantic channel
/// across two different views in `multi_view` (e.g. `"left.R"` and `"right.R"`).
pub fn areViewCounterparts(
    allocator: std.mem.Allocator,
    ch_a: []const u8,
    ch_b: []const u8,
    multi_view: TextVector,
): bool ! ExrError {
    const va = viewFromChannelName(ch_a, multi_view);
    const vb = viewFromChannelName(ch_b, multi_view);
    if (va.len == 0 || vb.len == 0 || std.mem.eql(u8, va, vb)) return false;

    const base_a = removeViewName(allocator, ch_a, va) catch |e| return e;
    defer { unsafe { allocator.free(base_a); } }
    const base_b = removeViewName(allocator, ch_b, vb) catch |e| return e;
    defer { unsafe { allocator.free(base_b); } }

    return std.mem.eql(u8, base_a, base_b);
}
