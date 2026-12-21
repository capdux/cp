// Core Safetensors types: TensorInfo, Metadata, TensorView, SafeTensors, serialize, serializeToFile.
// Ported 1:1 from Rust `safetensors` 0.8.0 (`src/tensor.rs`).

const std = @import("std");
import {
    MAX_HEADER_SIZE,
    N_LEN,
    SafeTensorError,
    Dtype,
    dtypeBitsize,
    dtypeAlignmentRank,
} from "./dtype.cp";
import {
    InvalidSlice,
    TensorIndexer,
    SliceIterator,
} from "./slice.cp";
import {
    MetadataEntry,
    HeaderTensorRef,
    ParsedTensor,
    parseHeaderJson,
    serializeHeaderJson,
} from "./header.cp";

export { MetadataEntry } from "./header.cp";

/// A single tensor metadata entry within a safetensors header.
pub struct TensorInfo {
    pub name: []u8,
    pub dtype: Dtype,
    pub shape: []usize,
    pub offset_start: usize,
    pub offset_end: usize,
}

/// Input descriptor for serializing a named tensor view.
pub struct NamedTensor {
    pub name: []const u8,
    pub view: TensorView,
}

/// A zero-copy readable view of a single tensor within a byte buffer.
pub struct TensorView {
    pub dtype: Dtype,
    pub shape: []const usize,
    pub data: []const u8,

    /// Create and validate a new `TensorView`.
    pub static fn new(dtype: Dtype, shape: []const usize, data: []const u8): SafeTensorError!TensorView {
        let n_elements: usize = 1;
        for (i of 0..shape.len) {
            const mul_res = @mulWithOverflow(n_elements, shape[i]);
            if (mul_res[1] != 0) return SafeTensorError.ValidationOverflow;
            n_elements = mul_res[0];
        }
        const bits_res = @mulWithOverflow(n_elements, dtypeBitsize(dtype));
        if (bits_res[1] != 0) return SafeTensorError.ValidationOverflow;
        const nbits: usize = bits_res[0];
        if (nbits % 8 != 0) {
            return SafeTensorError.MisalignedSlice;
        }
        const expected_size: usize = nbits / 8;
        if (data.len != expected_size) {
            return SafeTensorError.InvalidTensorView;
        }
        return TensorView {
            dtype: dtype,
            shape: shape,
            data: data,
        };
    }

    pub fn dataLen(): usize {
        return _.data.len;
    }

    /// Return a lazy `SliceIterator` yielding byte chunks for the requested slice.
    pub fn slicedData(allocator: std.mem.Allocator, slices: []const TensorIndexer): SliceIterator ! InvalidSlice {
        return SliceIterator.new(allocator, _.dtype, _.shape, _.data, slices);
    }
}

/// Validated header metadata indexing all tensors in a safetensors buffer.
pub struct Metadata {
    allocator: std.mem.Allocator,
    entries: []MetadataEntry,
    tensors: []TensorInfo,

    pub fn deinit(*_) {
        for (i of 0.._.entries.len) {
            unsafe { _.allocator.free(_.entries[i].key); }
            unsafe { _.allocator.free(_.entries[i].value); }
        }
        if (_.entries.len > 0) unsafe { _.allocator.free(_.entries); }
        for (i of 0.._.tensors.len) {
            unsafe { _.allocator.free(_.tensors[i].name); }
            unsafe { _.allocator.free(_.tensors[i].shape); }
        }
        if (_.tensors.len > 0) unsafe { _.allocator.free(_.tensors); }
        _.entries = @as([]MetadataEntry, &.{});
        _.tensors = @as([]TensorInfo, &.{});
    }

    /// Validate contiguous offsets and shape * dtype byte lengths. Returns total data bytes.
    pub fn validate(): SafeTensorError!usize {
        let start: usize = 0;
        for (i of 0.._.tensors.len) {
            const tinfo = _.tensors[i];
            const s: usize = tinfo.offset_start;
            const e: usize = tinfo.offset_end;
            if (s != start || e < s) {
                return SafeTensorError.InvalidOffset;
            }
            start = e;

            let nelements: usize = 1;
            for (j of 0..tinfo.shape.len) {
                const mul_res = @mulWithOverflow(nelements, tinfo.shape[j]);
                if (mul_res[1] != 0) return SafeTensorError.ValidationOverflow;
                nelements = mul_res[0];
            }
            const bits_res = @mulWithOverflow(nelements, dtypeBitsize(tinfo.dtype));
            if (bits_res[1] != 0) return SafeTensorError.ValidationOverflow;
            const nbits: usize = bits_res[0];
            if (nbits % 8 != 0) {
                return SafeTensorError.MisalignedSlice;
            }
            const expected_size: usize = nbits / 8;
            if (e - s != expected_size) {
                return SafeTensorError.TensorInvalidInfo;
            }
        }
        return start;
    }

