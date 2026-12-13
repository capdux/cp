// Type definitions for CP

export error GpuAllocError { OutOfMemory, FailedToMap, NoCompatibleMemoryTypeFound, InvalidAllocationCreateDesc, InvalidAllocatorCreateDesc, Internal, BarrierLayoutNeedsDevice10, CastableFormatsRequiresEnhancedBarriers, CastableFormatsRequiresAtLeastDevice12, AllocationNotFound, DoubleFree, InvalidAlignment, SizeExceedsCapacity }

export enum AllocationErrorKind {
    OutOfMemory,
    FailedToMap,
    NoCompatibleMemoryTypeFound,
    InvalidAllocationCreateDesc,
    InvalidAllocatorCreateDesc,
    Internal,
    BarrierLayoutNeedsDevice10,
    CastableFormatsRequiresEnhancedBarriers,
    CastableFormatsRequiresAtLeastDevice12,
    AllocationNotFound,
    DoubleFree,
    InvalidAlignment,
    SizeExceedsCapacity
}

export enum MemoryLocation {
    Unknown,
    GpuOnly,
    CpuToGpu,
    GpuToCpu
}

export enum AllocationType {
    Free,
    Linear,
    NonLinear
}

export class AllocatorDebugSettings {
    log_memory_information: bool,
    log_leaks_on_shutdown: bool,
    store_stack_traces: bool,
    log_allocations: bool,
    log_frees: bool,
    log_stack_traces: bool,
    fn default(): AllocatorDebugSettings;
    fn verbose(): AllocatorDebugSettings;
    fn silent(): AllocatorDebugSettings;
}

export class AllocationSizes {
    min_device_memblock_size: u64,
    max_device_memblock_size: u64,
    min_host_memblock_size: u64,
    max_host_memblock_size: u64,
    fn default(): AllocationSizes;
    fn new(device_memblock_size: u64, host_memblock_size: u64): AllocationSizes;
    fn withMaxDeviceMemblockSize(size: u64): AllocationSizes;
    fn withMaxHostMemblockSize(size: u64): AllocationSizes;
    fn nextBlockSize(is_host: bool, existing_block_count: usize): u64;
}

export class AllocationReport {
    name: string,
    offset: u64,
    size: u64,
    allocation_type: AllocationType,
    chunk_id: u64,
}

export class MemoryBlockReport {
    block_index: usize,
    memory_type_index: usize,
    size: u64,
    allocated: u64,
    is_dedicated: bool,
    is_host_visible: bool,
    allocation_count: usize,
    free_chunk_count: usize,
    largest_free_chunk: u64,
}

export class AllocatorReport {
    total_allocated_bytes: u64,
    total_reserved_bytes: u64,
    live_allocation_count: usize,
    block_count: usize,
    dedicated_block_count: usize,
    allocations: std.ArrayListUnmanaged(AllocationReport),
    blocks: std.ArrayListUnmanaged(MemoryBlockReport),
    fn empty(): AllocatorReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn utilizationRatio(): f64;
    fn freeBytes(): u64;
}

export class SubAllocationResult {
    offset: u64,
    chunk_id: u64,
    aligned_size: u64,
}

export fn isPowerOfTwo(v: u64): bool;
export fn alignDown(val: u64, alignment: u64): u64;
export fn alignUp(val: u64, alignment: u64): u64;
export fn isOnSamePage(offset_a: u64, size_a: u64, offset_b: u64, page_size: u64): bool;
export fn hasGranularityConflict(type0: AllocationType, type1: AllocationType): bool;
export fn formatByteSize(allocator: std.mem.Allocator, bytes: u64): ![]u8;
export class DedicatedBlockAllocator {
    size: u64,
    allocated: u64,
    name: string,
    allocation_type: AllocationType,
    is_live: bool,
    fn new(size: u64): DedicatedBlockAllocator;
    fn allocate(_: auto, size: u64, alignment: u64, allocation_type: AllocationType, name: string): SubAllocationResult ! GpuAllocError;
    fn free(_: auto, chunk_id: u64): void ! GpuAllocError;
    fn renameAllocation(_: auto, chunk_id: u64, name: string): void ! GpuAllocError;
    fn isEmpty(): bool;
    fn totalSize(): u64;
    fn allocatedBytes(): u64;
    fn freeBytes(): u64;
    fn supportsGeneralAllocations(): bool;
    fn getReport(): AllocationReport?;
    fn leakCount(): usize;
}

