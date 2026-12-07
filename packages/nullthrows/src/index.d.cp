// Type definitions for CP

export class NullError {
    message: &[]u8,
    frames_to_pop: u32,
    fn init(msg: (&[]u8)?): NullError;
}

export fn nullthrows(comptime T: type, value: T?): T ! NullThrowsError;
export fn nullthrowsWithMessage(comptime T: type, value: T?, message: (&[]u8)?, out_err: &mut NullError): T ! NullThrowsError;
export fn nullthrowsStr(value: (&[]u8)?): &[]u8 ! NullThrowsError;
