import { Node } from "../../prosemirror-model/src/index.cp";
import { StepMap, Mapping } from "./map.cp";
import { StepResult, ReplaceStep, ReplaceAroundStep } from "./replace_step.cp";
import { AddMarkStep, RemoveMarkStep, AddNodeMarkStep, RemoveNodeMarkStep } from "./mark_step.cp";
import { AttrStep, DocAttrStep } from "./attr_step.cp";
const std = @import("std");

pub enum StepKind {
    Replace,
    ReplaceAround,
    AddMark,
    RemoveMark,
    AddNodeMark,
    RemoveNodeMark,
    Attr,
    DocAttr,
}

pub struct Step {
    pub kind: StepKind = StepKind.Replace,
    pub replace: ReplaceStep = ReplaceStep{},
    pub replace_around: ReplaceAroundStep = ReplaceAroundStep{},
    pub add_mark: AddMarkStep = AddMarkStep{},
    pub remove_mark: RemoveMarkStep = RemoveMarkStep{},
    pub add_node_mark: AddNodeMarkStep = AddNodeMarkStep{},
    pub remove_node_mark: RemoveNodeMarkStep = RemoveNodeMarkStep{},
    pub attr: AttrStep = AttrStep{},
    pub doc_attr: DocAttrStep = DocAttrStep{},

    pub static fn fromReplace(s: ReplaceStep): Step {
        return Step{ kind: StepKind.Replace, replace: s };
    }

    pub static fn fromReplaceAround(s: ReplaceAroundStep): Step {
        return Step{ kind: StepKind.ReplaceAround, replace_around: s };
    }

    pub static fn fromAddMark(s: AddMarkStep): Step {
        return Step{ kind: StepKind.AddMark, add_mark: s };
    }

    pub static fn fromRemoveMark(s: RemoveMarkStep): Step {
        return Step{ kind: StepKind.RemoveMark, remove_mark: s };
    }

    pub static fn fromAddNodeMark(s: AddNodeMarkStep): Step {
        return Step{ kind: StepKind.AddNodeMark, add_node_mark: s };
    }

    pub static fn fromRemoveNodeMark(s: RemoveNodeMarkStep): Step {
        return Step{ kind: StepKind.RemoveNodeMark, remove_node_mark: s };
    }

    pub static fn fromAttr(s: AttrStep): Step {
        return Step{ kind: StepKind.Attr, attr: s };
    }

    pub static fn fromDocAttr(s: DocAttrStep): Step {
        return Step{ kind: StepKind.DocAttr, doc_attr: s };
    }

