// Source: npm/class-transformer@0.5.1 (https://github.com/typestack/class-transformer, MIT) | Upstream LOC: 1069 -> CP LOC: 1039 (97.2%)
export {
    TransformError,
    TransformationType,
    ExclusionStrategy,
    ClassTransformOptions,
    ExposeOptions,
    ExcludeOptions,
    TransformOptions,
    DiscriminatorSubType,
    TypeDiscriminator,
    TypeOptions,
    ValueKind,
    PropEntry,
    Value,
} from "./types.cp";

export {
    TransformFn,
    ExposeMetadata,
    ExcludeMetadata,
    TypeMetadata,
    TransformMetadata,
    AncestorLink,
    MetadataStorage,
    matchesDirection,
    Expose,
    Exclude,
    Type,
    Transform,
} from "./metadata.cp";

export {
    checkVersion,
    checkGroups,
    hasExcludedPrefix,
    TransformOperationExecutor,
} from "./executor.cp";

export {
    ClassTransformer,
    instanceToPlain,
    classToPlain,
    plainToInstance,
    plainToClass,
    instanceToInstance,
    serialize,
    deserialize,
    deserializeArray,
} from "./transformer.cp";
