// Type definitions for CP

export { Pattern, PatternMode, Case, WildmatchMode } from "gix-glob";
export error AttrError { InvalidAttributeName, ReservedBuiltinPrefix, InvalidMacroName, NegativePatternNotAllowed, InvalidQuotedPattern, OutcomeNotInitialized, OutOfMemory }

export fn isValidAttrName(attr: &[]u8): bool;
export class NameRef {
    raw: &[]u8,
    fn tryFrom(attr: &[]u8): !NameRef;
    fn fromValidatedUnchecked(s: &[]u8): NameRef;
    fn asStr(): &[]u8;
    fn toOwned(alloc: std.mem.Allocator): !Name;
    fn eql(other: NameRef): bool;
}

export class Name {
    raw: []u8,
    fn tryFrom(alloc: std.mem.Allocator, attr: &[]u8): !Name;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Name;
    fn asRef(): NameRef;
    fn asStr(): &[]u8;
    fn eql(other: Name): bool;
}

export class ValueRef {
    raw: &[]u8,
    fn fromBytes(input: &[]u8): ValueRef;
    fn asBytes(): &[]u8;
    fn toOwned(alloc: std.mem.Allocator): !Value;
    fn eql(other: ValueRef): bool;
}

export class Value {
    raw: []u8,
    fn fromBytes(alloc: std.mem.Allocator, input: &[]u8): !Value;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Value;
    fn asRef(): ValueRef;
    fn asBytes(): &[]u8;
    fn eql(other: Value): bool;
}

export union(enum) StateRef {
    set: void,
    unset: void,
    value: ValueRef,
    unspecified: void,
    fn fromBytes(input: &[]u8): StateRef;
    fn isUnspecified(): bool;
    fn isSet(): bool;
    fn isUnset(): bool;
    fn asBytes(): (&[]u8)?;
    fn toOwned(alloc: std.mem.Allocator): !State;
    fn eql(other: StateRef): bool;
}

export union(enum) State {
    set: void,
    unset: void,
    value: Value,
    unspecified: void,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !State;
    fn asRef(): StateRef;
    fn isSet(): bool;
    fn isUnset(): bool;
    fn isUnspecified(): bool;
    fn asBytes(): (&[]u8)?;
}

export class AssignmentRef {
    name: NameRef,
    state: StateRef,
    fn new(name: NameRef, state: StateRef): AssignmentRef;
    fn toOwned(alloc: std.mem.Allocator): !Assignment;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: AssignmentRef): bool;
}

export class Assignment {
    name: Name,
    state: State,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Assignment;
    fn asRef(): AssignmentRef;
    fn toString(alloc: std.mem.Allocator): ![]u8;
}

export enum Source {
    GitInstallation,
    System,
    Git,
    Local
}

export fn bomLen(buf: &[]u8): usize;
export fn checkAttr(attr: &[]u8): !NameRef;
export union(enum) Kind {
    pattern: Pattern,
    macro: NameRef,
}

export class AttrIter {
    input: &[]u8,
    pos: usize,
    fn new(input: &[]u8): AttrIter;
    fn next(_: auto): !AssignmentRef?;
}

