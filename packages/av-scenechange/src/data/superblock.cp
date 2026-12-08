// Superblock grid geometry and iteration helpers.
const std = @import("std");
import { BlockOffset, SuperBlockOffset, MI_SIZE, MI_SIZE_LOG2 } from "./block.cp";
import { alignPowerOfTwoAndShift } from "../math.cp";

pub const SUPER_BLOCK_SHIFT: usize = 6; // 64x64 default superblock
pub const SUPER_BLOCK_SIZE: usize = @as(usize, 1) << SUPER_BLOCK_SHIFT;
pub const MI_SIZE_IN_SB: usize = SUPER_BLOCK_SIZE / MI_SIZE;

/// Dimensions of a frame's superblock grid.
pub const SuperBlockGrid = struct {
    cols: usize,
    rows: usize,
    sb_size_log2: usize,

    pub static fn fromResolution(width: usize, height: usize, sb_size_log2: usize): SuperBlockGrid {
        const shift: u6 = @intCast(sb_size_log2);
        return SuperBlockGrid {
            cols: alignPowerOfTwoAndShift(width, shift),
            rows: alignPowerOfTwoAndShift(height, shift),
            sb_size_log2: sb_size_log2,
        };
    }

    pub static fn default64(width: usize, height: usize): SuperBlockGrid {
        return SuperBlockGrid.fromResolution(width, height, SUPER_BLOCK_SHIFT);
    }

    pub fn sbSize(): usize {
        return @as(usize, 1) << @as(u6, @intCast(_.sb_size_log2));
    }

    pub fn totalSuperBlocks(): usize {
        return _.cols * _.rows;
    }

    pub fn sbOffsetFromBlock(bo: BlockOffset): SuperBlockOffset {
        const shift: u6 = @intCast(_.sb_size_log2 - MI_SIZE_LOG2);
        return SuperBlockOffset.new(bo.x >> shift, bo.y >> shift);
    }

    pub fn contains(sbo: SuperBlockOffset): bool {
        return sbo.x < _.cols and sbo.y < _.rows;
    }

    pub fn linearIndex(sbo: SuperBlockOffset): usize {
        return sbo.y * _.cols + sbo.x;
    }
};
