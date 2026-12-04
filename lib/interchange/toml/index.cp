// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Unified barrel exports for the complete 1:1 CP TOML 1.0/1.1 ecosystem (`toml_datetime`, `serde_spanned`, `toml_writer`, `toml_parser`, `toml_edit`, `toml`).

export {
    DATETIME_SERDE_FIELD,
    DATETIME_SERDE_NAME,
    isDatetimeSerdeName,
    DatetimeOrdering,
    TomlDatetimeDisplay,
    DatetimeParseErrorKind,
    DatetimeParseError,
    isLeapYear,
    daysInMonth,
    Date,
    DateParseResult,
    Time,
    TimeParseResult,
    OffsetKind,
    Offset,
    OffsetParseResult,
    DatetimeKind,
    Datetime,
    DatetimeParseResult,
    DatetimeSerdeWrapper,
} from "./datetime.cp";

export {
    SECS_PER_MINUTE,
    SECS_PER_HOUR,
    SECS_PER_DAY,
    NANOS_PER_SEC,
    Weekday,
    DatetimeDuration,
    daysFromCivil,
    civilFromDays,
    dateWeekday,
    dateAddDays,
    dateDiffDays,
    timeSecondsSinceMidnight,
    timeFromSecondsSinceMidnight,
    datetimeToUnixSeconds,
    datetimeFromUnixSeconds,
    datetimeToUtc,
    datetimeWithOffset,
    datetimeAddDuration,
    datetimeDiff,
    DateRangeIter,
} from "./datetime_arith.cp";

export {
    SPANNED_SERDE_NAME,
    SPANNED_START_FIELD,
    SPANNED_END_FIELD,
    SPANNED_VALUE_FIELD,
    isSpannedSerdeName,
    SpannedLike,
    TomlSpan,
    SpanLineCol,
    SpannedStr,
    SpannedInt,
    SpannedFloat,
    SpannedBool,
    SpannedFieldKind,
    classifySpannedField,
    SpannedBuilder,
} from "./spanned.cp";

export {
    TomlWrite,
    ToTomlKey,
    WriteTomlKey,
    ToTomlValue,
    WriteTomlValue,
    BufferTomlWriter,
    isBareKeyByte,
    isBareKey,
    isControlChar,
    canUseLiteralString,
    canUseMlLiteralString,
    TomlStringStyle,
    TomlStringBuilder,
    writeBasicString,
    writeMlBasicString,
    writeLiteralString,
    writeMlLiteralString,
    writeTomlStringAuto,
    writeTomlKeyStr,
    TomlIntegerRadix,
    TomlIntegerFormat,
    TomlKeyRef,
    writeTomlFloat64,
} from "./writer.cp";

export {
    UTF8_BOM,
    SourceIndexSealed,
    SourceIndex,
    Encoding,
    SourceSpan,
    Raw,
    Source,
    LineIndex,
} from "./source.cp";

export {
    ExpectedKind,
    Expected,
    ParseError,
    ErrorSink,
    VecErrorSink,
    NullErrorSink,
    FirstErrorSink,
    TomlError,
} from "./error.cp";

export {
    TokenKind,
    Token,
    isWsByte,
    isAtomTerminator,
    Lexer,
    TokenStream,
} from "./lexer.cp";

export {
    StringBuilder,
    BufferStringBuilder,
    isInvalidCommentByte,
    isInvalidSingleLineStringByte,
    isInvalidMultilineStringByte,
    isValidUnicodeScalar,
    decodeWhitespace,
    decodeComment,
    decodeNewline,
    decodeUnquotedKey,
    decodeLiteralString,
    decodeMlLiteralString,
    decodeBasicString,
    decodeMlBasicString,
    decodeKey,
} from "./decoder_string.cp";

export {
    IntegerRadix,
    ScalarKind,
    DecodedScalar,
    decodeInteger,
    decodeFloat,
    classifyAtomScalar,
    decodeScalar,
} from "./decoder_scalar.cp";

