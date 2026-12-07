// Type definitions for CP

export class Edge {
    from: &[]u8,
    to: &[]u8,
}

export fn toposort(allocator: std.mem.Allocator, edges: &[]Edge): []&[]u8 ! ToposortError;
export fn array(allocator: std.mem.Allocator, nodes: &[]&[]u8, edges: &[]Edge): []&[]u8 ! ToposortError;
export fn visit(node: &[]u8, idx: usize, cursor: &mut usize, sorted: []&[]u8, visited: []bool, nodes_hash: &std.StringHashMap(usize), outgoing_edges: &std.StringHashMap(std.ArrayList([]const u8)), predecessors: &mut std.StringHashMap(void)): void ! ToposortError;
export fn uniqueNodes(allocator: std.mem.Allocator, edges: &[]Edge): !&[]&[]u8;
