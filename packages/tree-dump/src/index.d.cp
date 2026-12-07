// Type definitions for CP

export class TreeNode {
    label: &[]u8,
    children: &[]TreeNode?,
    fn leaf(label: &[]u8): TreeNode;
    fn branch(label: &[]u8, children: &[]TreeNode?): TreeNode;
    fn toString(a: std.mem.Allocator, tab: &[]u8): ![]u8;
}

export fn pushLine(a: std.mem.Allocator, out: &mut std.ArrayList(u8), tab: &[]u8, pfx: &[]u8, body: &[]u8): !void;
export fn printTree(a: std.mem.Allocator, tab: &[]u8, children: &[]TreeNode?): ![]u8;
export fn printBinary(a: std.mem.Allocator, tab: &[]u8, left: TreeNode?, right: TreeNode?): ![]u8;
export fn printJson(a: std.mem.Allocator, tab: &[]u8, jsonText: &[]u8): ![]u8;