export {
    TOML_PARSER_DEFAULT_MAX_DEPTH,
    EventKind,
    TomlEvent,
    EventReceiver,
    VecEventReceiver,
    RecursionCheck,
    validateTriviaEvents,
    Parser,
} from "./parser.cp";

export {
    EditSealed,
    ValueRepr,
    RawStringKind,
    RawString,
    Decor,
    FormattedInt,
    FormattedFloat,
    FormattedBool,
    FormattedString,
    FormattedDatetime,
} from "./edit_repr.cp";

export {
    DEFAULT_KEY_PREFIX,
    DEFAULT_KEY_SUFFIX,
    Key,
    KeyMut,
    encodeDottedPath,
} from "./edit_key.cp";

export {
    EditValueKind,
    EditInlineTableEntry,
    EditInlineTable,
    EditArray,
    EditValue,
} from "./edit_value.cp";

export {
    EditItemKind,
    TableLike,
    EditIndex,
    EditKeyIndex,
    EditPosIndex,
    EditTableEntry,
    EditTable,
    EditArrayOfTables,
    EditItem,
} from "./edit_table.cp";

export {
    ImDocument,
    DocumentMut,
    Document,
    EditEncoder,
} from "./edit_document.cp";

export {
    ImDocumentParseResult,
    DocumentMutParseResult,
    EditValueParseResult,
    parseImDocument,
    parseDocumentMut,
    parseDocument,
    parseEditValue,
    EditDocumentBuilder,
} from "./edit_parser.cp";

export {
    Visit,
    VisitMut,
    emptyVisitDocument,
    emptyVisitTable,
    emptyVisitItem,
    emptyVisitValue,
    emptyVisitArray,
    emptyVisitInlineTable,
    emptyVisitArrayOfTables,
    StatsVisitor,
    KeyCollectorVisitor,
    PrettyFormatVisitor,
    StripDecorVisitor,
    SortKeysVisitor,
    DespanVisitor,
} from "./edit_visit.cp";

export {
    EditDeErrorKind,
    EditDeError,
    EditSerErrorKind,
    EditSerError,
    EditValueDeserializer,
    EditDeBoolResult,
    EditDeI64Result,
    EditDeI32Result,
    EditDeU64Result,
    EditDeF64Result,
    EditDeStrResult,
    EditDeDatetimeResult,
    EditTableDeserializer,
    EditValueSerializer,
    EditSerValueResult,
    EditDocumentSerializer,
    editFromStr,
    EditDeDocResult,
} from "./edit_serde.cp";

export {
    DocumentEditor,
} from "./edit_ops.cp";

export {
    TomlValueKind,
    TomlMapSlot,
    TomlValue,
    TomlMap,
    TomlMapEntry,
    TomlMapIter,
    TomlMapKeys,
    TomlMapValues,
    TomlTable,
    TomlArray,
} from "./map.cp";

export {
    TomlValueSealed,
    TomlValueIndex,
    TomlKeyIndex,
    TomlArrayIndex,
    IntoTomlValue,
    tomlFromI8,
    tomlFromI16,
    tomlFromI32,
    tomlFromI64,
    tomlFromU8,
    tomlFromU16,
    tomlFromU32,
    tomlFromF32,
    tomlFromF64,
    tomlFromBool,
    tomlFromStr,
    tomlFromDatetime,
    tomlFromArray,
    tomlFromTable,
    DatetimeIntoValue,
    editValueToTomlValue,
    editItemToTomlValue,
    editTableToTomlTable,
    documentToTomlTable,
    tomlValueToEditValue,
    tomlTableToEditTable,
    tomlTableToDocument,
    isArrayOfTables,
    getTablePath,
    setTablePath,
    mergeTables,
} from "./value.cp";