export class MemoryChunk {
    chunk_id: u64,
    size: u64,
    offset: u64,
    allocation_type: AllocationType,
    name: string,
    prev: u64,
    next: u64,
    alive: bool,
    fn isFree(): bool;
    fn endOffset(): u64;
}

export class FreeListStats {
    total_size: u64,
    allocated_bytes: u64,
    free_bytes: u64,
    live_allocation_count: usize,
    free_chunk_count: usize,
    largest_free_chunk: u64,
    fragmentation_ratio: f64,
}

export class FreeListAllocator {
    size: u64,
    allocated: u64,
    chunk_id_counter: u64,
    head_chunk_id: u64,
    chunks: std.AutoHashMapUnmanaged(u64, MemoryChunk),
    free_chunks: std.ArrayListUnmanaged(u64),
    fn init(allocator: std.mem.Allocator, size: u64): !FreeListAllocator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn nextChunkId(_: auto): u64 ! GpuAllocError;
    fn removeFromFreeList(_: auto, chunk_id: u64);
    fn mergeFreeChunks(_: auto, left_id: u64, right_id: u64): void ! GpuAllocError;
    fn computeAlignedOffset(chunk: MemoryChunk, size: u64, alignment: u64, granularity: u64, allocation_type: AllocationType): u64?;
    fn allocate(_: auto, allocator: std.mem.Allocator, size: u64, alignment: u64, allocation_type: AllocationType, granularity: u64, name: string): !SubAllocationResult;
    fn free(_: auto, allocator: std.mem.Allocator, chunk_id: u64): !void;
    fn renameAllocation(_: auto, chunk_id: u64, name: string): void ! GpuAllocError;
    fn isEmpty(): bool;
    fn totalSize(): u64;
    fn allocatedBytes(): u64;
    fn freeBytes(): u64;
    fn supportsGeneralAllocations(): bool;
    fn stats(): FreeListStats;
    fn collectReports(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(AllocationReport)): !void;
    fn collectAllChunks(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(MemoryChunk)): !void;
}

export class VkMemoryType {
    property_flags: u32,
    heap_index: u32,
    fn hasFlags(flags: u32): bool;
    fn isDeviceLocal(): bool;
    fn isHostVisible(): bool;
    fn isHostCoherent(): bool;
    fn isHostCached(): bool;
}

export class VkMemoryHeap {
    size: u64,
    flags: u32,
    fn isDeviceLocal(): bool;
}

export class VkPhysicalDeviceMemoryProperties {
    memory_type_count: usize,
    memory_types: [32]VkMemoryType,
    memory_heap_count: usize,
    memory_heaps: [16]VkMemoryHeap,
    buffer_image_granularity: u64,
    fn empty(): VkPhysicalDeviceMemoryProperties;
    fn discreteGpuPreset(): VkPhysicalDeviceMemoryProperties;
    fn integratedGpuPreset(): VkPhysicalDeviceMemoryProperties;
    fn addHeap(_: auto, size: u64, flags: u32): usize;
    fn addMemoryType(_: auto, property_flags: u32, heap_index: u32): usize;
}

export class VkMemoryRequirements {
    size: u64,
    alignment: u64,
    memory_type_bits: u32,
    fn new(size: u64, alignment: u64, memory_type_bits: u32): VkMemoryRequirements;
    fn allowsMemoryType(type_index: usize): bool;
}

