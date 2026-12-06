// deflate64/src/output_window.cp — 128 KiB circular sliding window for Deflate64 decompression.
// Ported 1:1 from crates.io/deflate64@0.1.12 `src/output_window.rs`.

import { InputBuffer } from "./input_buffer.cp";

/// Circular output window size (128 KiB = 131,072 bytes).
///
/// With Deflate64 we can have up to a 65,538 length and up to a 65,536 distance.
/// A 128 KiB power-of-two window guarantees both full 64 KiB back-reference history
/// and at least 65,538 free bytes before flushing.
pub const WINDOW_SIZE: usize = 131072;

/// Bitmask for wrapping indices modulo `WINDOW_SIZE` (`WINDOW_SIZE - 1`).
pub const WINDOW_MASK: usize = 131071;

/// Maximum back-reference distance for checkpoint history retention (64 KiB).
pub const CHECKPOINT_HISTORY_MAX: usize = 65536;

/// Two-part slice pair returned by `OutputWindow.getCheckpointData()` when history wraps around.
pub struct CheckpointWindowSlices {
    /// First contiguous history segment.
    pub first: []const u8,
    /// Second contiguous history segment (empty if no wrap-around occurred).
    pub second: []const u8,
}

/// Circular 128 KiB sliding window maintaining decompressed output and LZ77 history.
pub struct OutputWindow {
    /// Fixed 128 KiB ring buffer.
    pub window: [131072]u8,
    /// Next write position in `window` (`0..WINDOW_SIZE`).
    pub end: usize,
    /// Number of decompressed bytes not yet drained to the caller.
    pub bytes_used: usize,

    /// Creates a zero-initialized `OutputWindow`.
    pub static fn new(): OutputWindow {
        return OutputWindow {
            window: std.mem.zeroes([131072]u8),
            end: 0,
            bytes_used: 0,
        };
    }

    /// Resets unconsumed byte count to 0 (used when `uncompressed_size` limit is reached).
    pub fn clearBytesUsed(*_) {
        _.bytes_used = 0;
    }

    /// Writes a single literal byte into the circular output window.
    pub fn write(*_, b: u8) {
        _.window[_.end] = b;
        _.end = (_.end + 1) & WINDOW_MASK;
        _.bytes_used += 1;
    }

    /// Copies `length` bytes from `distance` bytes behind `end` into the output window.
    ///
    /// Processes byte-by-byte in the forward direction so overlapping RLE matches
    /// (`distance < length`) expand naturally.
    pub fn writeLengthDistance(*_, length: usize, distance: usize) {
        _.bytes_used += length;
        let src_idx: usize = (_.end -% distance) & WINDOW_MASK;
        let dst_idx: usize = _.end;
        let i: usize = 0;
        while (i < length) {
            _.window[dst_idx] = _.window[src_idx];
            dst_idx = (dst_idx + 1) & WINDOW_MASK;
            src_idx = (src_idx + 1) & WINDOW_MASK;
            i += 1;
        }
        _.end = dst_idx;
    }

    /// Copies up to `length` raw bytes directly from `input` into the window
    /// (used for uncompressed/stored blocks).
    pub fn copyFrom(*_, input: *InputBuffer, req_len: usize): usize {
        const free_space = WINDOW_SIZE - _.bytes_used;
        const avail_in = input.availableBytes();
        let length = req_len;
        if (free_space < length) length = free_space;
        if (avail_in < length) length = avail_in;

        let copied: usize = 0;
        const tail_len = WINDOW_SIZE - _.end;
        if (length > tail_len) {
            copied = input.copyTo(_.window[_.end..( _.end + tail_len)]);
            if (copied == tail_len) {
                copied += input.copyTo(_.window[0..(length - tail_len)]);
            }
        } else {
            copied = input.copyTo(_.window[_.end..(_.end + length)]);
        }

        _.end = (_.end + copied) & WINDOW_MASK;
        _.bytes_used += copied;
        return copied;
    }

    /// Returns the number of free bytes remaining in the output window.
    pub fn freeBytes(): usize {
        return WINDOW_SIZE - _.bytes_used;
    }

    /// Returns the number of unconsumed decompressed bytes waiting in the window.
    pub fn availableBytes(): usize {
        return _.bytes_used;
    }

    /// Drains up to `output.len` decompressed bytes from the window into `output`.
    pub fn copyTo(*_, output: []u8): usize {
        let copy_end: usize = 0;
        let copied: usize = output.len;
        if (output.len > _.bytes_used) {
            copy_end = _.end;
            copied = _.bytes_used;
        } else {
            copy_end = ((_.end -% _.bytes_used) +% output.len) & WINDOW_MASK;
        }

        let out_offset: usize = 0;
        let rem_len: usize = copied;
        if (rem_len > copy_end) {
            const tail_len = rem_len - copy_end;
            const win_start = WINDOW_SIZE - tail_len;
            let i: usize = 0;
            while (i < tail_len) {
                output[i] = _.window[win_start + i];
                i += 1;
            }
            out_offset = tail_len;
            rem_len = copy_end;
        }

        const src_start = copy_end - rem_len;
        let j: usize = 0;
        while (j < rem_len) {
            output[out_offset + j] = _.window[src_start + j];
            j += 1;
        }

        _.bytes_used -= copied;
        return copied;
    }

    /// Returns one or two contiguous slices covering the history + unread bytes needed
    /// for checkpoint serialization.
    pub fn getCheckpointData(*_, total_output_written: u64): CheckpointWindowSlices {
        const hist_u64 = if (total_output_written < @as(u64, CHECKPOINT_HISTORY_MAX))
            total_output_written
        else
            @as(u64, CHECKPOINT_HISTORY_MAX);
        const history_needed: usize = @as(usize, @intCast(hist_u64));
        const data_len = if (history_needed > _.bytes_used) history_needed else _.bytes_used;
        const start = (_.end + WINDOW_SIZE - data_len) & WINDOW_MASK;
        if (data_len <= WINDOW_SIZE - start) {
            return CheckpointWindowSlices {
                first: _.window[start..(start + data_len)],
                second: _.window[0..0],
            };
        }
        return CheckpointWindowSlices {
            first: _.window[start..WINDOW_SIZE],
            second: _.window[0.._.end],
        };
    }

    /// Restores the sliding window contents and unread byte count from a checkpoint.
    pub fn restoreFromCheckpoint(*_, data: []const u8, unread_bytes: usize) {
        let i: usize = 0;
        while (i < data.len) {
            _.window[i] = data[i];
            i += 1;
        }
        _.end = data.len;
        _.bytes_used = unread_bytes;
    }
}
