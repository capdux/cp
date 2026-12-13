// nan::external_string — v8::String::ExternalOneByteStringResource & ExternalStringResource
const std = @import("std");

/// Callback invoked when V8 disposes an external string resource.
pub const ExternalStringDisposeFn = *const fn (usize, usize) void;

/// `v8::String::ExternalOneByteStringResource` wrapper for zero-copy Latin-1/ASCII strings.
pub struct NanExternalOneByteStringResource {
    pub data: []const u8,
    pub disposed: bool,
    pub dispose_cb: ExternalStringDisposeFn?,
    pub user_ctx: usize,

    pub static fn init(data: []const u8, cb: ExternalStringDisposeFn?, ctx: usize): NanExternalOneByteStringResource {
        return NanExternalOneByteStringResource{
            data: data,
            disposed: false,
            dispose_cb: cb,
            user_ctx: ctx,
        };
    }

    pub fn length(): usize {
        if (_.disposed) return 0;
        return _.data.len;
    }

    pub fn asSlice(): []const u8 {
        if (_.disposed) return "";
        return _.data;
    }

    pub fn dispose(*_) {
        if (!_.disposed) {
            _.disposed = true;
            if (cb := _.dispose_cb) {
                cb(_.user_ctx, _.data.len);
            }
        }
    }
}

/// `v8::String::ExternalStringResource` wrapper for zero-copy UTF-16 strings.
pub struct NanExternalTwoByteStringResource {
    pub data: []const u16,
    pub disposed: bool,
    pub dispose_cb: ExternalStringDisposeFn?,
    pub user_ctx: usize,

    pub static fn init(data: []const u16, cb: ExternalStringDisposeFn?, ctx: usize): NanExternalTwoByteStringResource {
        return NanExternalTwoByteStringResource{
            data: data,
            disposed: false,
            dispose_cb: cb,
            user_ctx: ctx,
        };
    }

    pub fn length(): usize {
        if (_.disposed) return 0;
        return _.data.len;
    }

    pub fn asSlice(): []const u16 {
        if (_.disposed) return &.{};
        return _.data;
    }

    pub fn dispose(*_) {
        if (!_.disposed) {
            _.disposed = true;
            if (cb := _.dispose_cb) {
                cb(_.user_ctx, _.data.len * 2);
            }
        }
    }
}

/// Registry tracking live external string resources for deterministic cleanup on isolate teardown.
pub struct NanExternalStringPool {
    pub one_byte_resources: std.ArrayList(NanExternalOneByteStringResource),
    pub two_byte_resources: std.ArrayList(NanExternalTwoByteStringResource),
    pub total_external_bytes: usize,

    pub static fn init(): NanExternalStringPool {
        return NanExternalStringPool{
            one_byte_resources: .empty,
            two_byte_resources: .empty,
            total_external_bytes: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.one_byte_resources.items.len) {
            _.one_byte_resources.items[i].dispose();
        }
        for (i of 0.._.two_byte_resources.items.len) {
            _.two_byte_resources.items[i].dispose();
        }
        _.one_byte_resources.deinit(allocator);
        _.two_byte_resources.deinit(allocator);
        _.total_external_bytes = 0;
    }

    pub fn registerOneByte(*_, allocator: std.mem.Allocator, res: NanExternalOneByteStringResource): !usize {
        let idx = _.one_byte_resources.items.len;
        _.total_external_bytes += res.length();
        try _.one_byte_resources.append(allocator, res);
        return idx;
    }

    pub fn registerTwoByte(*_, allocator: std.mem.Allocator, res: NanExternalTwoByteStringResource): !usize {
        let idx = _.two_byte_resources.items.len;
        _.total_external_bytes += res.length() * 2;
        try _.two_byte_resources.append(allocator, res);
        return idx;
    }

    pub fn liveCount(): usize {
        let n: usize = 0;
        for (r of _.one_byte_resources.items) {
            if (!r.disposed) n += 1;
        }
        for (r of _.two_byte_resources.items) {
            if (!r.disposed) n += 1;
        }
        return n;
    }
}