    pub fn clone(allocator: std.mem.Allocator): !Step {
        switch (_.kind) {
            .Replace => { return Step.fromReplace(try _.replace.clone(allocator)); }
            .ReplaceAround => { return Step.fromReplaceAround(try _.replace_around.clone(allocator)); }
            .AddMark => { return Step.fromAddMark(try _.add_mark.clone(allocator)); }
            .RemoveMark => { return Step.fromRemoveMark(try _.remove_mark.clone(allocator)); }
            .AddNodeMark => { return Step.fromAddNodeMark(try _.add_node_mark.clone(allocator)); }
            .RemoveNodeMark => { return Step.fromRemoveNodeMark(try _.remove_node_mark.clone(allocator)); }
            .Attr => { return Step.fromAttr(try _.attr.clone(allocator)); }
            .DocAttr => { return Step.fromDocAttr(try _.doc_attr.clone(allocator)); }
        }
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.kind) {
            .Replace => { _.replace.deinit(allocator); }
            .ReplaceAround => { _.replace_around.deinit(allocator); }
            .AddMark => { _.add_mark.deinit(allocator); }
            .RemoveMark => { _.remove_mark.deinit(allocator); }
            .AddNodeMark => { _.add_node_mark.deinit(allocator); }
            .RemoveNodeMark => { _.remove_node_mark.deinit(allocator); }
            .Attr => { _.attr.deinit(allocator); }
            .DocAttr => { _.doc_attr.deinit(allocator); }
        }
    }

    pub fn apply(allocator: std.mem.Allocator, doc: *const Node): !StepResult {
        switch (_.kind) {
            .Replace => { return try _.replace.apply(allocator, doc); }
            .ReplaceAround => { return try _.replace_around.apply(allocator, doc); }
            .AddMark => { return try _.add_mark.apply(allocator, doc); }
            .RemoveMark => { return try _.remove_mark.apply(allocator, doc); }
            .AddNodeMark => { return try _.add_node_mark.apply(allocator, doc); }
            .RemoveNodeMark => { return try _.remove_node_mark.apply(allocator, doc); }
            .Attr => { return try _.attr.apply(allocator, doc); }
            .DocAttr => { return try _.doc_attr.apply(allocator, doc); }
        }
    }

    pub fn getMap(allocator: std.mem.Allocator): !StepMap {
        switch (_.kind) {
            .Replace => { return try _.replace.getMap(allocator); }
            .ReplaceAround => { return try _.replace_around.getMap(allocator); }
            else => { return StepMap.empty(); }
        }
    }

    pub fn invert(allocator: std.mem.Allocator, doc: *const Node): !Step {
        switch (_.kind) {
            .Replace => { return Step.fromReplace(try _.replace.invert(allocator, doc)); }
            .ReplaceAround => { return Step.fromReplaceAround(try _.replace_around.invert(allocator, doc)); }
            .AddMark => { return Step.fromRemoveMark(try _.add_mark.invert(allocator)); }
            .RemoveMark => { return Step.fromAddMark(try _.remove_mark.invert(allocator)); }
            .AddNodeMark => { return Step.fromRemoveNodeMark(try _.add_node_mark.invert(allocator)); }
            .RemoveNodeMark => { return Step.fromAddNodeMark(try _.remove_node_mark.invert(allocator)); }
            .Attr => { return Step.fromAttr(try _.attr.invert(allocator, doc)); }
            .DocAttr => { return Step.fromDocAttr(try _.doc_attr.invert(allocator, doc)); }
        }
    }

    pub fn map(allocator: std.mem.Allocator, mapping: *const Mapping): !Step? {
        switch (_.kind) {
            .Replace => {
                if (m := try _.replace.map(allocator, mapping)) return Step.fromReplace(m);
                return null;
            }
            .ReplaceAround => {
                if (m := try _.replace_around.map(allocator, mapping)) return Step.fromReplaceAround(m);
                return null;
            }
            .AddMark => {
                if (m := try _.add_mark.map(allocator, mapping)) return Step.fromAddMark(m);
                return null;
            }
            .RemoveMark => {
                if (m := try _.remove_mark.map(allocator, mapping)) return Step.fromRemoveMark(m);
                return null;
            }
            .AddNodeMark => {
                if (m := try _.add_node_mark.map(allocator, mapping)) return Step.fromAddNodeMark(m);
                return null;
            }
            .RemoveNodeMark => {
                if (m := try _.remove_node_mark.map(allocator, mapping)) return Step.fromRemoveNodeMark(m);
                return null;
            }
            .Attr => {
                if (m := try _.attr.map(allocator, mapping)) return Step.fromAttr(m);
                return null;
            }
            .DocAttr => {
                return Step.fromDocAttr(try _.doc_attr.clone(allocator));
            }
        }
    }

    pub fn merge(allocator: std.mem.Allocator, other: *const Step): !Step? {
        if (_.kind != other.kind) return null;
        switch (_.kind) {
            .Replace => {
                if (m := try _.replace.merge(allocator, &other.replace)) return Step.fromReplace(m);
                return null;
            }
            .AddMark => {
                if (m := try _.add_mark.merge(allocator, &other.add_mark)) return Step.fromAddMark(m);
                return null;
            }
            .RemoveMark => {
                if (m := try _.remove_mark.merge(allocator, &other.remove_mark)) return Step.fromRemoveMark(m);
                return null;
            }
            else => { return null; }
        }
    }

    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        switch (_.kind) {
            .Replace => { return try _.replace.toJson(allocator); }
            .ReplaceAround => { return try _.replace_around.toJson(allocator); }
            .AddMark => { return try _.add_mark.toJson(allocator); }
            .RemoveMark => { return try _.remove_mark.toJson(allocator); }
            .AddNodeMark => { return try _.add_node_mark.toJson(allocator); }
            .RemoveNodeMark => { return try _.remove_node_mark.toJson(allocator); }
            .Attr => { return try _.attr.toJson(allocator); }
            .DocAttr => { return try _.doc_attr.toJson(allocator); }
        }
    }
}
