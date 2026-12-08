// AV1 block sizes, mode-info coordinates, and superblock/tile offset types.
const std = @import("std");

pub const MI_SIZE_LOG2: usize = 2;
pub const MI_SIZE: usize = @as(usize, 1) << MI_SIZE_LOG2; // 4 pixels
pub const MAX_MIB_SIZE_LOG2: usize = 5;
pub const MAX_MIB_SIZE: usize = @as(usize, 1) << MAX_MIB_SIZE_LOG2; // 32 MI units = 128 pixels
pub const MAX_SB_SIZE_LOG2: usize = 7;
pub const MAX_SB_SIZE: usize = @as(usize, 1) << MAX_SB_SIZE_LOG2; // 128 pixels
pub const MAX_MIB_MASK: usize = MAX_MIB_SIZE - 1;

/// All 22 AV1 partition block sizes from 4x4 through 128x128.
pub const BlockSize = enum(u8) {
    BLOCK_4X4 = 0,
    BLOCK_4X8 = 1,
    BLOCK_8X4 = 2,
    BLOCK_8X8 = 3,
    BLOCK_8X16 = 4,
    BLOCK_16X8 = 5,
    BLOCK_16X16 = 6,
    BLOCK_16X32 = 7,
    BLOCK_32X16 = 8,
    BLOCK_32X32 = 9,
    BLOCK_32X64 = 10,
    BLOCK_64X32 = 11,
    BLOCK_64X64 = 12,
    BLOCK_64X128 = 13,
    BLOCK_128X64 = 14,
    BLOCK_128X128 = 15,
    BLOCK_4X16 = 16,
    BLOCK_16X4 = 17,
    BLOCK_8X32 = 18,
    BLOCK_32X8 = 19,
    BLOCK_16X64 = 20,
    BLOCK_64X16 = 21,

    pub fn width(): usize {
        return @as(usize, 1) << @as(u6, @intCast(_.widthLog2()));
    }

    pub fn height(): usize {
        return @as(usize, 1) << @as(u6, @intCast(_.heightLog2()));
    }

    pub fn widthLog2(): usize {
        return switch (_) {
            .BLOCK_4X4, .BLOCK_4X8, .BLOCK_4X16 => 2,
            .BLOCK_8X4, .BLOCK_8X8, .BLOCK_8X16, .BLOCK_8X32 => 3,
            .BLOCK_16X4, .BLOCK_16X8, .BLOCK_16X16, .BLOCK_16X32, .BLOCK_16X64 => 4,
            .BLOCK_32X8, .BLOCK_32X16, .BLOCK_32X32, .BLOCK_32X64 => 5,
            .BLOCK_64X16, .BLOCK_64X32, .BLOCK_64X64, .BLOCK_64X128 => 6,
            .BLOCK_128X64, .BLOCK_128X128 => 7,
        };
    }

    pub fn heightLog2(): usize {
        return switch (_) {
            .BLOCK_4X4, .BLOCK_8X4, .BLOCK_16X4 => 2,
            .BLOCK_4X8, .BLOCK_8X8, .BLOCK_16X8, .BLOCK_32X8 => 3,
            .BLOCK_4X16, .BLOCK_8X16, .BLOCK_16X16, .BLOCK_32X16, .BLOCK_64X16 => 4,
            .BLOCK_8X32, .BLOCK_16X32, .BLOCK_32X32, .BLOCK_64X32 => 5,
            .BLOCK_16X64, .BLOCK_32X64, .BLOCK_64X64, .BLOCK_128X64 => 6,
            .BLOCK_64X128, .BLOCK_128X128 => 7,
        };
    }

    pub fn widthMi(): usize {
        return _.width() >> MI_SIZE_LOG2;
    }

    pub fn heightMi(): usize {
        return _.height() >> MI_SIZE_LOG2;
    }

    pub fn widthMiLog2(): usize {
        return _.widthLog2() - MI_SIZE_LOG2;
    }

    pub fn heightMiLog2(): usize {
        return _.heightLog2() - MI_SIZE_LOG2;
    }

    pub fn area(): usize {
        return _.width() * _.height();
    }

    pub fn isSqr(): bool {
        return _.widthLog2() == _.heightLog2();
    }

    pub fn isRectAngle(): bool {
        return _.widthLog2() != _.heightLog2();
    }

    pub fn subsampledSize(xdec: usize, ydec: usize): BlockSize {
        const w = @max(@as(usize, 4), _.width() >> @as(u6, @intCast(xdec)));
        const h = @max(@as(usize, 4), _.height() >> @as(u6, @intCast(ydec)));
        return BlockSize.fromWidthAndHeight(w, h);
    }

    pub static fn fromWidthAndHeight(w: usize, h: usize): BlockSize {
        if (w == 4 and h == 4) return .BLOCK_4X4;
        if (w == 4 and h == 8) return .BLOCK_4X8;
        if (w == 8 and h == 4) return .BLOCK_8X4;
        if (w == 8 and h == 8) return .BLOCK_8X8;
        if (w == 8 and h == 16) return .BLOCK_8X16;
        if (w == 16 and h == 8) return .BLOCK_16X8;
        if (w == 16 and h == 16) return .BLOCK_16X16;
        if (w == 16 and h == 32) return .BLOCK_16X32;
        if (w == 32 and h == 16) return .BLOCK_32X16;
        if (w == 32 and h == 32) return .BLOCK_32X32;
        if (w == 32 and h == 64) return .BLOCK_32X64;
        if (w == 64 and h == 32) return .BLOCK_64X32;
        if (w == 64 and h == 64) return .BLOCK_64X64;
        if (w == 64 and h == 128) return .BLOCK_64X128;
        if (w == 128 and h == 64) return .BLOCK_128X64;
        if (w == 128 and h == 128) return .BLOCK_128X128;
        if (w == 4 and h == 16) return .BLOCK_4X16;
        if (w == 16 and h == 4) return .BLOCK_16X4;
        if (w == 8 and h == 32) return .BLOCK_8X32;
        if (w == 32 and h == 8) return .BLOCK_32X8;
        if (w == 16 and h == 64) return .BLOCK_16X64;
        if (w == 64 and h == 16) return .BLOCK_64X16;
        return .BLOCK_8X8;
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .BLOCK_4X4 => "4x4",
            .BLOCK_4X8 => "4x8",
            .BLOCK_8X4 => "8x4",
            .BLOCK_8X8 => "8x8",
            .BLOCK_8X16 => "8x16",
            .BLOCK_16X8 => "16x8",
            .BLOCK_16X16 => "16x16",
            .BLOCK_16X32 => "16x32",
            .BLOCK_32X16 => "32x16",
            .BLOCK_32X32 => "32x32",
            .BLOCK_32X64 => "32x64",
            .BLOCK_64X32 => "64x32",
            .BLOCK_64X64 => "64x64",
            .BLOCK_64X128 => "64x128",
            .BLOCK_128X64 => "128x64",
            .BLOCK_128X128 => "128x128",
            .BLOCK_4X16 => "4x16",
            .BLOCK_16X4 => "16x4",
            .BLOCK_8X32 => "8x32",
            .BLOCK_32X8 => "32x8",
            .BLOCK_16X64 => "16x64",
            .BLOCK_64X16 => "64x16",
        };
    }
};

