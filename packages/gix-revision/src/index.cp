// Source: crates.io/gix-revision@0.53.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2037 -> CP LOC: 2402 (117.9%)
//
// Interact with git revisions by parsing rev-specs (`parse`), computing merge-bases
// (`mergeBase`, `isAncestor`, `octopus`), ahead/behind commit counts (`aheadBehindCounts`),
// and describing commits in terms of reference names (`describe`).

export {
    RevisionErrorKind, RevisionError, SpecKind, SpecTag, SpecRange, SpecMerge, Spec, appendOidHex,
} from "./spec.cp";

export {
    GitTime, HexPrefix, DescribeAnchor, PrefixHintTag, PrefixHint, PrefixHintOwned, ReflogLookupTag, ReflogLookup,
    TraversalTag, Traversal, PeelToTag, PeelTo, SiblingBranch, Delegate, DelegateEventKind,
    DelegateEvent, RecordingDelegate,
} from "./delegate.cp";

export { parse, longDescribePrefix, shortDescribePrefix } from "./parse.cp";

export {
    SecondsSinceUnixEpoch, Generation, GraphObjectKind, FoundObject, FindObjectFn,
    ObjectFinder, ObjectIdContext, IdMap, ParsedCommitInfo, parseRawCommit, CommitNode, RevGraph,
} from "./graph.cp";

export {
    GENERATION_NUMBER_INFINITY, GENERATION_NUMBER_MAX, Flags, FlaggedCommit, MergeBaseGraph,
    GenThenTime, getOrInsertFullCommit, clearCommitFlags, deinitMergeBaseGraph,
    MergeBaseResult, mergeBase, IsAncestorResult, isAncestor, OctopusResult, octopus,
    AheadBehindOutcome, aheadBehindCounts,
} from "./merge_base.cp";

export {
    DescribeFlags, MAX_CANDIDATES, DescribeGraph, NameByOidMap, DescribeFormat,
    DescribeOutcome, DescribeOptions, DescribeResult, describe,
} from "./describe.cp";
