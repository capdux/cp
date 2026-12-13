// Type definitions for CP

export error TransformError { OutOfMemory, InvalidStep, InvalidRange, CannotReplace, CannotSplit, CannotJoin, CannotWrap, CannotLift, InvalidPosition, RecoveryFailed }

export class MapResult {
    pos: usize,
    del_info: u8,
    recover_val: i64,
    fn deleted(): bool;
    fn deletedBefore(): bool;
    fn deletedAfter(): bool;
    fn deletedAcross(): bool;
    fn recover(): i64?;
}

export fn makeRecover(index: usize, offset: usize): i64;
export fn recoverIndex(value: i64): usize;
export fn recoverOffset(value: i64): usize;
export class StepMap {
    ranges: []usize,
    inverted: bool,
    fn empty(): StepMap;
    fn init(allocator: std.mem.Allocator, ranges: &[]usize, inverted: bool): !StepMap;
    fn offset(allocator: std.mem.Allocator, n: i64): !StepMap;
    fn clone(allocator: std.mem.Allocator): !StepMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn invert(allocator: std.mem.Allocator): !StepMap;
    fn recover(value: i64): !usize;
    fn mapResult(pos: usize, assoc: i32): MapResult;
    fn map(pos: usize, assoc: i32): usize;
    fn mapInternal(pos: usize, assoc: i32): MapResult;
}

export class MirrorPair {
    a: usize,
    b: usize,
}

export class Mapping {
    maps: std.ArrayList(StepMap),
    mirrors: std.ArrayList(MirrorPair),
    start_idx: usize,
    end_idx: usize,
    fn init(): Mapping;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Mapping;
    fn appendMap(_: auto, allocator: std.mem.Allocator, map_val: StepMap, mirror_idx: usize?): !void;
    fn appendMapping(_: auto, allocator: std.mem.Allocator, other: &Mapping): !void;
    fn appendMappingInverted(_: auto, allocator: std.mem.Allocator, other: &Mapping): !void;
    fn setMirror(_: auto, allocator: std.mem.Allocator, n: usize, m: usize): !void;
    fn getMirror(n: usize): usize?;
    fn slice(allocator: std.mem.Allocator, from_idx: usize, to_idx: usize?): !Mapping;
    fn invert(allocator: std.mem.Allocator): !Mapping;
    fn map(pos: usize, assoc: i32): usize;
    fn mapResult(pos: usize, assoc: i32): MapResult;
}

export class StepResult {
    doc: Node?,
    failed: ([]u8)?,
    fn ok(doc: Node): StepResult;
    fn fail(allocator: std.mem.Allocator, message: &[]u8): !StepResult;
    fn fromReplace(allocator: std.mem.Allocator, doc: &Node, from_pos: usize, to_pos: usize, slice: Slice): !StepResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isOk(): bool;
}