export enum VkAllocationScheme {
    DedicatedBuffer,
    DedicatedImage,
    GpuAllocatorManaged
}

export class VkAllocationCreateDesc {
    name: string,
    requirements: VkMemoryRequirements,
    location: MemoryLocation,
    linear: bool,
    allocation_scheme: VkAllocationScheme,
    resource_handle: u64,
    fn managed(name: string, requirements: VkMemoryRequirements, location: MemoryLocation, linear: bool): VkAllocationCreateDesc;
    fn dedicatedBuffer(name: string, requirements: VkMemoryRequirements, location: MemoryLocation, buffer_handle: u64): VkAllocationCreateDesc;
    fn dedicatedImage(name: string, requirements: VkMemoryRequirements, location: MemoryLocation, image_handle: u64): VkAllocationCreateDesc;
}

export class VkAllocatorCreateDesc {
    memory_properties: VkPhysicalDeviceMemoryProperties,
    debug_settings: AllocatorDebugSettings,
    buffer_device_address: bool,
    allocation_sizes: AllocationSizes,
    simulate_host_mapping: bool,
    fn default(): VkAllocatorCreateDesc;
}

export class VkAllocation {
    chunk_id: u64,
    offset: u64,
    size: u64,
    memory_block_index: usize,
    memory_type_index: usize,
    device_memory_handle: u64,
    memory_properties: u32,
    name: string,
    dedicated_allocation: bool,
    mapped_base: ([]u8)?,
    fn empty(): VkAllocation;
    fn isNull(): bool;
    fn isDedicated(): bool;
    fn isHostVisible(): bool;
    fn mappedSlice(): ([]u8)?;
    fn endOffset(): u64;
}

export class VkMemoryBlock {
    device_memory_handle: u64,
    size: u64,
    memory_type_index: usize,
    is_dedicated: bool,
    is_host_visible: bool,
    alive: bool,
    mapped_memory: ([]u8)?,
    dedicated: DedicatedBlockAllocator,
    free_list: FreeListAllocator,
    fn initDedicated(allocator: std.mem.Allocator, handle: u64, size: u64, memory_type_index: usize, is_host_visible: bool, simulate_host_mapping: bool): !VkMemoryBlock;
    fn initPooled(allocator: std.mem.Allocator, handle: u64, size: u64, memory_type_index: usize, is_host_visible: bool, simulate_host_mapping: bool): !VkMemoryBlock;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn allocatedBytes(): u64;
    fn isEmpty(): bool;
}

export class VkMemoryTypePool {
    memory_type_index: usize,
    memory_properties: u32,
    heap_index: usize,
    mappable: bool,
    active_general_blocks: usize,
    blocks: std.ArrayListUnmanaged(VkMemoryBlock),
    fn new(memory_type_index: usize, memory_properties: u32, heap_index: usize): VkMemoryTypePool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalReserved(): u64;
    fn totalAllocated(): u64;
}

export class VkAllocator {
    memory_properties: VkPhysicalDeviceMemoryProperties,
    debug_settings: AllocatorDebugSettings,
    buffer_device_address: bool,
    allocation_sizes: AllocationSizes,
    simulate_host_mapping: bool,
    next_device_memory_handle: u64,
    pools: std.ArrayListUnmanaged(VkMemoryTypePool),
    fn init(allocator: std.mem.Allocator, desc: VkAllocatorCreateDesc): !VkAllocator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn findMemoryTypeIndex(location: MemoryLocation, memory_type_bits: u32): usize?;
    fn allocDeviceHandle(_: auto): u64;
    fn allocate(_: auto, allocator: std.mem.Allocator, desc: VkAllocationCreateDesc): !VkAllocation;
    fn free(_: auto, allocator: std.mem.Allocator, allocation: VkAllocation): !void;
    fn renameAllocation(_: auto, allocation: &mut VkAllocation, name: string): void ! GpuAllocError;
    fn capacity(): u64;
    fn totalAllocated(): u64;
    fn reportMemoryLeaks(): usize;
    fn generateReport(allocator: std.mem.Allocator): !AllocatorReport;
}

