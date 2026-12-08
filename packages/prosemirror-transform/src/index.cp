// Source: npm/prosemirror-transform@1.12.8 (https://code.haverbeke.berlin/prosemirror/prosemirror-transform, MIT) | Upstream LOC: 2180 -> CP LOC: 1953 (89.6%)
export {
    TransformError,
    DEL_BEFORE,
    DEL_AFTER,
    DEL_ACROSS,
    DEL_SIDE,
    MapResult,
    makeRecover,
    recoverIndex,
    recoverOffset,
    StepMap,
    MirrorPair,
    Mapping,
} from "./map.cp";

export {
    StepResult,
    ReplaceStep,
    ReplaceAroundStep,
    contentBetween,
} from "./replace_step.cp";

export {
    AddMarkStep,
    RemoveMarkStep,
    AddNodeMarkStep,
    RemoveNodeMarkStep,
} from "./mark_step.cp";

export {
    AttrStep,
    DocAttrStep,
} from "./attr_step.cp";

export {
    StepKind,
    Step,
} from "./step.cp";

export {
    WrapperSpec,
    canSplit,
    canJoin,
    joinPoint,
    insertPoint,
    dropPoint,
    liftTarget,
    findWrapping,
    replaceStep,
} from "./structure.cp";

export {
    Transform,
} from "./transform.cp";

export {
    replaceRange,
    replaceRangeWith,
    deleteRangeSmart,
    clearIncompatible,
    stepFromJson,
} from "./step_json.cp";
