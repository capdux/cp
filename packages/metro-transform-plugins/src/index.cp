// Source: npm/metro-transform-plugins@0.88.1 (https://github.com/react/metro, MIT) | Upstream LOC: 1639 -> CP LOC: 1907 (116.4%)
export { TransformPluginError, ValueKind, ConstValue, EvalResult, ExprKind, ObjectProp, Expr, StmtKind, ImportSpec, ExportSpec, DestructProp, Stmt, BindingInfo, Scope, Program, isValidIdentifier, allocExpr, allocStmt, makeIdentifier, makeLiteral, makeStringLiteral, makeBoolLiteral, makeNumberLiteral, makeMember, makeCall, cloneExpr, appendQuotedString, renderExpr, renderStmt, renderProgram } from "./ast.cp";
export { ConstantFoldingStats, isSideEffectSafe, evaluateExpr, foldExpr, constantFoldingPlugin } from "./constantFolding.cp";
export { InlinePlatformChecks, createInlinePlatformChecks, InlinePluginOptions, InlinePluginStats, inlinePlugin } from "./inlinePlugin.cp";
export { ImportExportOptions, ExportAllEntry, ExportNamedEntry, ExportDefaultEntry, ImportExportResult, importExportPlugin } from "./importExportPlugin.cp";
export { IgnoredMemberEntry, InlineRequiresOptions, InlineRequiresStats, inlineRequiresPlugin } from "./inlineRequiresPlugin.cp";
export { DefineParamKind, DefineParam, addParamsToDefineCall, NormalizePseudoGlobalsOptions, getShortName, normalizePseudoGlobals, TRANSFORM_PLUGIN_CACHE_KEY_FILES, getTransformPluginCacheKeyFiles } from "./normalizePseudoGlobals.cp";
