// Source: npm/metro-source-map@0.88.1 (https://github.com/react/metro, MIT) | Upstream LOC: 2187 -> CP LOC: 2014 (92.1%)
export { SourceMapError, LookupBias, GREATEST_LOWER_BOUND, LEAST_UPPER_BOUND, lookupBiasToString, FIRST_LINE, FIRST_COLUMN, GeneratedPosition, OriginalPosition, EMPTY_POSITION, GeneratedOffset, Mapping, FunctionMap, GeneratorFlags, ToMapOptions, BasicSourceMap, IndexMapSection, IndexSourceMap, SourceMapKind, MixedSourceMap, RawMappingTuple, ModuleSourceInput, subtractOffsetFromPosition, addOffsetToPosition, normalizeSourcePath, compareNullableStrings, greatestLowerBoundSection } from "./types.cp";
export { COMMA, SEMICOLON, encodeVlqInto, VlqDecodeResult, decodeVlqAt, B64Builder, IndexedSet } from "./b64Builder.cp";
export { Generator, appendJsonString, EMPTY_MAP, StringMeasure, measureString, createIndexMap, BundleBuilder, LineIndexedPosition, LineIndexedMappings } from "./generator.cp";
export { MappingsConsumer, SectionsConsumer, Consumer, createConsumer } from "./consumer.cp";
export { composeSourceMaps } from "./compose.cp";
export { countLines, addMappingsForFile, fromRawMappings, fromRawMappingsIndexed, vlqMapFromTuples, decodeVlqMap, generateFunctionMap, serializeBasicSourceMapJson, parseBasicSourceMapJson } from "./sourceMap.cp";