export enum ResourceCategory {
    Buffer,
    RtvDsvTexture,
    OtherTexture
}

export enum D3D12HeapTier {
    Tier1,
    Tier2
}

export enum D3D12HeapType {
    Default,
    Upload,
    Readback,
    Custom
}

export enum ID3D12DeviceVersion {
    Device,
    Device4,
    Device8,
    Device10,
    Device12
}

export class D3D12AllocationCreateDesc {
    name: string,
    location: MemoryLocation,
    size: u64,
    alignment: u64,
    resource_category: ResourceCategory,
    committed: bool,
    fn buffer(name: string, size: u64, location: MemoryLocation): D3D12AllocationCreateDesc;
    fn texture(name: string, size: u64, alignment: u64, is_rtv_dsv: bool): D3D12AllocationCreateDesc;
}

export class D3D12AllocatorCreateDesc {
    device_version: ID3D12DeviceVersion,
    heap_tier: D3D12HeapTier,
    debug_settings: AllocatorDebugSettings,
    allocation_sizes: AllocationSizes,
    fn default(): D3D12AllocatorCreateDesc;
}

export class D3D12CommittedStats {
    num_allocations: usize,
    total_size: u64,
    fn zero(): D3D12CommittedStats;
}

export class D3D12Allocation {
    chunk_id: u64,
    offset: u64,
    size: u64,
    heap_handle: u64,
    pool_index: usize,
    block_index: usize,
    heap_type: D3D12HeapType,
    resource_category: ResourceCategory,
    name: string,
    is_committed: bool,
    fn isNull(): bool;
    fn endOffset(): u64;
}

export class D3D12MemoryBlock {
    heap_handle: u64,
    size: u64,
    pool_index: usize,
    is_dedicated: bool,
    is_host_visible: bool,
    alive: bool,
    dedicated: DedicatedBlockAllocator,
    free_list: FreeListAllocator,
    fn initDedicated(allocator: std.mem.Allocator, handle: u64, size: u64, pool_index: usize, is_host_visible: bool): !D3D12MemoryBlock;
    fn initPooled(allocator: std.mem.Allocator, handle: u64, size: u64, pool_index: usize, is_host_visible: bool): !D3D12MemoryBlock;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn allocatedBytes(): u64;
    fn isEmpty(): bool;
}

export class D3D12MemoryPool {
    pool_index: usize,
    heap_type: D3D12HeapType,
    active_general_blocks: usize,
    blocks: std.ArrayListUnmanaged(D3D12MemoryBlock),
    fn new(pool_index: usize, heap_type: D3D12HeapType): D3D12MemoryPool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalReserved(): u64;
    fn totalAllocated(): u64;
}

export class D3D12Allocator {
    device_version: ID3D12DeviceVersion,
    heap_tier: D3D12HeapTier,
    debug_settings: AllocatorDebugSettings,
    allocation_sizes: AllocationSizes,
    next_heap_handle: u64,
    committed_stats: D3D12CommittedStats,
    pools: std.ArrayListUnmanaged(D3D12MemoryPool),
    fn init(allocator: std.mem.Allocator, desc: D3D12AllocatorCreateDesc): !D3D12Allocator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resolvePoolIndex(heap_type: D3D12HeapType, category: ResourceCategory): usize;
    fn allocHeapHandle(_: auto): u64;
    fn allocate(_: auto, allocator: std.mem.Allocator, desc: D3D12AllocationCreateDesc): !D3D12Allocation;
    fn free(_: auto, allocator: std.mem.Allocator, allocation: D3D12Allocation): !void;
    fn renameAllocation(_: auto, allocation: &mut D3D12Allocation, name: string): void ! GpuAllocError;
    fn capacity(): u64;
    fn totalAllocated(): u64;
    fn generateReport(allocator: std.mem.Allocator): !AllocatorReport;
}

