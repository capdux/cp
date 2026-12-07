// Out-of-place 2D flat-slice transposition algorithms (small, tiled, recursive).
// Ported 1:1 from Rust `transpose` 0.2.3 (`src/out_of_place.rs`).

const std = @import("std");

/// Block size used by the tiling algorithms.
pub const BLOCK_SIZE: usize = 16;
/// Number of segments used by the segmented block transpose function.
pub const NBR_SEGMENTS: usize = 4;
/// Recursively split data until the number of rows and columns is below this limit.
pub const RECURSIVE_LIMIT: usize = 128;

/// Largest length for using the direct approach.
pub const SMALL_LEN: usize = 255;
/// Largest length for using the tiled approach.
pub const MEDIUM_LEN: usize = 1024 * 1024;

/// Errors returned by checked transpose operations.
pub error TransposeError {
    DimensionOverflow,
    InputLengthMismatch,
    OutputLengthMismatch,
    ScratchLengthMismatch,
}

/// Given an array of size `width * height`, representing a flattened row-major 2D array,
/// transpose the rows and columns into `output` using direct iteration.
/// Loop tiling is not effective for small arrays.
fn transposeSmall(comptime T: type, input: []const T, output: []T, width: usize, height: usize) {
    for (x of 0..width) {
        for (y of 0..height) {
            const input_index = x + y * width;
            const output_index = y + x * height;
            output[output_index] = input[input_index];
        }
    }
}

/// Transpose a rectangular tile of the array from `input` into `output` for cache locality.
fn transposeBlock(
    comptime T: type,
    input: []const T,
    output: []T,
    width: usize,
    height: usize,
    start_x: usize,
    start_y: usize,
    block_width: usize,
    block_height: usize,
) {
    for (inner_x of 0..block_width) {
        for (inner_y of 0..block_height) {
            const x = start_x + inner_x;
            const y = start_y + inner_y;

            const input_index = x + y * width;
            const output_index = y + x * height;
            output[output_index] = input[input_index];
        }
    }
}

/// Like `transposeBlock`, but subdivides the vertical block dimension into `NBR_SEGMENTS`
/// segments for improved cache behavior on very large arrays.
fn transposeBlockSegmented(
    comptime T: type,
    input: []const T,
    output: []T,
    width: usize,
    height: usize,
    start_x: usize,
    start_y: usize,
    block_width: usize,
    block_height: usize,
) {
    const height_per_div = block_height / NBR_SEGMENTS;
    for (subblock of 0..NBR_SEGMENTS) {
        for (inner_x of 0..block_width) {
            for (inner_y of 0..height_per_div) {
                const x = start_x + inner_x;
                const y = start_y + inner_y + subblock * height_per_div;

                const input_index = x + y * width;
                const output_index = y + x * height;
                output[output_index] = input[input_index];
            }
        }
    }
}

/// Divide the input into `BLOCK_SIZE * BLOCK_SIZE` tiles to reduce cache misses.
/// Suitable for medium-sized arrays where each tile fits in CPU caches.
fn transposeTiled(comptime T: type, input: []const T, output: []T, input_width: usize, input_height: usize) {
    const x_block_count = input_width / BLOCK_SIZE;
    const y_block_count = input_height / BLOCK_SIZE;

    const remainder_x = input_width - x_block_count * BLOCK_SIZE;
    const remainder_y = input_height - y_block_count * BLOCK_SIZE;

    for (y_block of 0..y_block_count) {
        for (x_block of 0..x_block_count) {
            transposeBlock(
                T,
                input,
                output,
                input_width,
                input_height,
                x_block * BLOCK_SIZE,
                y_block * BLOCK_SIZE,
                BLOCK_SIZE,
                BLOCK_SIZE,
            );
        }

        // Handle trailing columns not cleanly divisible by BLOCK_SIZE.
        if (remainder_x > 0) {
            transposeBlock(
                T,
                input,
                output,
                input_width,
                input_height,
                input_width - remainder_x,
                y_block * BLOCK_SIZE,
                remainder_x,
                BLOCK_SIZE,
            );
        }
    }

    // Handle trailing rows not cleanly divisible by BLOCK_SIZE.
    if (remainder_y > 0) {
        for (x_block of 0..x_block_count) {
            transposeBlock(
                T,
                input,
                output,
                input_width,
                input_height,
                x_block * BLOCK_SIZE,
                input_height - remainder_y,
                BLOCK_SIZE,
                remainder_y,
            );
        }

        // Handle bottom-right remainder corner.
        if (remainder_x > 0) {
            transposeBlock(
                T,
                input,
                output,
                input_width,
                input_height,
                input_width - remainder_x,
                input_height - remainder_y,
                remainder_x,
                remainder_y,
            );
        }
    }
}