export class ReplaceStep {
    from_pos: usize,
    to_pos: usize,
    slice: Slice,
    structure: bool,
    fn init(allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, slice: Slice, structure: bool): !ReplaceStep;
    fn clone(allocator: std.mem.Allocator): !ReplaceStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn getMap(allocator: std.mem.Allocator): !StepMap;
    fn invert(allocator: std.mem.Allocator, doc: &Node): !ReplaceStep;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !ReplaceStep?;
    fn merge(allocator: std.mem.Allocator, other: &ReplaceStep): !ReplaceStep?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class ReplaceAroundStep {
    from_pos: usize,
    to_pos: usize,
    gap_from: usize,
    gap_to: usize,
    slice: Slice,
    insert: usize,
    structure: bool,
    fn init(allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, gap_from: usize, gap_to: usize, slice: Slice, insert: usize, structure: bool): !ReplaceAroundStep;
    fn clone(allocator: std.mem.Allocator): !ReplaceAroundStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn getMap(allocator: std.mem.Allocator): !StepMap;
    fn invert(allocator: std.mem.Allocator, doc: &Node): !ReplaceAroundStep;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !ReplaceAroundStep?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn contentBetween(doc: &Node, from_pos: usize, to_pos: usize): bool;
export class AddMarkStep {
    from_pos: usize,
    to_pos: usize,
    mark: Mark,
    fn init(allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !AddMarkStep;
    fn clone(allocator: std.mem.Allocator): !AddMarkStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn invert(allocator: std.mem.Allocator): !RemoveMarkStep;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !AddMarkStep?;
    fn merge(allocator: std.mem.Allocator, other: &AddMarkStep): !AddMarkStep?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class RemoveMarkStep {
    from_pos: usize,
    to_pos: usize,
    mark: Mark,
    fn init(allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !RemoveMarkStep;
    fn clone(allocator: std.mem.Allocator): !RemoveMarkStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn invert(allocator: std.mem.Allocator): !AddMarkStep;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !RemoveMarkStep?;
    fn merge(allocator: std.mem.Allocator, other: &RemoveMarkStep): !RemoveMarkStep?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class AddNodeMarkStep {
    pos: usize,
    mark: Mark,
    fn init(allocator: std.mem.Allocator, pos: usize, mark: Mark): !AddNodeMarkStep;
    fn clone(allocator: std.mem.Allocator): !AddNodeMarkStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn invert(allocator: std.mem.Allocator): !RemoveNodeMarkStep;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !AddNodeMarkStep?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class RemoveNodeMarkStep {
    pos: usize,
    mark: Mark,
    fn init(allocator: std.mem.Allocator, pos: usize, mark: Mark): !RemoveNodeMarkStep;
    fn clone(allocator: std.mem.Allocator): !RemoveNodeMarkStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn invert(allocator: std.mem.Allocator): !AddNodeMarkStep;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !RemoveNodeMarkStep?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class AttrStep {
    pos: usize,
    attr: []u8,
    value: AttrValue,
    fn init(allocator: std.mem.Allocator, pos: usize, attr: &[]u8, value: AttrValue): !AttrStep;
    fn clone(allocator: std.mem.Allocator): !AttrStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn invert(allocator: std.mem.Allocator, doc: &Node): !AttrStep;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !AttrStep?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class DocAttrStep {
    attr: []u8,
    value: AttrValue,
    fn init(allocator: std.mem.Allocator, attr: &[]u8, value: AttrValue): !DocAttrStep;
    fn clone(allocator: std.mem.Allocator): !DocAttrStep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn invert(allocator: std.mem.Allocator, doc: &Node): !DocAttrStep;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export enum StepKind {
    Replace,
    ReplaceAround,
    AddMark,
    RemoveMark,
    AddNodeMark,
    RemoveNodeMark,
    Attr,
    DocAttr
}

export class Step {
    kind: StepKind,
    replace: ReplaceStep,
    replace_around: ReplaceAroundStep,
    add_mark: AddMarkStep,
    remove_mark: RemoveMarkStep,
    add_node_mark: AddNodeMarkStep,
    remove_node_mark: RemoveNodeMarkStep,
    attr: AttrStep,
    doc_attr: DocAttrStep,
    fn fromReplace(s: ReplaceStep): Step;
    fn fromReplaceAround(s: ReplaceAroundStep): Step;
    fn fromAddMark(s: AddMarkStep): Step;
    fn fromRemoveMark(s: RemoveMarkStep): Step;
    fn fromAddNodeMark(s: AddNodeMarkStep): Step;
    fn fromRemoveNodeMark(s: RemoveNodeMarkStep): Step;
    fn fromAttr(s: AttrStep): Step;
    fn fromDocAttr(s: DocAttrStep): Step;
    fn clone(allocator: std.mem.Allocator): !Step;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn apply(allocator: std.mem.Allocator, doc: &Node): !StepResult;
    fn getMap(allocator: std.mem.Allocator): !StepMap;
    fn invert(allocator: std.mem.Allocator, doc: &Node): !Step;
    fn map(allocator: std.mem.Allocator, mapping: &Mapping): !Step?;
    fn merge(allocator: std.mem.Allocator, other: &Step): !Step?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export class WrapperSpec {
    type_name: &[]u8,
    attrs: Attrs?,
}

export fn canSplit(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, pos: usize, depth: usize, types_after: (&[]WrapperSpec)?): !bool;
export fn canJoin(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, pos: usize): !bool;
export fn joinPoint(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, pos: usize, dir: i32): !usize?;
export fn insertPoint(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, pos: usize, node_type_name: &[]u8): !usize?;
export fn dropPoint(allocator: std.mem.Allocator, schema: &Schema, doc: &Node, pos: usize, slice: Slice): !usize?;
export fn liftTarget(schema: &Schema, range: NodeRange): usize?;
export fn findWrapping(allocator: std.mem.Allocator, schema: &Schema, range: NodeRange, node_type_name: &[]u8, attrs: Attrs?): !([]WrapperSpec)?;
export fn replaceStep(allocator: std.mem.Allocator, doc: &Node, from_pos: usize, to_pos: usize, slice: Slice): !Step?;
export class Transform {
    schema: &Schema,
    doc: Node,
    steps: std.ArrayList(Step),
    docs: std.ArrayList(Node),
    mapping: Mapping,
    fn init(allocator: std.mem.Allocator, schema: &Schema, doc: Node): !Transform;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn before(_: auto): &Node;
    fn docChanged(): bool;
    fn step(_: auto, allocator: std.mem.Allocator, s: Step): !void;
    fn maybeStep(_: auto, allocator: std.mem.Allocator, s: Step): !StepResult;
    fn addStep(_: auto, allocator: std.mem.Allocator, s: Step, new_doc: Node): !void;
    fn replace(_: auto, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, slice: Slice): !void;
    fn replaceWith(_: auto, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, content: Fragment): !void;
    fn deleteRange(_: auto, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize): !void;
    fn insert(_: auto, allocator: std.mem.Allocator, pos: usize, content: Fragment): !void;
    fn insertNode(_: auto, allocator: std.mem.Allocator, pos: usize, node: Node): !void;
    fn insertText(_: auto, allocator: std.mem.Allocator, text: &[]u8, from_pos: usize, to_pos_opt: usize?): !void;
    fn addMark(_: auto, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !void;
    fn removeMark(_: auto, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, mark: Mark): !void;
    fn addNodeMark(_: auto, allocator: std.mem.Allocator, pos: usize, mark: Mark): !void;
    fn removeNodeMark(_: auto, allocator: std.mem.Allocator, pos: usize, mark: Mark): !void;
    fn setNodeAttribute(_: auto, allocator: std.mem.Allocator, pos: usize, attr: &[]u8, value: AttrValue): !void;
    fn setDocAttribute(_: auto, allocator: std.mem.Allocator, attr: &[]u8, value: AttrValue): !void;
    fn setNodeMarkup(_: auto, allocator: std.mem.Allocator, pos: usize, type_name_opt: (&[]u8)?, attrs_opt: Attrs?): !void;
    fn setBlockType(_: auto, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, type_name: &[]u8, attrs_opt: Attrs?): !void;
    fn split(_: auto, allocator: std.mem.Allocator, pos: usize, depth: usize, types_after: (&[]WrapperSpec)?): !void;
    fn join(_: auto, allocator: std.mem.Allocator, pos: usize, depth: usize): !void;
    fn wrap(_: auto, allocator: std.mem.Allocator, range: NodeRange, wrappers: &[]WrapperSpec): !void;
    fn lift(_: auto, allocator: std.mem.Allocator, range: NodeRange, target_depth: usize): !void;
}

export fn replaceRange(tr: &mut Transform, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, slice: Slice): !void;
export fn replaceRangeWith(tr: &mut Transform, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize, node: Node): !void;
export fn deleteRangeSmart(tr: &mut Transform, allocator: std.mem.Allocator, from_pos: usize, to_pos: usize): !void;
export fn clearIncompatible(tr: &mut Transform, allocator: std.mem.Allocator, pos: usize, parent_type_name: &[]u8): !void;
export fn stepFromJson(allocator: std.mem.Allocator, schema: &Schema, json: &[]u8): !Step;