export enum MTLStorageMode {
    Shared,
    Managed,
    Private,
    Memoryless
}

export enum MTLCPUCacheMode {
    DefaultCache,
    WriteCombined
}

export enum MTLHazardTrackingMode {
    Default,
    Untracked,
    Tracked
}

export class MTLSizeAndAlign {
    size: u64,
    alignment: u64,
    fn new(size: u64, alignment: u64): MTLSizeAndAlign;
}

export enum MetalResourceKind {
    Buffer,
    Texture,
    AccelerationStructure
}

export class MetalAllocationCreateDesc {
    name: string,
    location: MemoryLocation,
    storage_mode: MTLStorageMode,
    cpu_cache_mode: MTLCPUCacheMode,
    hazard_tracking: MTLHazardTrackingMode,
    size_and_align: MTLSizeAndAlign,
    kind: MetalResourceKind,
    dedicated: bool,
    fn buffer(name: string, size: u64, location: MemoryLocation): MetalAllocationCreateDesc;
    fn texture(name: string, size_and_align: MTLSizeAndAlign): MetalAllocationCreateDesc;
    fn accelerationStructureWithSize(name: string, size: u64): MetalAllocationCreateDesc;
}

export class MetalAllocatorCreateDesc {
    debug_settings: AllocatorDebugSettings,
    allocation_sizes: AllocationSizes,
    residency_set_enabled: bool,
    fn default(): MetalAllocatorCreateDesc;
}

export class MetalCommittedStats {
    num_allocations: usize,
    total_size: u64,
    fn zero(): MetalCommittedStats;
}

export class MetalAllocation {
    chunk_id: u64,
    offset: u64,
    size: u64,
    heap_handle: u64,
    pool_index: usize,
    block_index: usize,
    storage_mode: MTLStorageMode,
    name: string,
    is_dedicated: bool,
    fn isNull(): bool;
    fn endOffset(): u64;
}

export class MetalMemoryBlock {
    heap_handle: u64,
    size: u64,
    pool_index: usize,
    is_dedicated: bool,
    is_host_visible: bool,
    alive: bool,
    dedicated: DedicatedBlockAllocator,
    free_list: FreeListAllocator,
    fn initDedicated(allocator: std.mem.Allocator, handle: u64, size: u64, pool_index: usize, is_host_visible: bool): !MetalMemoryBlock;
    fn initPooled(allocator: std.mem.Allocator, handle: u64, size: u64, pool_index: usize, is_host_visible: bool): !MetalMemoryBlock;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn allocatedBytes(): u64;
    fn isEmpty(): bool;
}

export class MetalMemoryPool {
    pool_index: usize,
    storage_mode: MTLStorageMode,
    active_general_blocks: usize,
    blocks: std.ArrayListUnmanaged(MetalMemoryBlock),
    fn new(pool_index: usize, storage_mode: MTLStorageMode): MetalMemoryPool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalReserved(): u64;
    fn totalAllocated(): u64;
}

export class MetalAllocator {
    debug_settings: AllocatorDebugSettings,
    allocation_sizes: AllocationSizes,
    residency_set_enabled: bool,
    next_heap_handle: u64,
    committed_stats: MetalCommittedStats,
    pools: std.ArrayListUnmanaged(MetalMemoryPool),
    fn init(allocator: std.mem.Allocator, desc: MetalAllocatorCreateDesc): !MetalAllocator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn allocHeapHandle(_: auto): u64;
    fn allocate(_: auto, allocator: std.mem.Allocator, desc: MetalAllocationCreateDesc): !MetalAllocation;
    fn free(_: auto, allocator: std.mem.Allocator, allocation: MetalAllocation): !void;
    fn capacity(): u64;
    fn totalAllocated(): u64;
    fn generateReport(allocator: std.mem.Allocator): !AllocatorReport;
}