/// Block offset in 4x4 MI units within a frame.
pub const BlockOffset = struct {
    x: usize,
    y: usize,

    pub static fn new(x: usize, y: usize): BlockOffset {
        return BlockOffset { x: x, y: y };
    }

    pub fn withOffset(col_offset: isize, row_offset: isize): BlockOffset {
        const nx: isize = @as(isize, @intCast(_.x)) + col_offset;
        const ny: isize = @as(isize, @intCast(_.y)) + row_offset;
        return BlockOffset {
            x: if (nx < 0) 0 else @intCast(nx),
            y: if (ny < 0) 0 else @intCast(ny),
        };
    }

    pub fn toLumaPlaneOffset(): PlaneBlockOffset {
        return PlaneBlockOffset { x: _.x, y: _.y };
    }

    pub fn toPlaneOffset(xdec: usize, ydec: usize): PlaneBlockOffset {
        return PlaneBlockOffset {
            x: _.x >> @as(u6, @intCast(xdec)),
            y: _.y >> @as(u6, @intCast(ydec)),
        };
    }

    pub fn toPixelX(): usize {
        return _.x << MI_SIZE_LOG2;
    }

    pub fn toPixelY(): usize {
        return _.y << MI_SIZE_LOG2;
    }

    pub fn eql(other: BlockOffset): bool {
        return _.x == other.x and _.y == other.y;
    }
};

/// Block offset in 4x4 MI units within a single (possibly subsampled) plane.
pub const PlaneBlockOffset = struct {
    x: usize,
    y: usize,

    pub static fn new(x: usize, y: usize): PlaneBlockOffset {
        return PlaneBlockOffset { x: x, y: y };
    }

    pub fn toPixelX(): usize {
        return _.x << MI_SIZE_LOG2;
    }

    pub fn toPixelY(): usize {
        return _.y << MI_SIZE_LOG2;
    }
};

/// Block offset in 4x4 MI units relative to a tile origin.
pub const TileBlockOffset = struct {
    x: usize,
    y: usize,

    pub static fn new(x: usize, y: usize): TileBlockOffset {
        return TileBlockOffset { x: x, y: y };
    }

    pub fn withOffset(dx: isize, dy: isize): TileBlockOffset {
        const nx: isize = @as(isize, @intCast(_.x)) + dx;
        const ny: isize = @as(isize, @intCast(_.y)) + dy;
        return TileBlockOffset {
            x: if (nx < 0) 0 else @intCast(nx),
            y: if (ny < 0) 0 else @intCast(ny),
        };
    }

    pub fn toBlockOffset(tile_origin: BlockOffset): BlockOffset {
        return BlockOffset {
            x: tile_origin.x + _.x,
            y: tile_origin.y + _.y,
        };
    }
};

/// Superblock offset within a frame or tile.
pub const SuperBlockOffset = struct {
    x: usize,
    y: usize,

    pub static fn new(x: usize, y: usize): SuperBlockOffset {
        return SuperBlockOffset { x: x, y: y };
    }

    pub fn toBlockOffset(sb_size_log2: usize): BlockOffset {
        const shift: u6 = @intCast(sb_size_log2 - MI_SIZE_LOG2);
        return BlockOffset {
            x: _.x << shift,
            y: _.y << shift,
        };
    }
};