export {
    TomlMacroEntry,
    tomlInternalInsert,
    tomlInternalTable,
    tomlInternalArray,
    tomlTable,
    tomlArray,
    tomlStrArray,
    tomlIntArray,
    tomlDoc,
    TomlTableBuilder,
    TomlArrayBuilder,
} from "./macros.cp";

export {
    DeValueSealed,
    DeValueIndex,
    DeKeyIndex,
    DePosIndex,
    DeValueKind,
    DeTableEntry,
    DeTable,
    DeValue,
    DeArray,
} from "./de_value.cp";

export {
    DeDocumentParseResult,
    DeDocumentParser,
} from "./de_parser.cp";

export {
    TomlDeserialize,
    TomlDeErrorKind,
    TomlDeError,
    FromStrTableResult,
    FromStrValueResult,
    FromStrDeTableResult,
    fromStr,
    fromSlice,
    fromStrValue,
    fromStrSpanned,
    TomlValueDeserializer,
    DeSpannedBoolResult,
    DeSpannedIntResult,
    DeSpannedFloatResult,
    DeSpannedStrResult,
    DeDatetimeResult,
    TomlDeserializer,
    TomlDeserializerResult,
} from "./de.cp";

export {
    EnumTaggingKind,
    DeserializedVariant,
    EnumVariantResult,
    TomlEnumDeserializer,
    TomlKeyDeserializer,
    KeyDeI64Result,
    KeyDeU64Result,
    KeyDeBoolResult,
    KeyDeCharResult,
    TomlSeqAccess,
    SeqStrResult,
    TomlMapAccess,
} from "./de_enum.cp";

export {
    TomlSerialize,
    TomlSerErrorKind,
    TomlSerError,
    TomlStyle,
    TomlDocSerializer,
    toString,
    toStringPretty,
    valueToString,
} from "./ser.cp";

export {
    KeySerResult,
    TomlKeySerializer,
    TomlValueSerializer,
    TomlArrayValueSerializer,
    TomlMapValueSerializer,
} from "./ser_value.cp";

export {
    TomlTableStrategy,
    TomlBufferSection,
    TomlDocumentBuffer,
    TomlStrategyOptions,
    TomlStrategySerializer,
    isShallowSmallTable,
    sortTableRecursive,
    toDottedToml,
    toCanonicalToml,
    toMinifiedToml,
} from "./ser_table.cp";

export {
    TomlBridgeOptions,
    tomlValueToInterchange,
    tomlTableToInterchange,
    interchangeToTomlValue,
    parseTomlToInterchange,
    stringifyInterchangeToToml,
    formatTomlDocument,
    tomlToJsonString,
} from "./bridge_codec.cp";

export {
    TomlPathSegKind,
    TomlPathSegment,
    TomlPathError,
    TomlPath,
    TomlPathParseResult,
    TomlQueryMatch,
    TomlQueryEngine,
    resolveSignedIndex,
    FlattenedEntry,
    flattenTable,
    unflattenTable,
    EnvOverride,
    applyEnvOverlay,
    parseEnvScalar,
} from "./query.cp";

export {
    TomlDiffKind,
    TomlDiffOp,
    TomlDiff,
    diffTables,
    applyDiffToTable,
    applyDiffToDocument,
    TomlMergeStrategy,
    TomlMergeConflict,
    TomlThreeWayResult,
    mergeThreeWay,
    computeTableFingerprint,
} from "./diff_merge.cp";

export {
    TomlSpecVersion,
    LintSeverity,
    LintRuleId,
    LintDiagnostic,
    TomlLintConfig,
    TomlLinter,
    DiagnosticRenderer,
} from "./diagnostics.cp";

export {
    TomlSchemaType,
    SchemaViolationKind,
    SchemaViolation,
    TomlSchemaField,
    TomlSchema,
    SchemaValidationReport,
    validateTableAgainstSchema,
    hydrateTableDefaults,
} from "./schema.cp";

