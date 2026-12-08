// Hierarchical dot-separated channel grouping (e.g. "diffuse.R", "diffuse.G", "specular.B").
// Ported from crates.io/exr@1.74.3 `src/image/channel_groups.rs`.

const std = @import("std");
import { ExrError } from "../error.cp";
import { Text, ChannelDescription, ChannelList } from "../meta/attribute.cp";

/// A named group of channel indices sharing a common dot-separated layer prefix
/// (e.g. group `"diffuse"` contains indices for `"diffuse.R"`, `"diffuse.G"`, `"diffuse.B"`).
pub struct ChannelGroup {
    /// Group prefix (empty string `""` for top-level unprefixed channels like `"R"`, `"G"`, `"B"`, `"A"`).
    pub name: Text,
    /// Indices into the owning `ChannelList.list`.
    pub channel_indices: []usize,

    pub fn len(): usize {
        return _.channel_indices.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
        if (_.channel_indices.len > 0) allocator.free(_.channel_indices);
        _.channel_indices = &[];
    }
}

/// Partition of a `ChannelList` into named `ChannelGroup`s based on OpenEXR dot-prefix conventions.
pub struct ChannelGroups {
    pub groups: []ChannelGroup,

    /// Group all channels in `channels` by their dot-separated prefix (`"layer.channel"` -> `"layer"`).
    pub static fn fromChannelList(
        allocator: std.mem.Allocator,
        channels: ChannelList,
    ): ChannelGroups ! ExrError {
        let group_names = std.ArrayListUnmanaged([]const u8).empty;
        defer group_names.deinit(allocator);

        let group_lists = std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)).empty;
        defer {
            let i: usize = 0;
            while (i < group_lists.items.len) : (i += 1) {
                group_lists.items[i].deinit(allocator);
            }
            group_lists.deinit(allocator);
        }

        let ch_idx: usize = 0;
        while (ch_idx < channels.list.len) : (ch_idx += 1) {
            const full_name = channels.list[ch_idx].name.slice();
            const prefix = extractPrefix(full_name);

            let found: usize? = null;
            let g: usize = 0;
            while (g < group_names.items.len) : (g += 1) {
                if (std.mem.eql(u8, group_names.items[g], prefix)) {
                    found = g;
                    break;
                }
            }

            if (g_idx := found) {
                group_lists.items[g_idx].append(allocator, ch_idx) catch return ExrError.OutOfMemory;
            } else {
                group_names.append(allocator, prefix) catch return ExrError.OutOfMemory;
                let lst = std.ArrayListUnmanaged(usize).empty;
                lst.append(allocator, ch_idx) catch {
                    lst.deinit(allocator);
                    return ExrError.OutOfMemory;
                };
                group_lists.append(allocator, lst) catch {
                    lst.deinit(allocator);
                    return ExrError.OutOfMemory;
                };
            }
        }

        let groups = allocator.alloc(ChannelGroup, group_names.items.len) catch return ExrError.OutOfMemory;
        let built: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < built) : (j += 1) {
                groups[j].deinit(allocator);
            }
            allocator.free(groups);
        }

        while (built < group_names.items.len) : (built += 1) {
            const gname = Text.fromSlice(allocator, group_names.items[built]) catch |e| return e;
            const indices = group_lists.items[built].toOwnedSlice(allocator) catch {
                let mut_g = gname;
                mut_g.deinit(allocator);
                return ExrError.OutOfMemory;
            };
            groups[built] = ChannelGroup {
                name: gname,
                channel_indices: indices,
            };
        }

        return ChannelGroups { groups: groups };
    }

    /// Find a group by exact prefix name (use `""` for top-level unprefixed channels).
    pub fn findGroup(prefix: []const u8): ChannelGroup? {
        for (g of _.groups) {
            if (g.name.eqlSlice(prefix)) return g;
        }
        return null;
    }

    pub fn len(): usize {
        return _.groups.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.groups.len) : (i += 1) {
            _.groups[i].deinit(allocator);
        }
        if (_.groups.len > 0) allocator.free(_.groups);
        _.groups = &[];
    }
}

/// Extract the dot-separated prefix of a channel name (`"a.b.R"` -> `"a.b"`, `"R"` -> `""`).
pub fn extractPrefix(channel_name: []const u8): []const u8 {
    let i: usize = channel_name.len;
    while (i > 0) {
        i -= 1;
        if (channel_name[i] == '.') {
            return channel_name[0..i];
        }
    }
    return "";
}

/// Extract the leaf channel name after the last dot (`"a.b.R"` -> `"R"`, `"R"` -> `"R"`).
pub fn extractLeafName(channel_name: []const u8): []const u8 {
    let i: usize = channel_name.len;
    while (i > 0) {
        i -= 1;
        if (channel_name[i] == '.') {
            return channel_name[i + 1 ..];
        }
    }
    return channel_name;
}
