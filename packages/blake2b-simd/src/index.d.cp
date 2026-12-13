// Type definitions for CP

export fn rotr64(x: u64, shift: u6): u64;
export fn readLeU64(bytes: &[]u8, offset: usize): u64;
export fn writeLeU64(dest: []u8, offset: usize, val: u64);
export fn stateWordsToBytes(state_words: &[8]u64): [OUTBYTES]u8;
export fn constantTimeEq(a: &[]u8, b: &[]u8): bool;
export fn copyBytes(dst: []u8, src: &[]u8);
export class HexString {
    buf: [2 * OUTBYTES]u8,
    len_bytes: usize,
    fn fromBytes(bytes: &[]u8): HexString;
    fn asStr(): &[]u8;
    fn len(): usize;
    fn eqStr(other: &[]u8): bool;
}

export enum Platform {
    Portable,
    SSE41,
    AVX2
}

export enum Finalize {
    Yes,
    No
}

export fn finalizeYes(f: Finalize): bool;
export enum LastNode {
    Yes,
    No
}

export fn lastNodeYes(ln: LastNode): bool;
export enum Stride {
    Serial,
    Parallel
}

export fn stridePaddedBlockbytes(s: Stride): usize;
export class Job {
    input: &[]u8,
    words: &mut [8]u64,
    count: u128,
    last_node: LastNode,
    fn init(input: &[]u8, words: &mut [8]u64, count: u128, last_node: LastNode): Job;
}

export fn countLow(count: u128): u64;
export fn countHigh(count: u128): u64;
export fn assembleCount(low: u64, high: u64): u128;
export fn flagWord(flag: bool): u64;
export class FinalBlockResult {
    block: [BLOCKBYTES]u8,
    block_len: usize,
    should_finalize: bool,
}

export fn finalBlock(input: &[]u8, offset: usize, stride: Stride): FinalBlockResult;
export fn wrappingAddCount(a: u128, b: u128): u128;
export fn saturatingSub(a: usize, b: usize): usize;
export fn minUsize(a: usize, b: usize): usize;
export fn g(v: &mut [16]u64, a: usize, b: usize, c: usize, d: usize, x: u64, y: u64);
export fn round(r: usize, m: &[16]u64, v: &mut [16]u64);
export fn compressBlock(block: &[BLOCKBYTES]u8, words: &mut [8]u64, count: u128, last_block: u64, last_node: u64);
export fn compress1Loop(input: &[]u8, words: &mut [8]u64, initial_count: u128, last_node: LastNode, finalize: Finalize, stride: Stride);
export class Vec2 {
    lane: [2]u64,
    fn set1(x: u64): Vec2;
    fn set2(a: u64, b: u64): Vec2;
    fn load(a: u64, b: u64): Vec2;
    fn add(other: Vec2): Vec2;
    fn bitXor(other: Vec2): Vec2;
    fn bitAnd(other: Vec2): Vec2;
    fn negateAnd(other: Vec2): Vec2;
    fn eqMask(other: Vec2): Vec2;
    fn rot32(): Vec2;
    fn rot24(): Vec2;
    fn rot16(): Vec2;
    fn rot63(): Vec2;
}

export fn round2(v: &mut [16]Vec2, m: &[16]Vec2, r: usize);
export fn compress2Transposed(h_vecs: &mut [8]Vec2, m_vecs: &[16]Vec2, counts_lo: Vec2, counts_hi: Vec2, last_block: Vec2, last_node: Vec2);
export fn transposeStateVecs(jobs: &[DEGREE]Job): [8]Vec2;
export fn untransposeStateVecs(h_vecs: &[8]Vec2, jobs: &mut [DEGREE]Job);
export fn transposeMsgVecs(b0: &[BLOCKBYTES]u8, b1: &[BLOCKBYTES]u8): [16]Vec2;
export fn loadCounts(jobs: &[DEGREE]Job): [2]Vec2;
export fn storeCounts(jobs: &mut [DEGREE]Job, low: Vec2, high: Vec2);
export fn addToCounts(lo: &mut Vec2, hi: &mut Vec2, delta: Vec2);
export fn flagsVec(f0: bool, f1: bool): Vec2;
export fn compress2Loop(jobs: &mut [DEGREE]Job, finalize: Finalize, stride: Stride);
export class Vec4 {
    lane: [4]u64,
    fn set1(x: u64): Vec4;
    fn set4(a: u64, b: u64, c: u64, d: u64): Vec4;
    fn add(other: Vec4): Vec4;
    fn bitXor(other: Vec4): Vec4;
    fn bitAnd(other: Vec4): Vec4;
    fn negateAnd(other: Vec4): Vec4;
    fn eqMask(other: Vec4): Vec4;
    fn rot32(): Vec4;
    fn rot24(): Vec4;
    fn rot16(): Vec4;
    fn rot63(): Vec4;
    fn permute4(k0: usize, k1: usize, k2: usize, k3: usize): Vec4;
}

