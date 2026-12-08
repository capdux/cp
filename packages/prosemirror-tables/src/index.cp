// Source: npm/prosemirror-tables@1.8.5 (https://github.com/ProseMirror/prosemirror-tables, MIT) | Upstream LOC: 2625 -> CP LOC: 2161 (82.3%)
export {
    TableError,
    TableRole,
    TableNodesOptions,
    TableNodeTypes,
    tableRoleOf,
    tableNodeTypes,
    isCellRole,
    createTableSchema,
    cellColspan,
    cellRowspan,
    addColSpan,
    removeColSpan,
    createEmptyCell,
    createTextCell,
    createTableNode,
} from "./schema.cp";

export {
    Rect,
    ProblemKind,
    Problem,
    Direction,
    TableMap,
} from "./tablemap.cp";

export {
    FindNodeResult,
    TableRect,
    cellAround,
    findCellPos,
    findTable,
    isInTable,
    pointsAtCell,
    moveCellForward,
    inSameTable,
    cellNear,
    findCell,
    nextCell,
    selectedRect,
    rowIsHeader,
    columnIsHeader,
    mapSince,
} from "./util.cp";

export {
    CellBookmark,
    CellSelection,
} from "./cellselection.cp";

export {
    fixTable,
    fixTables,
} from "./fixtables.cp";

export {
    ToggleHeaderType,
    addColumn,
    addColumnBefore,
    addColumnAfter,
    removeColumn,
    deleteColumn,
    addRow,
    addRowBefore,
    addRowAfter,
    removeRow,
    deleteRow,
    mergeCells,
    splitCell,
    setCellAttr,
    toggleHeader,
    toggleHeaderRow,
    toggleHeaderColumn,
    toggleHeaderCell,
    deleteTable,
    goToNextCell,
} from "./commands.cp";

export {
    Area,
    pastedCells,
    clipCells,
    insertCells,
    ColumnResizingOptions,
    Dragging,
    ResizeState,
    TableEditingOptions,
    computeColumnWidths,
} from "./copypaste.cp";

export {
    MoveTableRowOptions,
    MoveTableColumnOptions,
    TableGrid,
    convertTableNodeToArrayOfRows,
    convertArrayOfRowsToTableNode,
    moveRowInGrid,
    moveColumnInGrid,
    moveTableRow,
    moveTableColumn,
} from "./move.cp";

export {
    ColWidths,
    TableView,
    updateColumnsOnResize,
    deleteCellSelection,
    handlePaste,
    cellSelectionFromJson,
    tableEditingKey,
    fixTablesKey,
    columnResizingPluginKey,
} from "./tableview.cp";