    /// Look up tensor metadata by name.
    pub fn info(name: []const u8): TensorInfo? {
        for (i of 0.._.tensors.len) {
            if (std.mem.eql(u8, _.tensors[i].name, name)) {
                return _.tensors[i];
            }
        }
        return null;
    }

    /// Return the total byte length of the tensor data section.
    pub fn dataLen(): usize {
        if (_.tensors.len == 0) return 0;
        return _.tensors[_.tensors.len - 1].offset_end;
    }

    /// Return all custom `__metadata__` key-value entries.
    pub fn metadataEntries(): []const MetadataEntry {
        return _.entries;
    }

    /// Look up a custom `__metadata__` value by key.
    pub fn metadataGet(key: []const u8): ([]const u8)? {
        for (i of 0.._.entries.len) {
            if (std.mem.eql(u8, _.entries[i].key, key)) {
                return _.entries[i].value;
            }
        }
        return null;
    }

    /// Return tensor names ordered by ascending byte offset.
    pub fn offsetKeys(allocator: std.mem.Allocator): ![][]const u8 {
        let keys = try unsafe { allocator.alloc([]const u8, _.tensors.len) };
        for (i of 0.._.tensors.len) {
            keys[i] = _.tensors[i].name;
        }
        return keys;
    }
}

/// Result of `SafeTensors.readMetadata`.
pub struct MetadataReadResult {
    pub header_len: usize,
    pub metadata: Metadata,
}

fn sortParsedByOffsets(tensors: []ParsedTensor) {
    // Insertion sort (stable, zero extra allocations, fast for typical header sizes).
    let i: usize = 1;
    while (i < tensors.len) {
        const key = tensors[i];
        let j: usize = i;
        while (j > 0) {
            const prev = tensors[j - 1];
            const should_swap: bool = (prev.offset_start > key.offset_start) ||
                (prev.offset_start == key.offset_start && prev.offset_end > key.offset_end);
            if (!should_swap) break;
            tensors[j] = prev;
            j -= 1;
        }
        tensors[j] = key;
        i += 1;
    }
}

/// Zero-copy Safetensors archive owning parsed metadata and borrowing the raw file buffer.
pub struct SafeTensors {
    pub metadata: Metadata,
    data: []const u8,

    /// Parse and validate the header of a safetensors buffer, returning `(header_len, metadata)`.
    pub static fn readMetadata(allocator: std.mem.Allocator, buffer: []const u8): SafeTensorError!MetadataReadResult {
        if (buffer.len < N_LEN) {
            return SafeTensorError.HeaderTooSmall;
        }
        const n_u64: u64 = std.mem.readInt(u64, buffer[0..8], .little);
        if (n_u64 > @as(u64, MAX_HEADER_SIZE)) {
            return SafeTensorError.HeaderTooLarge;
        }
        const n: usize = @intCast(n_u64);
        const add_res = @addWithOverflow(n, N_LEN);
        if (add_res[1] != 0) return SafeTensorError.InvalidHeaderLength;
        const stop: usize = add_res[0];
        if (stop > buffer.len) {
            return SafeTensorError.InvalidHeaderLength;
        }

        const header_bytes = buffer[N_LEN..stop];
        const parsed = try parseHeaderJson(allocator, header_bytes);
        let parsed_tensors = parsed.tensors;
        sortParsedByOffsets(parsed_tensors);

        let infos = unsafe { allocator.alloc(TensorInfo, parsed_tensors.len) } catch {
            for (i of 0..parsed_tensors.len) {
                unsafe { allocator.free(parsed_tensors[i].name); }
                unsafe { allocator.free(parsed_tensors[i].shape); }
            }
            unsafe { allocator.free(parsed_tensors); }
            return SafeTensorError.OutOfMemory;
        };
        for (i of 0..parsed_tensors.len) {
            infos[i] = TensorInfo {
                name: parsed_tensors[i].name,
                dtype: parsed_tensors[i].dtype,
                shape: parsed_tensors[i].shape,
                offset_start: parsed_tensors[i].offset_start,
                offset_end: parsed_tensors[i].offset_end,
            };
        }
        unsafe { allocator.free(parsed_tensors); }

        let meta = Metadata {
            allocator: allocator,
            entries: parsed.entries,
            tensors: infos,
        };
        errdefer meta.deinit();

        const buffer_end: usize = try meta.validate();
        if (buffer_end + N_LEN + n != buffer.len) {
            return SafeTensorError.MetadataIncompleteBuffer;
        }

        return MetadataReadResult {
            header_len: n,
            metadata: meta,
        };
    }

    /// Deserialize a safetensors buffer with zero tensor data copies.
    pub static fn deserialize(allocator: std.mem.Allocator, buffer: []const u8): SafeTensorError!SafeTensors {
        const res = try SafeTensors.readMetadata(allocator, buffer);
        return SafeTensors {
            metadata: res.metadata,
            data: buffer[(N_LEN + res.header_len)..buffer.len],
        };
    }

