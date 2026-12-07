// Source: crates.io/safetensors@0.8.0 (https://github.com/huggingface/safetensors, Apache-2.0) | Upstream LOC: 1412 -> CP LOC: 1372 (97.2%)
//
// Fast, safe, zero-copy tensor serialization format and lazy tensor slicing.
// Ported 1:1 from Rust `safetensors` 0.8.0.

export {
    MAX_HEADER_SIZE,
    N_LEN,
    SafeTensorError,
    Dtype,
    dtypeBitsize,
    dtypeSize,
    dtypeName,
    parseDtype,
    dtypeAlignmentRank,
} from "./dtype.cp";

export {
    InvalidSlice,
    SliceBoundKind,
    SliceBound,
    TensorIndexerKind,
    TensorIndexer,
    ByteRange,
    SliceResult,
    sliceByteRanges,
    SliceIterator,
} from "./slice.cp";

export {
    MetadataEntry,
    TensorInfo,
    Metadata,
    TensorView,
    NamedTensor,
    MetadataReadResult,
    SafeTensors,
    serialize,
    serializeToFile,
} from "./tensor.cp";