export class Color32 {
    r: u8,
    g: u8,
    b: u8,
    a: u8,
    fn fromRgb(r: u8, g: u8, b: u8): Color32;
    fn fromRgba(r: u8, g: u8, b: u8, a: u8): Color32;
    fn eq(other: Color32): bool;
}

export fn defaultColorFree(): Color32;
export fn defaultColorLinear(): Color32;
export fn defaultColorNonLinear(): Color32;
export class ColorScheme {
    free_color: Color32,
    linear_color: Color32,
    non_linear_color: Color32,
    fn default(): ColorScheme;
    fn colorFor(alloc_type: AllocationType): Color32;
}

export class ChunkBarSegment {
    chunk_id: u64,
    offset: u64,
    size: u64,
    start_ratio: f64,
    width_ratio: f64,
    allocation_type: AllocationType,
    color: Color32,
    name: string,
}

export class MemoryBlockLayout {
    block_index: usize,
    memory_type_index: usize,
    total_size: u64,
    allocated_bytes: u64,
    segments: std.ArrayListUnmanaged(ChunkBarSegment),
    fn empty(block_index: usize, memory_type_index: usize, total_size: u64): MemoryBlockLayout;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn renderAsciiBar(allocator: std.mem.Allocator, cols: usize): ![]u8;
}

export class AllocatorVisualizer {
    color_scheme: ColorScheme,
    bytes_per_row: u64,
    show_backtraces: bool,
    show_empty_blocks: bool,
    fn new(): AllocatorVisualizer;
    fn setColorScheme(_: auto, scheme: ColorScheme);
    fn buildFreeListLayout(allocator: std.mem.Allocator, block_index: usize, memory_type_index: usize, fl: FreeListAllocator): !MemoryBlockLayout;
    fn renderBreakdownText(allocator: std.mem.Allocator, backend_name: string, report: AllocatorReport): ![]u8;
}

export class BlockWindowKey {
    pool_index: usize,
    block_index: usize,
    fn eq(other: BlockWindowKey): bool;
}

export class PoolBreakdownRow {
    pool_index: usize,
    label: string,
    block_count: usize,
    dedicated_count: usize,
    reserved_bytes: u64,
    allocated_bytes: u64,
    utilization_pct: f64,
}

export class VkAllocatorVisualizer {
    base: AllocatorVisualizer,
    selected_blocks: std.ArrayListUnmanaged(BlockWindowKey),
    hide_empty_memory_types: bool,
    fn new(): VkAllocatorVisualizer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setColorScheme(_: auto, scheme: ColorScheme);
    fn toggleBlockSelection(_: auto, allocator: std.mem.Allocator, pool_index: usize, block_index: usize): !void;
    fn collectPoolBreakdown(allocator: std.mem.Allocator, vk_alloc: VkAllocator): !std.ArrayListUnmanaged(PoolBreakdownRow);
    fn renderSummary(allocator: std.mem.Allocator, vk_alloc: VkAllocator): ![]u8;
    fn renderPoolLayouts(allocator: std.mem.Allocator, vk_alloc: VkAllocator, bar_cols: usize): ![]u8;
}

export class D3D12AllocatorVisualizer {
    base: AllocatorVisualizer,
    selected_blocks: std.ArrayListUnmanaged(BlockWindowKey),
    hide_empty_pools: bool,
    fn new(): D3D12AllocatorVisualizer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setColorScheme(_: auto, scheme: ColorScheme);
    fn collectPoolBreakdown(allocator: std.mem.Allocator, d3d_alloc: D3D12Allocator): !std.ArrayListUnmanaged(PoolBreakdownRow);
    fn renderSummary(allocator: std.mem.Allocator, d3d_alloc: D3D12Allocator): ![]u8;
    fn renderPoolLayouts(allocator: std.mem.Allocator, d3d_alloc: D3D12Allocator, bar_cols: usize): ![]u8;
}