export fn g1(a: &mut Vec4, b: &mut Vec4, c: &mut Vec4, d: &mut Vec4, m: Vec4);
export fn g2(a: &mut Vec4, b: &mut Vec4, c: &mut Vec4, d: &mut Vec4, m: Vec4);
export fn diagonalize(b: &mut Vec4, c: &mut Vec4, d: &mut Vec4);
export fn undiagonalize(b: &mut Vec4, c: &mut Vec4, d: &mut Vec4);
export fn compressBlockAvx2(block: &[BLOCKBYTES]u8, words: &mut [8]u64, count: u128, last_block: u64, last_node: u64);
export fn compress1Loop(input: &[]u8, words: &mut [8]u64, initial_count: u128, last_node: LastNode, finalize: Finalize, stride: Stride);
export fn round4(v: &mut [16]Vec4, m: &[16]Vec4, r: usize);
export fn compress4Transposed(h_vecs: &mut [8]Vec4, m_vecs: &[16]Vec4, counts_lo: Vec4, counts_hi: Vec4, last_block: Vec4, last_node: Vec4);
export fn transposeVecs(a: Vec4, b: Vec4, c: Vec4, d: Vec4): [4]Vec4;
export fn transposeStateVecs(jobs: &[DEGREE]Job): [8]Vec4;
export fn untransposeStateVecs(h_vecs: &[8]Vec4, jobs: &mut [DEGREE]Job);
export fn transposeMsgVecs(b0: &[BLOCKBYTES]u8, b1: &[BLOCKBYTES]u8, b2: &[BLOCKBYTES]u8, b3: &[BLOCKBYTES]u8): [16]Vec4;
export fn loadCounts(jobs: &[DEGREE]Job): [2]Vec4;
export fn storeCounts(jobs: &mut [DEGREE]Job, low: Vec4, high: Vec4);
export fn addToCounts(lo: &mut Vec4, hi: &mut Vec4, delta: Vec4);
export fn flagsVec(f0: bool, f1: bool, f2: bool, f3: bool): Vec4;
export fn compress4Loop(jobs: &mut [DEGREE]Job, finalize: Finalize, stride: Stride);
export class Implementation {
    platform: Platform,
    fn detect(): Implementation;
    fn portable(): Implementation;
    fn sse41IfSupported(): Implementation?;
    fn avx2IfSupported(): Implementation?;
    fn degree(): usize;
    fn compress1Loop(input: &[]u8, words: &mut [8]u64, count: u128, last_node: LastNode, finalize: Finalize, stride: Stride);
    fn compress2Loop(jobs: &mut [2]Job, finalize: Finalize, stride: Stride);
    fn compress4Loop(jobs: &mut [4]Job, finalize: Finalize, stride: Stride);
}

export fn compressMany(jobs: []Job, imp: Implementation, finalize: Finalize, stride: Stride);
export class Hash {
    bytes: [OUTBYTES]u8,
    len_bytes: u8,
    fn fromArray(raw: [OUTBYTES]u8): Hash;
    fn fromRaw(raw: [OUTBYTES]u8, length: u8): Hash;
    fn asBytes(): &[]u8;
    fn asArray(): [OUTBYTES]u8;
    fn len(): usize;
    fn toHex(): HexString;
    fn eq(other: Hash): bool;
    fn eqBytes(other: &[]u8): bool;
    fn toDebugString(alloc: std.mem.Allocator): ![]u8;
}

export class Params {
    hash_length_val: u8,
    key_length_val: u8,
    key_block: [BLOCKBYTES]u8,
    salt_bytes: [SALTBYTES]u8,
    personal_bytes: [PERSONALBYTES]u8,
    fanout_val: u8,
    max_depth_val: u8,
    max_leaf_length_val: u32,
    node_offset_val: u64,
    node_depth_val: u8,
    inner_hash_length_val: u8,
    last_node_val: LastNode,
    implementation: Implementation,
    fn init(): Params;
    fn defaultParams(): Params;
    fn toWords(): [8]u64;
    fn hash(input: &[]u8): Hash;
    fn toState(): State;
    fn hashLength(_: auto, length: usize): &mut Params;
    fn key(_: auto, key_slice: &[]u8): &mut Params;
    fn salt(_: auto, salt_slice: &[]u8): &mut Params;
    fn personal(_: auto, personalization: &[]u8): &mut Params;
    fn fanout(_: auto, val: u8): &mut Params;
    fn maxDepth(_: auto, depth: u8): &mut Params;
    fn maxLeafLength(_: auto, length: u32): &mut Params;
    fn nodeOffset(_: auto, offset: u64): &mut Params;
    fn nodeDepth(_: auto, depth: u8): &mut Params;
    fn innerHashLength(_: auto, length: usize): &mut Params;
    fn lastNode(_: auto, flag: bool): &mut Params;
    fn forcePortable(_: auto): &mut Params;
    fn forceSse41(_: auto): &mut Params;
    fn forceAvx2(_: auto): &mut Params;
    fn toDebugString(alloc: std.mem.Allocator): ![]u8;
}

