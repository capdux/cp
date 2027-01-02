// Cytoscape Hypergraph Support: HyperEdges, Clique Expansion, Star (Bipartite Incidence) Expansion into GraphStore
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore } from "./element.cp";
import { Point } from "./math.cp";

pub struct HyperEdge {
    pub id: []u8,
    pub members: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub weight: f64 = 1.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.id); }
        for (m of _.members.items) unsafe { allocator.free(m); }
        _.members.deinit();
    }

    pub fn cardinality(): usize {
        return _.members.items.len;
    }
}

pub struct HyperGraph {
    pub edges: ManagedVec<HyperEdge> = ManagedVec<HyperEdge>.init(std.heap.page_allocator),

    pub static fn init(): HyperGraph {
        return HyperGraph{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            _.edges.items[i].deinit(allocator);
            i += 1;
        }
        _.edges.deinit();
    }

    pub fn addHyperEdge(*_, allocator: std.mem.Allocator, id: []const u8, memberIds: []const []const u8, weight: f64): !void {
        if (_.edges.capacity() == 0) _.edges.alloc = allocator;
        let he = HyperEdge{
            id: try unsafe { allocator.dupe(u8, id) },
            members: ManagedVec<[]u8>.init(allocator),
            weight: weight,
        };
        errdefer he.deinit(allocator);
        for (m of memberIds) {
            try he.members.push(try unsafe { allocator.dupe(u8, m) });
        }
        try _.edges.push(he);
    }

    /// Project hypergraph into a standard Cytoscape `GraphStore` via Clique Expansion (connect every pair in each hyperedge).
    pub fn toCliqueExpansion(allocator: std.mem.Allocator, store: *GraphStore): !usize {
        let edgesAdded: usize = 0;
        for (he of _.edges.items) {
            for (m of he.members.items) {
                if (store.getIndexById(m) == null) {
                    * = try store.addNode(allocator, m, Point.zero(), "", "hypernode");
                }
            }
            let i: usize = 0;
            while (i < he.members.items.len) {
                let j = i + 1;
                while (j < he.members.items.len) {
                    const eid = try std.fmt.allocPrint(allocator, "{s}_{d}_{d}", .{ he.id, i, j });
                    defer { unsafe { allocator.free(eid); } }
                    const eIdx = try store.addEdge(allocator, eid, he.members.items[i], he.members.items[j], "hyperedge-clique");
                    try store.elements.items[eIdx].data.setFloat(allocator, "weight", he.weight);
                    edgesAdded += 1;
                    j += 1;
                }
                i += 1;
            }
        }
        return edgesAdded;
    }

    /// Project hypergraph into a Cytoscape `GraphStore` via Star (Bipartite Incidence) Expansion (one hub node per hyperedge).
    pub fn toStarExpansion(allocator: std.mem.Allocator, store: *GraphStore): !usize {
        let edgesAdded: usize = 0;
        for (he of _.edges.items) {
            const hubId = try std.fmt.allocPrint(allocator, "he:{s}", .{he.id});
            defer { unsafe { allocator.free(hubId); } }
            * = try store.addNode(allocator, hubId, Point.zero(), "", "hyperedge-hub");

            let i: usize = 0;
            while (i < he.members.items.len) {
                const m = he.members.items[i];
                if (store.getIndexById(m) == null) {
                    * = try store.addNode(allocator, m, Point.zero(), "", "hypernode");
                }
                const eid = try std.fmt.allocPrint(allocator, "inc_{s}_{d}", .{ he.id, i });
                defer { unsafe { allocator.free(eid); } }
                const eIdx = try store.addEdge(allocator, eid, hubId, m, "hyperedge-incidence");
                try store.elements.items[eIdx].data.setFloat(allocator, "weight", he.weight);
                edgesAdded += 1;
                i += 1;
            }
        }
        return edgesAdded;
    }

    /// Compute hyperedge degree (number of hyperedges containing `nodeId`).
    pub fn nodeHyperDegree(nodeId: []const u8): usize {
        let deg: usize = 0;
        for (he of _.edges.items) {
            for (m of he.members.items) {
                if (std.mem.eql(u8, m, nodeId)) {
                    deg += 1;
                    break;
                }
            }
        }
        return deg;
    }
}
