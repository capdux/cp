// Type definitions for CP

import { DeflateDecoder, DeflateOptions } from "./decoder.cp";
import { InflateResult } from "./errors.cp";
export fn inflateDeflate(data: &[]u8): InflateResult;
export fn inflateZlib(data: &[]u8): InflateResult;
export fn inflateGzip(data: &[]u8): InflateResult;
export fn inflateZlibWithOptions(data: &[]u8, options: DeflateOptions): InflateResult;