export class MetalAllocatorVisualizer {
    base: AllocatorVisualizer,
    selected_blocks: std.ArrayListUnmanaged(BlockWindowKey),
    hide_empty_pools: bool,
    fn new(): MetalAllocatorVisualizer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setColorScheme(_: auto, scheme: ColorScheme);
    fn collectPoolBreakdown(allocator: std.mem.Allocator, mtl_alloc: MetalAllocator): !std.ArrayListUnmanaged(PoolBreakdownRow);
    fn renderSummary(allocator: std.mem.Allocator, mtl_alloc: MetalAllocator): ![]u8;
    fn renderPoolLayouts(allocator: std.mem.Allocator, mtl_alloc: MetalAllocator, bar_cols: usize): ![]u8;
}

export enum AllocationSortKey {
    ByOffsetAsc,
    BySizeDesc,
    BySizeAsc,
    ByChunkIdAsc,
    ByNameAsc
}

export class AllocationFilter {
    min_size: u64,
    max_size: u64,
    filter_type: AllocationType?,
    name_substring: string,
    fn all(): AllocationFilter;
    fn byType(alloc_type: AllocationType): AllocationFilter;
    fn minBytes(min_size: u64): AllocationFilter;
    fn matches(item: AllocationReport): bool;
}

export fn compareAllocationReports(a: AllocationReport, b: AllocationReport, sort_key: AllocationSortKey): bool;
export fn queryAllocationReports(allocator: std.mem.Allocator, report: AllocatorReport, filter: AllocationFilter, sort_key: AllocationSortKey): !std.ArrayListUnmanaged(AllocationReport);
export class ChunkInspectorSummary {
    total_chunks: usize,
    free_chunks: usize,
    linear_chunks: usize,
    non_linear_chunks: usize,
    total_bytes: u64,
    free_bytes: u64,
    linear_bytes: u64,
    non_linear_bytes: u64,
    largest_free_bytes: u64,
    smallest_free_bytes: u64,
    has_adjacent_free_chunks: bool,
    fn externalFragmentation(): f64;
}

export fn inspectChunks(chunks: &[]MemoryChunk): ChunkInspectorSummary;
export fn serializeReportJson(allocator: std.mem.Allocator, report: AllocatorReport): ![]u8;
export fn topLargestAllocations(allocator: std.mem.Allocator, report: AllocatorReport, limit: usize): !std.ArrayListUnmanaged(AllocationReport);
export class TypeByteTotals {
    linear_bytes: u64,
    non_linear_bytes: u64,
    linear_count: usize,
    non_linear_count: usize,
}

export fn summarizeByAllocationType(report: AllocatorReport): TypeByteTotals;
export fn validateNoOverlaps(chunks: &[]MemoryChunk): bool;
export fn isBlockOverThreshold(block: MemoryBlockReport, threshold: f64): bool;
export class DefragMove {
    chunk_id: u64,
    name: string,
    src_offset: u64,
    dst_offset: u64,
    size: u64,
    allocation_type: AllocationType,
    fn bytesShifted(): u64;
}

export class DefragPlan {
    total_block_size: u64,
    live_bytes: u64,
    bytes_to_copy: u64,
    free_tail_before: u64,
    free_tail_after: u64,
    moves: std.ArrayListUnmanaged(DefragMove),
    fn empty(block_size: u64): DefragPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn moveCount(): usize;
    fn reclaimedContiguousBytes(): u64;
    fn needsDefrag(): bool;
}

export class DefragConfig {
    alignment: u64,
    granularity: u64,
    max_bytes_to_copy: u64,
    max_moves: usize,
    fn default(): DefragConfig;
}

export fn planBlockDefragmentation(allocator: std.mem.Allocator, fl: FreeListAllocator, cfg: DefragConfig): !DefragPlan;
export fn estimateCompactionSavings(fl: FreeListAllocator): u64;
