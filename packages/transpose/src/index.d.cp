// Type definitions for CP

export error TransposeError { DimensionOverflow, InputLengthMismatch, OutputLengthMismatch, ScratchLengthMismatch }

export fn transposeChecked(comptime T: type, input: &[]T, output: []T, input_width: usize, input_height: usize): void ! TransposeError;
export fn transpose(comptime T: type, input: &[]T, output: []T, input_width: usize, input_height: usize);
export fn multiplicativeInverse(a: usize, n: usize): usize;
export fn transposeInplaceChecked(comptime T: type, buffer: []T, scratch: []T, width: usize, height: usize): void ! TransposeError;
export fn transposeInplace(comptime T: type, buffer: []T, scratch: []T, width: usize, height: usize);
