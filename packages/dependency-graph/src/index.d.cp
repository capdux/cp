// Type definitions for CP

export class DepGraphOptions {
    circular: bool,
}

export class DfsFrame {
    node: &[]u8,
    processed: bool,
}

export fn findIndex(list: &[]&[]u8, target: &[]u8): usize?;
export fn removeFromList(list: &mut std.ArrayListUnmanaged([]const u8), target: &[]u8);
export fn formatCycleError(allocator: std.mem.Allocator, cycle_path: &[]&[]u8): ![]u8;
export class DepGraph {
    allocator: std.mem.Allocator,
    nodes: std.StringArrayHashMapUnmanaged([]const u8),
    outgoing_edges: std.StringArrayHashMapUnmanaged(std.ArrayListUnmanaged([]const u8)),
    incoming_edges: std.StringArrayHashMapUnmanaged(std.ArrayListUnmanaged([]const u8)),
    circular: bool,
    last_cycle_path: std.ArrayListUnmanaged([]const u8),
    fn init(allocator: std.mem.Allocator, opts: DepGraphOptions): DepGraph;
    fn deinit(_: auto);
    fn size(): usize;
    fn addNode(_: auto, node: &[]u8): !void;
    fn addNodeWithData(_: auto, node: &[]u8, data: &[]u8): !void;
    fn removeNode(_: auto, node: &[]u8);
    fn hasNode(node: &[]u8): bool;
    fn getNodeData(node: &[]u8): !&[]u8;
    fn setNodeData(_: auto, node: &[]u8, data: &[]u8): !void;
    fn addDependency(_: auto, from_node: &[]u8, to_node: &[]u8): !bool;
    fn removeDependency(_: auto, from_node: &[]u8, to_node: &[]u8);
    fn clone(): !DepGraph;
    fn directDependenciesOf(node: &[]u8): ![]&[]u8;
    fn directDependantsOf(node: &[]u8): ![]&[]u8;
    fn directDependentsOf(node: &[]u8): ![]&[]u8;
    fn cyclePath(): &[]&[]u8;
    fn runDfs(_: auto, edges_map: &std.StringArrayHashMapUnmanaged(std.ArrayListUnmanaged([]const u8)), start: &[]u8, leaves_only: bool, visited: &mut std.StringHashMapUnmanaged(void), result: &mut std.ArrayListUnmanaged([]const u8)): !void;
    fn dependenciesOf(_: auto, node: &[]u8, leaves_only: bool): ![]&[]u8;
    fn dependantsOf(_: auto, node: &[]u8, leaves_only: bool): ![]&[]u8;
    fn dependentsOf(_: auto, node: &[]u8, leaves_only: bool): ![]&[]u8;
    fn overallOrder(_: auto, leaves_only: bool): ![]&[]u8;
    fn entryNodes(): ![]&[]u8;
}

