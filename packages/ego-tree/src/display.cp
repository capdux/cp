// Box-drawing indentation manager for `Tree` display formatting.
const std = @import("std");

/// Single level of box-drawing indentation state.
pub struct IndentToken {
    /// True if this node is followed by a sibling.
    pub siblings: bool;
    /// True once descending into this node's children.
    pub children: bool;

    /// Create a new indentation token for a node.
    pub static fn new(siblings: bool): IndentToken {
        return IndentToken {
            siblings: siblings,
            children: false,
        };
    }

    /// Mark that we are now rendering children beneath this token.
    pub fn setChildren(*_) {
        _.children = true;
    }

    /// Return the UTF-8 box-drawing segment for this token.
    pub fn asStr(): []const u8 {
        if (_.siblings and _.children) {
            return "│   ";
        }
        if (_.siblings and !_.children) {
            return "├── ";
        }
        if (!_.siblings and _.children) {
            return "    ";
        }
        return "└── ";
    }
}

/// Manages nested indentation tokens during tree Display traversal.
pub struct Indentation {
    pub tokens: std.ArrayListUnmanaged(IndentToken) = .empty;
    pub ignore_root: bool;

    /// Create a new indentation handler.
    pub static fn new(ignore_root: bool): Indentation {
        return Indentation {
            tokens: .empty,
            ignore_root: ignore_root,
        };
    }

    /// Release backing token buffer.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.tokens.deinit(allocator);
    }

    /// Current indentation depth.
    pub fn depth(): usize {
        return _.tokens.items.len;
    }

    /// Push a new layer of indentation, marking the previous top as having children.
    pub fn indent(*_, allocator: std.mem.Allocator, siblings: bool): !void {
        const n = _.tokens.items.len;
        if (n > 0) {
            _.tokens.items[n - 1].setChildren();
        }
        try _.tokens.append(allocator, IndentToken.new(siblings));
    }

    /// Pop the innermost layer of indentation.
    pub fn deindent(*_) {
        if (_.tokens.items.len > 0) {
            _.tokens.items.len -= 1;
        }
    }

    /// Append the formatted prefix to `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        const first: usize = if (_.ignore_root) 1 else 0;
        if (first >= _.tokens.items.len) {
            return;
        }
        for (i of first.._.tokens.items.len) {
            try out.appendSlice(allocator, _.tokens.items[i].asStr());
        }
    }

    /// Format the current indentation prefix into a newly allocated string.
    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        try _.writeTo(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }
}
