// Tile rectangle, tile motion stats slices, and multi-tile partitioning for motion estimation.
const std = @import("std");
import { BlockOffset, TileBlockOffset, MI_SIZE } from "./block.cp";
import { MEStats, FrameMEStats } from "./motion.cp";

/// Tile boundary rectangle in 4x4 MI block coordinates.
pub const TileRect = struct {
    x: usize,
    y: usize,
    width: usize,
    height: usize,

    pub static fn new(x: usize, y: usize, width: usize, height: usize): TileRect {
        return TileRect { x: x, y: y, width: width, height: height };
    }

    pub static fn fullFrame(cols_mi: usize, rows_mi: usize): TileRect {
        return TileRect { x: 0, y: 0, width: cols_mi, height: rows_mi };
    }

    pub fn pixelX(): usize {
        return _.x * MI_SIZE;
    }

    pub fn pixelY(): usize {
        return _.y * MI_SIZE;
    }

    pub fn pixelWidth(): usize {
        return _.width * MI_SIZE;
    }

    pub fn pixelHeight(): usize {
        return _.height * MI_SIZE;
    }

    pub fn containsBlock(bo: BlockOffset): bool {
        return bo.x >= _.x and bo.y >= _.y and
            bo.x < _.x + _.width and bo.y < _.y + _.height;
    }

    pub fn toFrameOffset(tbo: TileBlockOffset): BlockOffset {
        return BlockOffset.new(_.x + tbo.x, _.y + tbo.y);
    }

    pub fn areaBlocks(): usize {
        return _.width * _.height;
    }
};

/// Mutable view into a tile's slice of `FrameMEStats`.
pub const TileMotionStatsMut = struct {
    frame_stats: *FrameMEStats,
    rect: TileRect,

    pub static fn new(frame_stats: *FrameMEStats, rect: TileRect): TileMotionStatsMut {
        return TileMotionStatsMut {
            frame_stats: frame_stats,
            rect: rect,
        };
    }

    pub fn get(col: usize, row: usize): MEStats {
        if (col >= _.rect.width or row >= _.rect.height) return MEStats.default();
        return _.frame_stats.get(_.rect.x + col, _.rect.y + row);
    }

    pub fn set(*_, col: usize, row: usize, stats: MEStats) {
        if (col >= _.rect.width or row >= _.rect.height) return;
        _.frame_stats.set(_.rect.x + col, _.rect.y + row, stats);
    }

    pub fn fillBlock(*_, col: usize, row: usize, w_mi: usize, h_mi: usize, stats: MEStats) {
        const clamped_w = @min(w_mi, if (col < _.rect.width) _.rect.width - col else 0);
        const clamped_h = @min(h_mi, if (row < _.rect.height) _.rect.height - row else 0);
        _.frame_stats.fillBlock(_.rect.x + col, _.rect.y + row, clamped_w, clamped_h, stats);
    }

    pub fn cols(): usize {
        return _.rect.width;
    }

    pub fn rows(): usize {
        return _.rect.height;
    }
};

/// Grid dividing a frame into `tile_cols x tile_rows` rectangular tiles.
pub const TileGrid = struct {
    frame_cols_mi: usize,
    frame_rows_mi: usize,
    tile_cols: usize,
    tile_rows: usize,

    pub static fn new(
        frame_cols_mi: usize,
        frame_rows_mi: usize,
        tile_cols: usize,
        tile_rows: usize,
    ): TileGrid {
        return TileGrid {
            frame_cols_mi: frame_cols_mi,
            frame_rows_mi: frame_rows_mi,
            tile_cols: @max(@as(usize, 1), tile_cols),
            tile_rows: @max(@as(usize, 1), tile_rows),
        };
    }

    pub fn tileCount(): usize {
        return _.tile_cols * _.tile_rows;
    }

    pub fn tileRect(tc: usize, tr: usize): TileRect {
        const x0 = (tc * _.frame_cols_mi) / _.tile_cols;
        const x1 = ((tc + 1) * _.frame_cols_mi) / _.tile_cols;
        const y0 = (tr * _.frame_rows_mi) / _.tile_rows;
        const y1 = ((tr + 1) * _.frame_rows_mi) / _.tile_rows;
        return TileRect.new(x0, y0, x1 - x0, y1 - y0);
    }
};
