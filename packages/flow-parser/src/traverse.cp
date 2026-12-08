// flow-parser/src/traverse.cp — SimpleTraverser, astArrayMutationHelpers, astNodeMutationHelpers, SimpleTransform
const std = @import("std");
import {
    AstNode,
    ChildSlot,
    FlowParserError,
    NodeKind,
} from "./types.cp";
import {
    CustomVisitorKeys,
    getVisitorKeys,
    isNode,
} from "./visitorKeys.cp";

// ---------------------------------------------------------------------------
// astArrayMutationHelpers (port of dist/transform/astArrayMutationHelpers.js)
// ---------------------------------------------------------------------------

pub fn arrayIsEqual(a1: []const *AstNode, a2: []const *AstNode): bool {
    if (a1.len != a2.len) return false;
    let i: usize = 0;
    while (i < a1.len) {
        if (a1[i] != a2[i]) return false;
        i += 1;
    }
    return true;
}

pub fn insertInArray(alloc: std.mem.Allocator, array: []const *AstNode, index: usize, elements: []const *AstNode): ![]*AstNode {
    if (index > array.len) return FlowParserError.IndexOutOfBounds;
    let out = std.ArrayListUnmanaged(*AstNode).empty;
    try out.appendSlice(alloc, array[0..index]);
    try out.appendSlice(alloc, elements);
    try out.appendSlice(alloc, array[index..]);
    return out.toOwnedSlice(alloc);
}

pub fn removeFromArray(alloc: std.mem.Allocator, array: []const *AstNode, index: usize): ![]*AstNode {
    if (index >= array.len) return FlowParserError.IndexOutOfBounds;
    let out = std.ArrayListUnmanaged(*AstNode).empty;
    try out.appendSlice(alloc, array[0..index]);
    try out.appendSlice(alloc, array[index + 1 ..]);
    return out.toOwnedSlice(alloc);
}

pub fn replaceInArray(alloc: std.mem.Allocator, array: []const *AstNode, index: usize, elements: []const *AstNode): ![]*AstNode {
    if (index >= array.len) return FlowParserError.IndexOutOfBounds;
    let out = std.ArrayListUnmanaged(*AstNode).empty;
    try out.appendSlice(alloc, array[0..index]);
    try out.appendSlice(alloc, elements);
    try out.appendSlice(alloc, array[index + 1 ..]);
    return out.toOwnedSlice(alloc);
}

// ---------------------------------------------------------------------------
// SimpleTraverser (port of dist/traverse/SimpleTraverser.js)
// ---------------------------------------------------------------------------

pub enum TraverseAction {
    continue_,
    skip,
    break_,
}

pub struct TraverseErrorContext {
    pub nodeType: []const u8 = "",
    pub rangeStart: u32 = 0,
    pub rangeEnd: u32 = 0,
    pub line: u32 = 1,
    pub column: u32 = 0,
}

pub struct SimpleTraverser {
    pub visitorKeys: CustomVisitorKeys? = null,
    pub stopped: bool = false,
    pub lastErrorContext: TraverseErrorContext? = null,

    pub static fn init(visitorKeys: CustomVisitorKeys?): SimpleTraverser {
        return SimpleTraverser{
            visitorKeys: visitorKeys,
            stopped: false,
        };
    }

    pub fn traverse(
        *_,
        root: (*AstNode)?,
        ctx: *anyopaque,
        enterFn: *const fn (*anyopaque, *AstNode, (*AstNode)?) TraverseAction,
        leaveFn: (*const fn (*anyopaque, *AstNode, (*AstNode)?) TraverseAction)?,
    ) {
        _.stopped = false;
        _.traverseNode(root, null, ctx, enterFn, leaveFn);
    }