export class State {
    words: [8]u64,
    count_val: u128,
    buf: [BLOCKBYTES]u8,
    buflen: u8,
    last_node: LastNode,
    hash_length: u8,
    implementation: Implementation,
    is_keyed: bool,
    fn init(): State;
    fn defaultState(): State;
    fn withParams(params: &Params): State;
    fn fillBuf(_: auto, input: &mut &[]u8);
    fn compressBufferIfPossible(_: auto, input: &mut &[]u8);
    fn update(_: auto, raw_input: &[]u8): &mut State;
    fn finalize(): Hash;
    fn setLastNode(_: auto, flag: bool): &mut State;
    fn count(): u128;
    fn write(_: auto, data: &[]u8): usize;
    fn flush(_: auto);
    fn toDebugString(alloc: std.mem.Allocator): ![]u8;
}

export fn blake2b(input: &[]u8): Hash;
export fn degree(): usize;
export class UpdatePair {
    state: &mut State,
    input: &[]u8,
    fn init(state: &mut State, input: &[]u8): UpdatePair;
}

export fn updateMany(alloc: std.mem.Allocator, pairs: []UpdatePair): !usize;
export class HashManyJob {
    words: [8]u64,
    count: u128,
    last_node: LastNode,
    hash_length: u8,
    input: &[]u8,
    finished: bool,
    implementation: Implementation,
    fn init(params: &Params, input: &[]u8): HashManyJob;
    fn toHash(): Hash;
    fn toDebugString(alloc: std.mem.Allocator): ![]u8;
}

export fn hashMany(alloc: std.mem.Allocator, hash_many_jobs: []HashManyJob): !usize;
export class Blake2bpWords {
    leaf_words: [4][8]u64,
    root_words: [8]u64,
}

export class Blake2bpParams {
    hash_length_val: u8,
    key_length_val: u8,
    key_bytes: [KEYBYTES]u8,
    implementation: Implementation,
    fn init(): Blake2bpParams;
    fn defaultParams(): Blake2bpParams;
    fn toWords(): Blake2bpWords;
    fn hash(input: &[]u8): Hash;
    fn toState(): Blake2bpState;
    fn hashLength(_: auto, length: usize): &mut Blake2bpParams;
    fn key(_: auto, key_slice: &[]u8): &mut Blake2bpParams;
    fn forcePortable(_: auto): &mut Blake2bpParams;
    fn toDebugString(alloc: std.mem.Allocator): ![]u8;
}

export class Blake2bpState {
    leaf_words: [4][8]u64,
    root_words: [8]u64,
    buf: [BLAKE2BP_BUF_LEN]u8,
    buf_len: u16,
    count_val: u128,
    hash_length: u8,
    implementation: Implementation,
    is_keyed: bool,
    fn init(): Blake2bpState;
    fn defaultState(): Blake2bpState;
    fn withParams(params: &Blake2bpParams): Blake2bpState;
    fn fillBuf(_: auto, input: &mut &[]u8);
    fn compressToLeaves(leaves: &mut [4][8]u64, input: &[]u8, cnt: &mut u128, imp: Implementation);
    fn update(_: auto, raw_input: &[]u8): &mut Blake2bpState;
    fn finalize(): Hash;
    fn count(): u128;
    fn write(_: auto, data: &[]u8): usize;
    fn flush(_: auto);
    fn toDebugString(alloc: std.mem.Allocator): ![]u8;
}

export fn blake2bp(input: &[]u8): Hash;
export fn forcePortable(params: &mut Params);
export fn forceSse41(params: &mut Params);
export fn forceAvx2(params: &mut Params);
export fn forcePortableBlake2bp(params: &mut Blake2bpParams);
export fn forceSse41Blake2bp(params: &mut Blake2bpParams);
export fn forceAvx2Blake2bp(params: &mut Blake2bpParams);
export fn paintTestInput(buf: []u8);
export fn blake2b256(input: &[]u8): Hash;
export fn blake2b384(input: &[]u8): Hash;
export fn blake2b512(input: &[]u8): Hash;
export fn blake2bWithLength(input: &[]u8, out_len: usize): Hash;
export fn blake2bKeyed(key: &[]u8, input: &[]u8, out_len: usize): Hash;
export fn blake2bFull(input: &[]u8, key: &[]u8, salt: &[]u8, personal: &[]u8, out_len: usize): Hash;
export fn blake2bpKeyed(key: &[]u8, input: &[]u8, out_len: usize): Hash;
export fn blake2bpWithLength(input: &[]u8, out_len: usize): Hash;
export fn blake2bpReference(input: &[]u8, key: &[]u8, out_len: usize): Hash;
export fn verifyBackendsMatch(input: &[]u8): bool;
export fn verifyBlake2bpMatchesReference(input: &[]u8, key: &[]u8, out_len: usize): bool;
