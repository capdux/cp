// Type definitions for CP

import { ThinLayout, DynVtable, DynThinBox, ThinBox, OwnedStringBox, OWNED_STRING_VTABLE, boxString } from "./thin_box";
import { ErrorNode, BoxedError } from "./boxed_error";
import { NONE_ERROR_MESSAGE, FAILURE_MESSAGE, NoneError, Infallible, unreachableChecked, Panic, Failure, SourceKind, RancorError, Trace, Source, Strategy } from "./strategy";
import { Outcome, optionIntoError, optionIntoTrace, optionIntoWithTrace, fail } from "./result_ext";