    pub fn traverseNode(
        *_,
        maybeNode: (*AstNode)?,
        parent: (*AstNode)?,
        ctx: *anyopaque,
        enterFn: *const fn (*anyopaque, *AstNode, (*AstNode)?) TraverseAction,
        leaveFn: (*const fn (*anyopaque, *AstNode, (*AstNode)?) TraverseAction)?,
    ) {
        if (_.stopped) return;
        const node = maybeNode orelse return;
        const enterAct = enterFn(ctx, node, parent);
        switch (enterAct) {
            .break_ => {
                _.stopped = true;
                return;
            },
            .skip => { return; },
            .continue_ => {},
        }

        const keys = getVisitorKeys(node, _.visitorKeys);
        for (key of keys.items) {
            if (_.stopped) return;
            if (node.isListSlot(key)) {
                const list = node.getChildList(key);
                let j: usize = 0;
                while (j < list.len) {
                    _.traverseNode(list[j], node, ctx, enterFn, leaveFn);
                    if (_.stopped) return;
                    j += 1;
                }
            } else {
                const child = node.getChild(key);
                if (child != null) {
                    _.traverseNode(child, node, ctx, enterFn, leaveFn);
                }
            }
        }

        if (_.stopped) return;
        if (lf := leaveFn) {
            const leaveAct = lf(ctx, node, parent);
            if (leaveAct == .break_) {
                _.stopped = true;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// astNodeMutationHelpers (port of dist/transform/astNodeMutationHelpers.js)
// ---------------------------------------------------------------------------

pub enum ParentSlotKind {
    single,
    array,
}

pub struct ParentKeyInfo {
    pub kind: ParentSlotKind,
    pub parent: *AstNode,
    pub key: []const u8,
    pub targetIndex: usize = 0,
}

pub fn getParentKey(target: *AstNode, maybeParent: (*AstNode)?, visitorKeys: CustomVisitorKeys?): !ParentKeyInfo {
    const parent = maybeParent orelse return FlowParserError.MissingParent;
    const keys = getVisitorKeys(parent, visitorKeys);
    for (key of keys.items) {
        if (parent.isListSlot(key)) {
            const list = parent.getChildList(key);
            let i: usize = 0;
            while (i < list.len) {
                if (list[i] == target) {
                    return ParentKeyInfo{
                        kind: .array,
                        parent: parent,
                        key: key,
                        targetIndex: i,
                    };
                }
                i += 1;
            }
        } else {
            if (c := parent.getChild(key)) {
                if (c == target) {
                    return ParentKeyInfo{
                        kind: .single,
                        parent: parent,
                        key: key,
                        targetIndex: 0,
                    };
                }
            }
        }
    }
    return FlowParserError.ChildNotFound;
}

pub fn replaceNodeOnParent(
    alloc: std.mem.Allocator,
    originalNode: *AstNode,
    originalNodeParent: (*AstNode)?,
    replacementSingle: (*AstNode)?,
    replacementList: ([]const *AstNode)?,
    visitorKeys: CustomVisitorKeys?,
): !void {
    const info = try getParentKey(originalNode, originalNodeParent, visitorKeys);
    if (info.kind == .array) {
        const curList = info.parent.getChildList(info.key);
        if (repList := replacementList) {
            const nextList = try replaceInArray(alloc, curList, info.targetIndex, repList);
            try info.parent.setChildList(alloc, info.key, nextList);
        } else if (repSingle := replacementSingle) {
            const singleArr: [1]*AstNode = .{repSingle};
            const nextList = try replaceInArray(alloc, curList, info.targetIndex, &singleArr);
            try info.parent.setChildList(alloc, info.key, nextList);
        } else {
            const nextList = try removeFromArray(alloc, curList, info.targetIndex);
            try info.parent.setChildList(alloc, info.key, nextList);
        }
    } else {
        if (replacementList != null) {
            return FlowParserError.InvalidMutation;
        }
        try info.parent.setChild(alloc, info.key, replacementSingle);
    }
}

pub fn removeNodeOnParent(
    alloc: std.mem.Allocator,
    originalNode: *AstNode,
    originalNodeParent: (*AstNode)?,
    visitorKeys: CustomVisitorKeys?,
): !void {
    const info = try getParentKey(originalNode, originalNodeParent, visitorKeys);
    if (info.kind == .array) {
        const curList = info.parent.getChildList(info.key);
        const nextList = try removeFromArray(alloc, curList, info.targetIndex);
        try info.parent.setChildList(alloc, info.key, nextList);
    } else {
        try info.parent.setChild(alloc, info.key, null);
    }
}

pub fn setParentPointersInDirectChildren(node: *AstNode, visitorKeys: CustomVisitorKeys?) {
    const keys = getVisitorKeys(node, visitorKeys);
    for (key of keys.items) {
        if (node.isListSlot(key)) {
            const list = node.getChildList(key);
            for (child of list) {
                child.parent = node;
            }
        } else {
            if (child := node.getChild(key)) {
                child.parent = node;
            }
        }
    }
}

fn updateParentEnter(_: *anyopaque, node: *AstNode, parent: (*AstNode)?): TraverseAction {
    node.parent = parent;
    return .continue_;
}

pub fn updateAllParentPointers(node: *AstNode, visitorKeys: CustomVisitorKeys?) {
    let dummy: u8 = 0;
    let traverser = SimpleTraverser.init(visitorKeys);
    unsafe {
        traverser.traverse(node, @ptrCast(&dummy), &updateParentEnter, null);
    }
}

pub fn shallowCloneNode(alloc: std.mem.Allocator, node: *const AstNode, visitorKeys: CustomVisitorKeys?): !*AstNode {
    const clone = try AstNode.create(alloc, node.kind);
    clone.loc = node.loc;
    clone.range = node.range;
    clone.parent = node.parent;
    clone.name = node.name;
    clone.raw = node.raw;
    clone.strValue = node.strValue;
    clone.numValue = node.numValue;
    clone.boolValue = node.boolValue;
    clone.literalKind = node.literalKind;
    clone.operator = node.operator;
    clone.kindStr = node.kindStr;
    clone.importKind = node.importKind;
    clone.exportKind = node.exportKind;
    clone.explicitType = node.explicitType;
    clone.regexPattern = node.regexPattern;
    clone.regexFlags = node.regexFlags;
    clone.flags = node.flags;
    for (slot of node.slots.items) {
        if (slot.isList) {
            try clone.setChildList(alloc, slot.key, slot.list.items);
        } else {
            try clone.setChild(alloc, slot.key, slot.single);
        }
    }
    for (c of node.comments.items) {
        try clone.comments.append(alloc, c);
    }
    setParentPointersInDirectChildren(clone, visitorKeys);
    return clone;
}

pub fn deepCloneNode(alloc: std.mem.Allocator, node: *const AstNode, visitorKeys: CustomVisitorKeys?): !*AstNode {
    const clone = try AstNode.create(alloc, node.kind);
    clone.loc = node.loc;
    clone.range = node.range;
    clone.parent = null;
    clone.name = node.name;
    clone.raw = node.raw;
    clone.strValue = node.strValue;
    clone.numValue = node.numValue;
    clone.boolValue = node.boolValue;
    clone.literalKind = node.literalKind;
    clone.operator = node.operator;
    clone.kindStr = node.kindStr;
    clone.importKind = node.importKind;
    clone.exportKind = node.exportKind;
    clone.explicitType = node.explicitType;
    clone.regexPattern = node.regexPattern;
    clone.regexFlags = node.regexFlags;
    clone.flags = node.flags;
    for (slot of node.slots.items) {
        if (slot.isList) {
            let clonedList = std.ArrayListUnmanaged(*AstNode).empty;
            for (child of slot.list.items) {
                const c = try deepCloneNode(alloc, child, visitorKeys);
                try clonedList.append(alloc, c);
            }
            try clone.setChildList(alloc, slot.key, clonedList.items);
        } else if (child := slot.single) {
            const c = try deepCloneNode(alloc, child, visitorKeys);
            try clone.setChild(alloc, slot.key, c);
        } else {
            try clone.setChild(alloc, slot.key, null);
        }
    }
    for (c of node.comments.items) {
        try clone.comments.append(alloc, c);
    }
    updateAllParentPointers(clone, visitorKeys);
    return clone;
}

// ---------------------------------------------------------------------------
// SimpleTransform (port of dist/transform/SimpleTransform.js)
// ---------------------------------------------------------------------------

pub enum TransformResultKind {
    unchanged,
    remove,
    replace,
    replaceMany,
}

pub struct TransformResult {
    pub kind: TransformResultKind = .unchanged,
    pub node: (*AstNode)? = null,
    pub nodes: []const *AstNode = &.{},

    pub static fn keep(): TransformResult {
        return TransformResult{ kind: .unchanged };
    }

    pub static fn remove(): TransformResult {
        return TransformResult{ kind: .remove };
    }

    pub static fn replace(node: *AstNode): TransformResult {
        return TransformResult{ kind: .replace, node: node };
    }

    pub static fn replaceMany(nodes: []const *AstNode): TransformResult {
        return TransformResult{ kind: .replaceMany, nodes: nodes };
    }
}

pub struct SimpleTransform {
    pub alloc: std.mem.Allocator,
    pub visitorKeys: CustomVisitorKeys? = null,

    pub static fn init(alloc: std.mem.Allocator, visitorKeys: CustomVisitorKeys?): SimpleTransform {
        return SimpleTransform{
            alloc: alloc,
            visitorKeys: visitorKeys,
        };
    }

    pub fn transform(
        *_,
        rootNode: *AstNode,
        ctx: *anyopaque,
        transformFn: *const fn (std.mem.Allocator, *anyopaque, *AstNode) anyerror!TransformResult,
    ): !(*AstNode)? {
        return _.transformNode(rootNode, null, ctx, transformFn);
    }

    pub fn transformNode(
        *_,
        node: *AstNode,
        parent: (*AstNode)?,
        ctx: *anyopaque,
        transformFn: *const fn (std.mem.Allocator, *anyopaque, *AstNode) anyerror!TransformResult,
    ): !(*AstNode)? {
        node.parent = parent;
        const res = try transformFn(_.alloc, ctx, node);
        switch (res.kind) {
            .remove => return null,
            .replace => {
                if (newNode := res.node) {
                    newNode.parent = parent;
                    return _.transformNode(newNode, parent, ctx, transformFn);
                }
                return null;
            },
            .replaceMany => {
                if (parent == null) return FlowParserError.InvalidRootResult;
                return node;
            },
            .unchanged => {},
        }

        const keys = getVisitorKeys(node, _.visitorKeys);
        for (key of keys.items) {
            if (node.isListSlot(key)) {
                const curList = node.getChildList(key);
                let nextList = std.ArrayListUnmanaged(*AstNode).empty;
                let changed = false;
                for (child of curList) {
                    child.parent = node;
                    const childRes = try transformFn(_.alloc, ctx, child);
                    switch (childRes.kind) {
                        .remove => {
                            changed = true;
                        },
                        .replace => {
                            changed = true;
                            if (rep := childRes.node) {
                                rep.parent = node;
                                const rec = try _.transformChildren(rep, ctx, transformFn);
                                try nextList.append(_.alloc, rec);
                            }
                        },
                        .replaceMany => {
                            changed = true;
                            for (rep of childRes.nodes) {
                                rep.parent = node;
                                const rec = try _.transformNode(rep, node, ctx, transformFn);
                                if (r := rec) {
                                    r.parent = node;
                                    try nextList.append(_.alloc, r);
                                }
                            }
                        },
                        .unchanged => {
                            const rec = try _.transformChildren(child, ctx, transformFn);
                            if (rec != child) changed = true;
                            rec.parent = node;
                            try nextList.append(_.alloc, rec);
                        },
                    }
                }
                if (changed) {
                    try node.setChildList(_.alloc, key, nextList.items);
                }
            } else {
                if (child := node.getChild(key)) {
                    const rec = try _.transformNode(child, node, ctx, transformFn);
                    if (rec != child) {
                        try node.setChild(_.alloc, key, rec);
                    }
                }
            }
        }
        return node;
    }

    pub fn transformChildren(
        *_,
        node: *AstNode,
        ctx: *anyopaque,
        transformFn: *const fn (std.mem.Allocator, *anyopaque, *AstNode) anyerror!TransformResult,
    ): !*AstNode {
        const keys = getVisitorKeys(node, _.visitorKeys);
        for (key of keys.items) {
            if (node.isListSlot(key)) {
                const curList = node.getChildList(key);
                let nextList = std.ArrayListUnmanaged(*AstNode).empty;
                let changed = false;
                for (child of curList) {
                    child.parent = node;
                    const childRes = try transformFn(_.alloc, ctx, child);
                    switch (childRes.kind) {
                        .remove => {
                            changed = true;
                        },
                        .replace => {
                            changed = true;
                            if (rep := childRes.node) {
                                rep.parent = node;
                                const rec = try _.transformChildren(rep, ctx, transformFn);
                                try nextList.append(_.alloc, rec);
                            }
                        },
                        .replaceMany => {
                            changed = true;
                            for (rep of childRes.nodes) {
                                rep.parent = node;
                                const rec = try _.transformNode(rep, node, ctx, transformFn);
                                if (r := rec) {
                                    r.parent = node;
                                    try nextList.append(_.alloc, r);
                                }
                            }
                        },
                        .unchanged => {
                            const rec = try _.transformChildren(child, ctx, transformFn);
                            if (rec != child) changed = true;
                            rec.parent = node;
                            try nextList.append(_.alloc, rec);
                        },
                    }
                }
                if (changed) {
                    try node.setChildList(_.alloc, key, nextList.items);
                }
            } else {
                if (child := node.getChild(key)) {
                    const rec = try _.transformNode(child, node, ctx, transformFn);
                    if (rec != child) {
                        try node.setChild(_.alloc, key, rec);
                    }
                }
            }
        }
        return node;
    }

    pub fn transformProgram(
        *_,
        program: *AstNode,
        ctx: *anyopaque,
        transformFn: *const fn (std.mem.Allocator, *anyopaque, *AstNode) anyerror!TransformResult,
    ): !*AstNode {
        const result = try _.transform(program, ctx, transformFn);
        if (r := result) {
            if (r.kind == .Program) return r;
        }
        return FlowParserError.InvalidRootResult;
    }
}
