// Source: npm/selderee@0.12.0 (https://github.com/mxxii/selderee, MIT) | Upstream LOC: 447 -> CP LOC: 1850 (413.9%)
//
// Selectors decision tree — weave CSS selectors into a fast decision tree,
// visualize with `treeify`, and match HTML elements with `Picker`.
// Ported 1:1 from `selderee@0.12.0`.

export {
    Specificity,
    compareSpecificity,
    SeldereeError,
    AttrMatcherKind,
    CaseModifier,
    CombinatorKind,
    ValueContainer,
    SelectorEntry,
    DecisionTreeOptions,
    DecisionTreeNodeKind,
    VariantNode,
    MatcherNode,
    DecisionTreeNode,
    freeNodes,
    evalAttrPredicate,
} from "./ast.cp";

export {
    SimpleSelectorKind,
    SimpleSelector,
    CompoundSelector,
    parse1,
    reduceSelectorVariants,
    normalizeAst,
    serializeAst,
} from "./selector_parser.cp";

export {
    DecisionTree,
} from "./decision_tree.cp";

export {
    treeify,
} from "./treeify.cp";

export {
    DomAttr,
    DomElement,
    evaluateTree,
    comparatorPreferFirst,
    comparatorPreferLast,
    Picker,
} from "./picker.cp";
