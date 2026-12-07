// Type definitions for CP

import { IndentToken, Indentation } from "./display.cp";
import { Values, ValuesMut, Nodes, Ancestors, PrevSiblings, NextSiblings, FirstChildren, LastChildren, Children, Edge, Traverse, Descendants } from "./iter.cp";
import { SerdeError, serializeTreeJson, deserializeTreeJson } from "./serde.cp";
export class NodeId {
    raw: usize,
    fn fromIndex(n: usize): NodeId;
    fn toIndex(): usize;
    fn eql(other: NodeId): bool;
    fn order(other: NodeId): std.math.Order;
}

export class ChildrenSpan {
    first: NodeId,
    last: NodeId,
    fn eql(other: ChildrenSpan): bool;
}

export fn Node(comptime T: type): type;
export fn NodeRef(comptime T: type): type;
export fn NodeMut(comptime T: type): type;
export fn Tree(comptime T: type): type;