    pub fn deinit(*_) {
        _.metadata.deinit();
    }

    /// Retrieve a zero-copy `TensorView` by tensor name.
    pub fn tensor(tensor_name: []const u8): SafeTensorError!TensorView {
        if (info := _.metadata.info(tensor_name)) {
            return TensorView {
                dtype: info.dtype,
                shape: info.shape,
                data: _.data[info.offset_start..info.offset_end],
            };
        }
        return SafeTensorError.TensorNotFound;
    }

    /// Return the number of tensors stored in this archive.
    pub fn len(): usize {
        return _.metadata.tensors.len;
    }

    /// Return whether this archive contains zero tensors.
    pub fn isEmpty(): bool {
        return _.metadata.tensors.len == 0;
    }

    /// Return all tensor names in offset order.
    pub fn names(allocator: std.mem.Allocator): ![][]const u8 {
        return _.metadata.offsetKeys(allocator);
    }

    /// Return all `(name, TensorView)` pairs in offset order.
    pub fn tensors(allocator: std.mem.Allocator): ![]NamedTensor {
        let out = try unsafe { allocator.alloc(NamedTensor, _.metadata.tensors.len) };
        for (i of 0.._.metadata.tensors.len) {
            const info = _.metadata.tensors[i];
            out[i] = NamedTensor {
                name: info.name,
                view: TensorView {
                    dtype: info.dtype,
                    shape: info.shape,
                    data: _.data[info.offset_start..info.offset_end],
                },
            };
        }
        return out;
    }
}

fn compareNamedTensors(a: NamedTensor, b: NamedTensor): bool {
    const ra: u8 = dtypeAlignmentRank(a.view.dtype);
    const rb: u8 = dtypeAlignmentRank(b.view.dtype);
    if (ra != rb) {
        // Descending alignment rank
        return ra > rb;
    }
    return std.mem.order(u8, a.name, b.name) == .lt;
}

fn sortNamedTensors(items: []NamedTensor) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && compareNamedTensors(key, items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Serialize a slice of `NamedTensor`s and optional `__metadata__` entries into an owned byte buffer.
pub fn serialize(
    allocator: std.mem.Allocator,
    input_tensors: []const NamedTensor,
    meta_entries: []const MetadataEntry,
): SafeTensorError![]u8 {
    let sorted = unsafe { allocator.alloc(NamedTensor, input_tensors.len) } catch return SafeTensorError.OutOfMemory;
    defer { unsafe { allocator.free(sorted); } }
    @memcpy(sorted, input_tensors);
    sortNamedTensors(sorted);

    let parsed = unsafe { allocator.alloc(HeaderTensorRef, sorted.len) } catch return SafeTensorError.OutOfMemory;
    defer { unsafe { allocator.free(parsed); } }

    let offset: usize = 0;
    for (i of 0..sorted.len) {
        const nt = sorted[i];
        // Validate view consistency
        * = try TensorView.new(nt.view.dtype, nt.view.shape, nt.view.data);
        const n: usize = nt.view.data.len;
        parsed[i] = HeaderTensorRef {
            name: nt.name,
            dtype: nt.view.dtype,
            shape: nt.view.shape,
            offset_start: offset,
            offset_end: offset + n,
        };
        offset += n;
    }

    const header_bytes = try serializeHeaderJson(allocator, meta_entries, parsed);
    defer { unsafe { allocator.free(header_bytes); } }

    if (header_bytes.len > MAX_HEADER_SIZE) {
        return SafeTensorError.HeaderTooLarge;
    }

    const total_size: usize = N_LEN + header_bytes.len + offset;
    let out = unsafe { allocator.alloc(u8, total_size) } catch return SafeTensorError.OutOfMemory;
    errdefer { unsafe { allocator.free(out); } }

    std.mem.writeInt(u64, out[0..8], @as(u64, header_bytes.len), .little);
    @memcpy(out[N_LEN..(N_LEN + header_bytes.len)], header_bytes);

    let cursor: usize = N_LEN + header_bytes.len;
    for (i of 0..sorted.len) {
        const d = sorted[i].view.data;
        @memcpy(out[cursor..(cursor + d.len)], d);
        cursor += d.len;
    }
    return out;
}

/// Serialize tensors directly to a file path.
pub fn serializeToFile(
    allocator: std.mem.Allocator,
    input_tensors: []const NamedTensor,
    meta_entries: []const MetadataEntry,
    path: []const u8,
): SafeTensorError!void {
    const bytes = try serialize(allocator, input_tensors, meta_entries);
    defer { unsafe { allocator.free(bytes); } }

    let file = std.fs.cwd().createFile(path, .{}) catch return SafeTensorError.IoError;
    defer file.close();
    file.writeAll(bytes) catch return SafeTensorError.IoError;
}