export fn parseAttrToken(token: &[]u8): !AssignmentRef;
export class ParsedLine {
    kind: Kind,
    attrs: AttrIter,
    line_no: usize,
    owned_pattern_buf: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Lines {
    data: &[]u8,
    pos: usize,
    line_no: usize,
    fn new(bytes: &[]u8): Lines;
    fn next(_: auto, alloc: std.mem.Allocator): !ParsedLine?;
}

export fn parse(bytes: &[]u8): Lines;
export class AttributeId {
    id: usize,
    fn new(id: usize): AttributeId;
    fn default(): AttributeId;
    fn eql(other: AttributeId): bool;
}

export class TrackedAssignment {
    id: AttributeId,
    inner: Assignment,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !TrackedAssignment;
}

export union(enum) SearchValue {
    macro_assignments: struct {
        id: AttributeId,
        assignments: std.ArrayList(TrackedAssignment),
    },
    assignments: std.ArrayList(TrackedAssignment),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PatternMapping {
    pattern: Pattern,
    is_macro: bool,
    macro_name: ([]u8)?,
    value: SearchValue,
    sequence_number: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PatternList {
    patterns: std.ArrayList(PatternMapping),
    source: ([]u8)?,
    base: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn computeBase(alloc: std.mem.Allocator, source: &[]u8, root: (&[]u8)?): !([]u8)?;
    fn fromBytes(alloc: std.mem.Allocator, bytes: &[]u8, source: (&[]u8)?, root: (&[]u8)?, allow_macros: bool): !PatternList;
}

export class Metadata {
    id: AttributeId,
    macro_attributes: std.ArrayList(TrackedAssignment),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MetadataCollection {
    name_to_meta: std.StringHashMap(Metadata),
    owned_keys: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator): MetadataCollection;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn get(name: &[]u8): Metadata?;
    fn updateFromList(_: auto, alloc: std.mem.Allocator, list: &mut PatternList): !void;
    fn idForMacro(_: auto, alloc: std.mem.Allocator, name: &[]u8, attrs: &mut std.ArrayList(TrackedAssignment)): !AttributeId;
    fn idForAttribute(_: auto, alloc: std.mem.Allocator, name: &[]u8): !AttributeId;
    fn assignOrderToAttributes(_: auto, alloc: std.mem.Allocator, attributes: &mut std.ArrayList(TrackedAssignment)): !void;
}

export union(enum) MatchKind {
    attribute: AttributeMatchKind,
    macro: MacroMatchKind,
    fn sourceId(): AttributeId?;
}

export class MatchLocation {
    source: (&[]u8)?,
    sequence_number: usize,
}

export class Match {
    pattern_text: &[]u8,
    assignment: AssignmentRef,
    kind: MatchKind,
    location: MatchLocation,
}

export class Outcome {
    matches_by_id: std.ArrayList(Slot),
    attrs_stack: std.ArrayList(StackItem),
    selected: std.ArrayList(SelectedEntry),
    remaining_count: usize?,
    fn init(): Outcome;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn initialize(_: auto, alloc: std.mem.Allocator, collection: &MetadataCollection): !void;
    fn initializeWithSelection(_: auto, alloc: std.mem.Allocator, collection: &MetadataCollection, attribute_names: &[]&[]u8): !void;
    fn reset(_: auto, alloc: std.mem.Allocator);
    fn resetRemaining(_: auto);
    fn isDone(): bool;
    fn remaining(): usize;
    fn matchById(id: AttributeId): Match?;
    fn collectMatches(alloc: std.mem.Allocator): !std.ArrayList(Match);
    fn collectSelected(alloc: std.mem.Allocator): !std.ArrayList(Match);
    fn copyInto(alloc: std.mem.Allocator, collection: &MetadataCollection, dest: &mut Outcome): !void;
    fn hasUnspecifiedAttributes(attrs: &[]TrackedAssignment): bool;
    fn fillAttributes(_: auto, alloc: std.mem.Allocator, attrs: &[]TrackedAssignment, pattern: Pattern, source: (&[]u8)?, sequence_number: usize): !bool;
    fn reduceAndCheckIfDone(_: auto, attr: AttributeId): bool;
}

export class Search {
    patterns: std.ArrayList(PatternList),
    fn init(): Search;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn newGlobals(alloc: std.mem.Allocator, io: std.Io, files: &[]&[]u8, collection: &mut MetadataCollection): !Search;
    fn addPatternsBuffer(_: auto, alloc: std.mem.Allocator, bytes: &[]u8, source: (&[]u8)?, root: (&[]u8)?, collection: &mut MetadataCollection, allow_macros: bool): !void;
    fn addPatternsFile(_: auto, alloc: std.mem.Allocator, io: std.Io, source: &[]u8, root: (&[]u8)?, collection: &mut MetadataCollection, allow_macros: bool): !bool;
    fn popPatternList(_: auto): PatternList?;
    fn numPatternLists(): usize;
    fn patternMatchingRelativePath(alloc: std.mem.Allocator, relative_path: &[]u8, case: Case, is_dir: bool?, out: &mut Outcome): !bool;
}

