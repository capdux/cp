// Type definitions for CP

export enum Direction {
    Ltr,
    Rtl
}

export enum CheckedState {
    Unchecked,
    Checked,
    Indeterminate
}

export enum Orientation {
    Horizontal,
    Vertical
}

export class PrimitiveSpec {
    name: &[]u8,
    package_name: &[]u8,
    role: &[]u8,
    modal: bool,
    unstable: bool,
    internal: bool,
}

export class PrimitiveState {
    spec: PrimitiveSpec,
    open: bool,
    disabled: bool,
    checked: CheckedState,
    dir: Direction,
    orientation: Orientation,
    value: f64,
    min_value: f64,
    max_value: f64,
    active_index: usize,
    aria_hidden: bool,
    fn init(spec: PrimitiveSpec): PrimitiveState;
    fn setOpen(_: auto, next: bool);
    fn toggleOpen(_: auto);
    fn setChecked(_: auto, next: CheckedState);
    fn toggleChecked(_: auto);
    fn setValue(_: auto, next: f64);
    fn dataState(): &[]u8;
    fn dirAttr(): &[]u8;
    fn orientationAttr(): &[]u8;
}

export fn findPrimitive(name: &[]u8): PrimitiveSpec?;
export fn hideOthers(state: &mut PrimitiveState);
