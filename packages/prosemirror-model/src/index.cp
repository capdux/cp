// Source: npm/prosemirror-model@1.25.13 (https://code.haverbeke.berlin/prosemirror/prosemirror-model, MIT) | Upstream LOC: 3588 -> CP LOC: 4100 (114.3%)
export {
    ModelError,
    AttrKind,
    AttrValue,
    AttrEntry,
    Attrs,
    compareDeep,
    compareStringsIgnoreCase,
    writeJsonString,
} from "./attrs.cp";

export {
    Mark,
    cloneMarkSet,
    freeMarkSet,
    markTypeInSet,
    removeMarkTypeFromSet,
} from "./mark.cp";

export {
    MatchEdge,
    ContentState,
    TypeGroupEntry,
    ContentAutomaton,
    ContentMatch,
} from "./content.cp";

export {
    AttributeSpec,
    Attribute,
    NodeSpec,
    MarkSpec,
    SchemaSpec,
    NodeType,
    MarkType,
    Schema,
    createBasicSchema,
} from "./schema.cp";

export {
    ChildIndexResult,
    ChildLookup,
    DiffEndResult,
    Fragment,
    Node,
} from "./node.cp";

export {
    PathStep,
    ResolvedPos,
    NodeRange,
    resolvePos,
} from "./resolvedpos.cp";

export {
    Slice,
    sliceNode,
    replaceNode,
    replaceResolved,
} from "./replace.cp";

export {
    DomNodeKind,
    DomAttr,
    DomNode,
    parseHtmlFragment,
    ParseRule,
    ParseOptions,
    DOMParser,
    DOMSerializer,
} from "./dom.cp";

export {
    nodeFromJson,
    fragmentFromJson,
    markFromJson,
    sliceFromJson,
} from "./json.cp";