/// Recursively subdivide large 2D arrays along their longer axis until sub-blocks
/// are below `RECURSIVE_LIMIT`, then transpose each sub-block with segmented tiling.
fn transposeRecursive(
    comptime T: type,
    input: []const T,
    output: []T,
    row_start: usize,
    row_end: usize,
    col_start: usize,
    col_end: usize,
    total_columns: usize,
    total_rows: usize,
) {
    const nbr_rows = row_end - row_start;
    const nbr_cols = col_end - col_start;
    if ((nbr_rows <= RECURSIVE_LIMIT && nbr_cols <= RECURSIVE_LIMIT) || nbr_rows <= 2 || nbr_cols <= 2) {
        const x_block_count = nbr_cols / BLOCK_SIZE;
        const y_block_count = nbr_rows / BLOCK_SIZE;

        const remainder_x = nbr_cols - x_block_count * BLOCK_SIZE;
        const remainder_y = nbr_rows - y_block_count * BLOCK_SIZE;

        for (y_block of 0..y_block_count) {
            for (x_block of 0..x_block_count) {
                transposeBlockSegmented(
                    T,
                    input,
                    output,
                    total_columns,
                    total_rows,
                    col_start + x_block * BLOCK_SIZE,
                    row_start + y_block * BLOCK_SIZE,
                    BLOCK_SIZE,
                    BLOCK_SIZE,
                );
            }

            if (remainder_x > 0) {
                transposeBlock(
                    T,
                    input,
                    output,
                    total_columns,
                    total_rows,
                    col_start + x_block_count * BLOCK_SIZE,
                    row_start + y_block * BLOCK_SIZE,
                    remainder_x,
                    BLOCK_SIZE,
                );
            }
        }

        if (remainder_y > 0) {
            for (x_block of 0..x_block_count) {
                transposeBlock(
                    T,
                    input,
                    output,
                    total_columns,
                    total_rows,
                    col_start + x_block * BLOCK_SIZE,
                    row_start + y_block_count * BLOCK_SIZE,
                    BLOCK_SIZE,
                    remainder_y,
                );
            }

            if (remainder_x > 0) {
                transposeBlock(
                    T,
                    input,
                    output,
                    total_columns,
                    total_rows,
                    col_start + x_block_count * BLOCK_SIZE,
                    row_start + y_block_count * BLOCK_SIZE,
                    remainder_x,
                    remainder_y,
                );
            }
        }
    } else if (nbr_rows >= nbr_cols) {
        const mid_row = row_start + (nbr_rows / 2);
        transposeRecursive(T, input, output, row_start, mid_row, col_start, col_end, total_columns, total_rows);
        transposeRecursive(T, input, output, mid_row, row_end, col_start, col_end, total_columns, total_rows);
    } else {
        const mid_col = col_start + (nbr_cols / 2);
        transposeRecursive(T, input, output, row_start, row_end, col_start, mid_col, total_columns, total_rows);
        transposeRecursive(T, input, output, row_start, row_end, mid_col, col_end, total_columns, total_rows);
    }
}

/// Checked out-of-place transpose returning an error if dimensions overflow or lengths mismatch.
pub fn transposeChecked(
    comptime T: type,
    input: []const T,
    output: []T,
    input_width: usize,
    input_height: usize,
): TransposeError!void {
    const prod = @mulWithOverflow(input_width, input_height);
    if (prod[1] != 0) return TransposeError.DimensionOverflow;
    if (input.len != prod[0]) return TransposeError.InputLengthMismatch;
    if (output.len != input.len) return TransposeError.OutputLengthMismatch;

    if (input.len <= SMALL_LEN) {
        transposeSmall(T, input, output, input_width, input_height);
    } else if (input.len <= MEDIUM_LEN) {
        transposeTiled(T, input, output, input_width, input_height);
    } else {
        transposeRecursive(T, input, output, 0, input_height, 0, input_width, input_width, input_height);
    }
}

/// Transpose the flattened row-major 2D `input` array into `output`.
/// Asserts that `input.len == input_width * input_height` and `output.len == input.len`.
pub fn transpose(comptime T: type, input: []const T, output: []T, input_width: usize, input_height: usize) {
    const prod = @mulWithOverflow(input_width, input_height);
    std.debug.assert(prod[1] == 0);
    std.debug.assert(prod[0] == input.len);
    std.debug.assert(input.len == output.len);
    if (input.len <= SMALL_LEN) {
        transposeSmall(T, input, output, input_width, input_height);
    } else if (input.len <= MEDIUM_LEN) {
        transposeTiled(T, input, output, input_width, input_height);
    } else {
        transposeRecursive(T, input, output, 0, input_height, 0, input_width, input_width, input_height);
    }
}
