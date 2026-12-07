// Type definitions for CP

import { CssomError, UNKNOWN_RULE, STYLE_RULE, CHARSET_RULE, IMPORT_RULE, MEDIA_RULE, FONT_FACE_RULE, PAGE_RULE, KEYFRAMES_RULE, KEYFRAME_RULE, MARGIN_RULE, NAMESPACE_RULE, COUNTER_STYLE_RULE, SUPPORTS_RULE, DOCUMENT_RULE, FONT_FEATURE_VALUES_RULE, VIEWPORT_RULE, REGION_STYLE_RULE, HOST_RULE, MediaList, MatcherList, CSSValue, CSSValueExpression, ExpressionParseResult, trimCss, isCssSpace } from "./types.cp";
import { StyleProperty, CSSStyleDeclaration, parseDeclarationsInto } from "./style_decl.cp";
import { CSSRuleKind, CSSRule, CSSStyleRule, CSSImportRule, CSSFontFaceRule, CSSKeyframeRule, CSSMediaRule, CSSSupportsRule, CSSDocumentRule, CSSHostRule, CSSKeyframesRule, CSSStyleSheet } from "./rules.cp";
import { parse, insertRule, clone } from "./parse.cp";
