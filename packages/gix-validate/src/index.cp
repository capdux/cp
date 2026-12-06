// Source: crates.io/gix-validate@0.13.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 793 -> CP LOC: 1282 (161.7%)
//
// Validation for various kinds of git related items.
// 1:1 port of `crates.io/gix-validate@0.13.2`.
//
// Modules:
// - `tag`: Git tag name validation (`tagName`, `TagNameError`, `TagNameErrorKind`)
// - `reference`: Git reference / branch name validation & sanitization (`referenceName`, `referenceBranchName`, `referenceNamePartial`, `referenceNamePartialOrSanitize`)
// - `submodule`: Git submodule name validation (`submoduleName`, `SubmoduleNameError`)
// - `path`: Git path component validation with Windows, HFS+, and NTFS protections (`pathComponent`, `componentIsWindowsDevice`, `PathComponentOptions`, `PathComponentMode`)

export {
    ClassificationMarker,
    TagNameErrorKind,
    TagNameError,
    TagNameResult,
    TagMode,
    TagInnerResult,
    tagName,
    tagNameInner,
} from "./tag.cp";

export {
    ReferenceNameErrorKind,
    ReferenceNameError,
    ReferenceNameResult,
    referenceName,
    referenceBranchName,
    referenceNamePartial,
    referenceNamePartialOrSanitize,
} from "./reference.cp";

export {
    SubmoduleNameErrorKind,
    SubmoduleNameError,
    SubmoduleNameResult,
    submoduleName,
} from "./submodule.cp";

export {
    PathComponentErrorKind,
    PathComponentError,
    PathComponentOptions,
    PathComponentMode,
    PathComponentResult,
    pathComponent,
    componentIsWindowsDevice,
} from "./path.cp";
