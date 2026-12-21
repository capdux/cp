// Source: Absorbed from /data/dev/bun/src/threading/threading.cp | Synced: 2026-11-22T12:49:17Z
// ============================================================================
// Absorbed from Bun: bun/src/threading/arc_slice.cp
// Upstream Sync: Refer to bun/src/threading/arc_slice.zig for future upstream updates.
// ============================================================================
// Atomic reference-counted slice in CP
// Enables zero-copy, lock-free, immutable data sharing across threads and actors

pub fn ArcSlice(comptime T: type): type {
    const Header = struct {
        ref_count: std.atomic.Value(usize),
        allocator: std.mem.Allocator,
    };

    return struct {
        const Self = @This();

        items: []T = [],
        header: (*Header)? = null,

        pub static fn init(allocator: std.mem.Allocator, data: []const T): !Self {
            let hdr = try unsafe { allocator.create(Header) };
            errdefer { unsafe { allocator.destroy(hdr); } }

            const items = try unsafe { allocator.alloc(T, data.len) };
            errdefer { unsafe { allocator.free(items); } }

            hdr.* = .{
                .ref_count = std.atomic.Value(usize).init(1),
                .allocator = allocator,
            };
            @memcpy(items, data);

            return Self{
                .items = items,
                .header = hdr,
            };
        }

        pub fn clone(*_): Self {
            if (hdr := _.header) {
                * = hdr.ref_count.fetchAdd(1, .monotonic);
            }
            return Self{
                .items = _.items,
                .header = _.header,
            };
        }

        pub fn release(*_) {
            if (hdr := _.header) {
                _.header = null;
                if (hdr.ref_count.fetchSub(1, .acq_rel) == 1) {
                    unsafe { hdr.allocator.free(_.items); }
                    unsafe { hdr.allocator.destroy(hdr); }
                }
            }
        }

        pub fn deinit(*_) {
            _.release();
        }

        pub fn slice(*_): []const T {
            return _.items;
        }

        pub fn len(*_): usize {
            return _.items.len;
        }

        pub fn refCount(*_): usize {
            if (hdr := _.header) {
                return hdr.ref_count.load(.monotonic);
            }
            return 0;
        }

        pub fn get(*_, index: usize): T? {
            if (index >= _.items.len) return null;
            return _.items[index];
        }
    };
}
