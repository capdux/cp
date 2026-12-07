// Source: crates.io/gix-validate@0.13.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 793 -> CP LOC: 774 (97.6%)
export {
    ClassificationMarker, TagNameErrorKind, TagNameError, TagNameResult, TagMode, TagInnerResult,
    tagName, tagNameInner,
} from "./tag.cp";

export {
    ReferenceNameErrorKind, ReferenceNameError, ReferenceNameResult,
    referenceName, referenceBranchName, referenceNamePartial, referenceNamePartialOrSanitize,
} from "./reference.cp";

export {
    SubmoduleNameErrorKind, SubmoduleNameError, SubmoduleNameResult, submoduleName,
} from "./submodule.cp";

export {
    PathComponentErrorKind, PathComponentError, PathComponentOptions, PathComponentMode, PathComponentResult,
    pathComponent, componentIsWindowsDevice,
} from "./path.cp";