export {
    TemplateVar,
    TemplateError,
    TomlTemplateEngine,
    TemplateExpandResult,
    ConfigLayer,
    KeyProvenance,
    TomlConfigStack,
    redactSensitiveKeys,
    isSensitiveKeyName,
} from "./template.cp";

export {
    TomlCommentRecord,
    extractComments,
    stripCommentsFromSource,
    normalizeLineEndings,
    TomlOutlineKind,
    TomlOutlineItem,
    buildDocumentOutline,
    TomlTokenStats,
} from "./stream.cp";

export {
    DependencySection,
    DependencySpec,
    PackageMeta,
    SemverTriple,
    SemverBumpLevel,
    TomlManifest,
    bumpManifestVersion,
    addManifestDependency,
    removeManifestDependency,
} from "./manifest.cp";

export {
    dumpTokens,
    dumpEvents,
    dumpDocumentTree,
    dumpDeTableTree,
    TomlParseProfile,
    profileDocumentParse,
} from "./parser_debug.cp";

export {
    ComplianceCheckResult,
    ComplianceReport,
    runDatetimeCompliance,
    runParserCompliance,
    runRoundtripCompliance,
    runFullComplianceSuite,
} from "./compliance.cp";

export {
    SemanticTokenKind,
    SemanticToken,
    computeSemanticTokens,
    FoldingRangeKind,
    FoldingRange,
    computeFoldingRanges,
    CompletionContextKind,
    CompletionContext,
    classifyCompletionContext,
} from "./lsp_support.cp";

export {
    TomlFormatConfig,
    TomlFormatter,
    formatTomlSource,
    checkTomlFormatted,
} from "./fmt_engine.cp";

export {
    parseDotenvToToml,
    tomlToDotenv,
    parseIniToToml,
    applyCliOverrides,
} from "./codec_extra.cp";

export {
    TomlTableMetrics,
    projectKeys,
    omitKeys,
    filterByKind,
    retainKeyPrefix,
    dedupeArrayInPlace,
    unionArrays,
    intersectArrays,
    arrayContainsValue,
    replaceAllStringsInTable,
    findAllByKey,
    pruneEmptyTomlTables,
} from "./table_ops.cp";

export {
    TomlTestTag,
    datetimeToTestTag,
    encodeTomlTestJson,
    tomlStrToTestJson,
    decodeTomlTestScalar,
} from "./toml_test_codec.cp";

export {
    MigrationOpKind,
    TomlMigrationStep,
    TomlMigrationReport,
    TomlMigrationPlan,
} from "./patch_dsl.cp";

export {
    BenchWorkloadKind,
    TomlBenchStats,
    generateCargoFixture,
    generateLargeMapFixture,
    generateLargeArrayFixture,
    generateComplexKeysFixture,
    benchEventParser,
    benchDomRoundtrip,
    benchEditRoundtrip,
} from "./bench_fixtures.cp";

export {
    SNAPSHOT_MAGIC,
    SNAPSHOT_VERSION,
    WIRE_TAG_STRING,
    WIRE_TAG_INT,
    WIRE_TAG_FLOAT,
    WIRE_TAG_BOOL,
    WIRE_TAG_DATETIME,
    WIRE_TAG_ARRAY,
    WIRE_TAG_TABLE,
    SnapshotErrorKind,
    SnapshotDecodeResult,
    encodeTomlSnapshot,
    decodeTomlSnapshot,
} from "./snapshot.cp";

export {
    RecoveredEntry,
    RecoveredSection,
    RecoveredDocument,
    parseRecoveredDocument,
    levenshteinDistance,
    findClosestKey,
    repairCommonSyntaxMistakes,
} from "./recovery.cp";

export {
    TomlFilterOp,
    TomlFilterPredicate,
    filterArrayOfTables,
    IntColumnAggregate,
    aggregateIntColumn,
    exportArrayOfTablesToCsv,
} from "./table_query_filter.cp";
